#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace zip_reader {
using Bytes=std::string_view;
using Files=std::map<std::string,std::string>;
constexpr size_t MiB=1024*1024, totalLimit=64*MiB, archiveLimit=72*MiB, fileLimit=4096;
inline void check(bool ok,const std::string& why){if(!ok)throw std::runtime_error(why);}
inline uint32_t crc32(Bytes bytes){
    static const auto table=[]{
        std::array<uint32_t,256> t{};
        for(unsigned i=0;i<256;++i){uint32_t x=i;for(int j=0;j<8;++j)x=(x>>1)^((x&1)?0xedb88320u:0);t[i]=x;}
        return t;
    }();
    uint32_t c=~0u;
    for(unsigned char b:bytes)c=table[(c^b)&255]^(c>>8);
    return ~c;
}
inline uint32_t le(Bytes b,size_t i,size_t n=4){
    if(i>b.size()||n>b.size()-i)throw std::runtime_error("truncated ZIP");
    uint32_t v=0;while(n)v=(v<<8)|(unsigned char)b[i+--n];return v;
}
inline void path(Bytes name,bool directory=false){
    check(!name.empty()&&name.size()<=512&&name.front()!='/'&&name.find("..")==name.npos,"unsafe path");
    if(directory && name.back()=='/')name.remove_suffix(1);
    for(unsigned char c:name)check(c>=32&&c<=126&&c!='\\'&&c!=':',"unsafe path");
    for(size_t i=0;;){
        auto end=name.find('/',i);auto part=name.substr(i,end-i);
        check(!part.empty()&&part.back()!='.'&&part.back()!=' '&&part.size()<=255,"unsafe path component");
        if(end==name.npos)break;
        i=end+1;
    }
}

class Bits {
    Bytes bytes;size_t offset=0;
public:
    explicit Bits(Bytes b):bytes(b){}
    unsigned read(unsigned n){
        if(n>bytes.size()*8-offset)throw std::runtime_error("truncated deflate stream");
        unsigned x=0;
        for(unsigned j=0;j<n;++j,++offset)x|=unsigned((bytes[offset/8]>>(offset%8))&1)<<j;
        return x;
    }
    size_t used()const{return (offset+7)/8;}
    void align(){offset=used()*8;}
};

// Canonical codes arrive most significant bit first within the little-endian bit stream.
class Huffman {
    std::array<unsigned,16> count{},first{},base{};
    std::vector<unsigned> symbols;
public:
    explicit Huffman(const std::vector<unsigned>& lengths,bool allowEmpty=false,bool full=false){
        for(auto n:lengths){check(n<=15,"bad code length");if(n)++count[n];}
        int left=1;
        for(unsigned n=1;n<=15;++n){
            left=left*2-int(count[n]);check(left>=0,"oversubscribed Huffman tree");
            first[n]=(first[n-1]+count[n-1])*2;base[n]=unsigned(symbols.size());
            for(unsigned i=0;i<lengths.size();++i)if(lengths[i]==n)symbols.push_back(i);
        }
        check(!left||(!full&&symbols.size()==1&&count[1])||(allowEmpty&&symbols.empty()),"incomplete Huffman tree");
    }
    unsigned decode(Bits& bits)const{
        unsigned v=0;
        for(unsigned n=1;n<=15;++n){
            v=v*2+bits.read(1);
            if(v-first[n]<count[n])return symbols[base[n]+v-first[n]];
        }
        throw std::runtime_error("invalid Huffman code");
    }
};

inline std::string inflate(Bytes data,size_t expected){
    check(expected<=totalLimit,"inflated data too large");
    Bits bits(data);std::string out;out.reserve(expected);
    bool final=false;
    while(!final){
        final=bits.read(1)!=0;auto type=bits.read(2);
        check(type!=3,"reserved deflate block");
        if(type==0){
            bits.align();unsigned n=bits.read(16);
            check((n^bits.read(16))==65535 && n<=expected-out.size(),"bad stored block");
            while(n--)out+=char(bits.read(8));
            continue;
        }
        std::vector<unsigned> literal,dist;
        if(type==1){
            literal.resize(288);dist.assign(32,5);
            for(unsigned i=0;i<288;++i)literal[i]=i<144?8:i<256?9:i<280?7:8;
        }else{
            unsigned nl=257+bits.read(5),nd=1+bits.read(5),nc=4+bits.read(4);
            check(nl<=286,"bad literal count");
            constexpr unsigned order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            std::vector<unsigned> sizes(19),lengths;
            for(unsigned i=0;i<nc;++i)sizes[order[i]]=bits.read(3);
            Huffman codes(sizes,false,true);
            while(lengths.size()<nl+nd){
                unsigned symbol=codes.decode(bits);
                if(symbol<16){lengths.push_back(symbol);continue;}
                check(symbol!=16||!lengths.empty(),"missing previous length");
                unsigned repeat=symbol==16?3+bits.read(2):symbol==17?3+bits.read(3):11+bits.read(7);
                check(repeat<=nl+nd-lengths.size(),"excess code lengths");
                unsigned value=symbol==16?lengths.back():0;lengths.insert(lengths.end(),repeat,value);
            }
            literal.assign(lengths.begin(),lengths.begin()+nl);dist.assign(lengths.begin()+nl,lengths.end());
        }
        check(literal[256]!=0,"missing end of block");
        Huffman codes(literal),distances(dist,true);
        constexpr unsigned lengths[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
        for(;;){
            unsigned symbol=codes.decode(bits);
            if(symbol==256)break;
            if(symbol<256){
                if(out.size()==expected)throw std::runtime_error("inflated length mismatch");
                out+=char(symbol);continue;
            }
            check(symbol<=285,"reserved length code");
            unsigned i=symbol-257,n=lengths[i]+bits.read(i<8||i==28?0:i/4-1);
            unsigned d=distances.decode(bits);check(d<30,"reserved distance code");
            unsigned extra=d<4?0:d/2-1;
            unsigned back=d<4?d+1:((2+(d&1))<<extra)+1+bits.read(extra);
            check(back<=out.size()&&n<=expected-out.size(),"invalid deflate copy");
            while(n--)out+=out[out.size()-back];
        }
    }
    check(bits.used()==data.size()&&out.size()==expected,"deflate length mismatch");
    return out;
}

using Audit=void (*)(const std::string&,bool,size_t);
inline Files read(Bytes bytes,Audit audit=nullptr){
    check(bytes.size()>=22&&bytes.size()<=archiveLimit,"ZIP size");
    size_t end=bytes.size()-22;
    while(le(bytes,end)!=0x06054b50 || end+22+le(bytes,end+20,2)!=bytes.size()){
        check(end&&bytes.size()-end<65557,"missing ZIP directory");--end;
    }
    size_t count=le(bytes,end+10,2),start=le(bytes,end+16),pos=start,total=0;
    check(!le(bytes,end+4)&&count==le(bytes,end+8,2)&&count<=fileLimit&&start+le(bytes,end+12)==end,"invalid ZIP directory");
    Files files;std::set<std::string> names;
    std::map<size_t,size_t> ranges;
    for(size_t index=0;index<count;++index){
        check(pos+46<=end && le(bytes,pos)==0x02014b50,"bad central header");
        unsigned flags=le(bytes,pos+8,2),method=le(bytes,pos+10,2),crc=le(bytes,pos+16);
        size_t compressed=le(bytes,pos+20),size=le(bytes,pos+24),n=le(bytes,pos+28,2),local=le(bytes,pos+42);
        auto attrs=le(bytes,pos+38),mode=(attrs>>16)&0170000;
        size_t next=pos+46+n+le(bytes,pos+30,2)+le(bytes,pos+32,2);
        check(next<=end&&n&&le(bytes,pos+34,2)==0,"invalid ZIP entry");
        std::string name(bytes.substr(pos+46,n));bool dir=name.back()=='/';
        pos=next;
        try{
            path(name,dir);if(audit)audit(name,dir,size);
            check(!mode || mode==(dir?0040000u:0100000u),"link or special file");
            check(!(attrs&0x400u),"reparse point");
            std::string key=name;for(char& c:key)if(c>='A'&&c<='Z')c+=32;
            check(names.insert(key).second,"duplicate ZIP path");
            check(!(flags&~0x80eu)&&(method==0||method==8),"encrypted or unsupported ZIP entry");
            check(size<=totalLimit-total&&size<=20*compressed&&(!dir||!size),"ZIP expansion limit");
            total+=size;
            check(local+30<=start&&le(bytes,local)==0x04034b50&&le(bytes,local+6,2)==flags&&le(bytes,local+8,2)==method,"invalid local header");
            size_t begin=local+30+n+le(bytes,local+28,2),finish=begin+compressed;
            check(finish<=start&&le(bytes,local+26,2)==n&&bytes.substr(local+30,n)==name,"local path or length mismatch");
            size_t fields=local+14;
            if(flags&8){
                fields=finish;if(le(bytes,fields)==0x08074b50)fields+=4;
                finish=fields+12;check(finish<=start,"bad data descriptor");
            }
            check(le(bytes,fields)==crc&&le(bytes,fields+4)==compressed&&le(bytes,fields+8)==size,"local CRC or length mismatch");
            auto it=ranges.lower_bound(local);
            check((it==ranges.end()||finish<=it->first)&&(it==ranges.begin()||std::prev(it)->second<=local),"overlapping ZIP entries");
            ranges.emplace(local,finish);
            Bytes raw=bytes.substr(begin,compressed);
            check(method || size==compressed,"stored length mismatch");
            auto data=method?inflate(raw,size):std::string(raw);
            check(crc32(data)==crc,"CRC-32 mismatch");
            if(!dir)files.emplace(name,std::move(data));
        }catch(const std::exception& e){throw std::runtime_error(name+": "+e.what());}
    }
    check(pos==end,"unexpected central directory data");
    return files;
}

// A single fixed-code block with a bounded three-byte dictionary. Limiting
// matches to 28 bytes keeps even a run of zeros below the reader's ratio cap.
inline std::string deflate(Bytes data) {
 std::vector<int> last(65536,-1);
 std::string out;unsigned bits=0,count=0;
 auto put=[&](unsigned v,unsigned n){bits|=v<<count;count+=n;while(count>=8){out+=char(bits&255);bits>>=8;count-=8;}};
 auto code=[&](unsigned v,int n){while(n)put((v>>--n)&1,1);};
 auto symbol=[&](unsigned n){if(n<144)code(48+n,8);else if(n<256)code(400+n-144,9);else if(n<280)code(n-256,7);else code(192+n-280,8);};
 auto track=[&](size_t i){unsigned h=(uint8_t(data[i])*251u+uint8_t(data[i+1]))*251u+uint8_t(data[i+2]);int& slot=last[h&65535];int old=slot;slot=int(i);return old;};
 put(3,3);
 for(size_t i=0;i<data.size();){
 int prev=i+2<data.size()?track(i):-1;unsigned n=0;
 if(prev>=0&&i-size_t(prev)<=32768)while(n<28&&i+n<data.size()&&data[prev+n]==data[i+n])++n;
 if(n<3){symbol(uint8_t(data[i++]));continue;}
 unsigned extra=n<=10?0:n<=18?1:2,base=extra==0?3:extra==1?11:19;
 symbol((extra==0?257:extra==1?265:269)+((n-base)>>extra));put((n-base)&((1u<<extra)-1),extra);
 unsigned d=unsigned(i-prev-1),shift=0;while((d>>shift)>=4)++shift;
 code((shift?shift*2:0)+(d>>shift),5);put(d&((1u<<shift)-1),shift);
 for(unsigned j=1;j<n&&i+j+2<data.size();++j)track(i+j);
 i+=n;
 }
 symbol(256);if(count)out+=char(bits);return out;
}

inline std::string store(const Files& files,bool compress=false){
    std::string body,central;
    auto put=[](std::string& out,uint32_t v,int n=4){while(n--){out+=char(v&255);v>>=8;}};
    check(files.size()<=fileLimit,"too many entries");
    for(const auto& [name,data]:files){
        path(name);check(body.size()+data.size()<archiveLimit,"archive too large");
        auto packed=compress?deflate(data):std::string{};
        bool use=compress&&packed.size()<data.size()&&packed.size()*20>=data.size();
        const auto& bytes=use?packed:data;
        uint32_t offset=uint32_t(body.size()),crc=crc32(data);
        put(body,0x04034b50);put(central,0x02014b50);put(central,20,2);
        for(auto s:{&body,&central}){
            put(*s,20,2);put(*s,0,2);put(*s,use?8:0,2);put(*s,0x00210000);
            put(*s,crc);put(*s,uint32_t(bytes.size()));put(*s,uint32_t(data.size()));
            put(*s,uint32_t(name.size()),2);put(*s,0,2);
        }
        put(central,0);put(central,0,2);put(central,0);put(central,offset);
        central+=name;body+=name;body+=bytes;
    }
    uint32_t start=uint32_t(body.size());body+=central;put(body,0x06054b50);put(body,0);
    put(body,uint32_t(files.size()),2);put(body,uint32_t(files.size()),2);
    put(body,uint32_t(central.size()));put(body,start);put(body,0,2);
    return body;
}
}
