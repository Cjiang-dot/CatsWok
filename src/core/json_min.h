#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace json_min {
inline void require(bool ok,const std::string& why){if(!ok)throw std::runtime_error(why);}
inline unsigned codepoint(std::string_view s,size_t& pos){
    require(pos<s.size(),"truncated UTF-8");
    unsigned c=(unsigned char)s[pos++];
    if(c<128)return c;
    require(c>=194 && c<=244,"invalid UTF-8");
    unsigned n=c<224?1:c<240?2:3, v=c&((1u<<(6-n))-1);
    for(unsigned i=0;i<n;++i){
        require(pos<s.size() && (s[pos]&192)==128,"invalid UTF-8 continuation");
        v=(v<<6)|(s[pos++]&63);
    }
    require(v>=(n==1?128u:n==2?2048u:65536u) && v<=0x10ffff && (v<0xd800||v>0xdfff),"invalid Unicode scalar");
    return v;
}
inline void append(std::string& s,unsigned c){
    if(c<128){s+=char(c);return;}
    if(c>=65536){s+=char(240|(c>>18));s+=char(128|((c>>12)&63));}
    else if(c>=2048)s+=char(224|(c>>12));
    if(c>=2048)s+=char(128|((c>>6)&63));else s+=char(192|(c>>6));
    s+=char(128|(c&63));
}
inline std::wstring wide(std::string_view s){
    std::wstring out;
    for(size_t i=0;i<s.size();){
        unsigned c=codepoint(s,i);
        if(sizeof(wchar_t)==2 && c>65535){c-=65536;out+=wchar_t(0xd800+(c>>10));c=0xdc00+(c&1023);}
        out+=wchar_t(c);
    }
    return out;
}
inline std::string quote(std::string_view s,bool ascii=false){
    std::string out="\"";
    auto escape=[&](unsigned c){out+="\\u";for(int n:{12,8,4,0})out+="0123456789abcdef"[(c>>n)&15];};
    for(size_t i=0;i<s.size();){
        unsigned c=codepoint(s,i);
        if(c=='"'||c=='\\')out+='\\';
        if(c<32 || (ascii && c>126)){
            if(c>65535){c-=65536;escape(0xd800+(c>>10));c=0xdc00+(c&1023);}
            escape(c);
        }else append(out,c);
    }
    return out+'"';
}

struct Value {
    using Array=std::vector<Value>;
    using Object=std::map<std::string,Value,std::less<>>;
    using Data=std::variant<std::nullptr_t,bool,int64_t,double,std::string,Array,Object>;
    Data data=nullptr;
    Value()=default;
    Value(bool b):data(b){}
    Value(int i):data(int64_t(i)){}
    Value(int64_t i):data(i){}
    Value(double d):data(d){}
    Value(std::string s):data(std::move(s)){}
    Value(const char* s):data(std::string(s)){}
    Value(Array a):data(std::move(a)){}
    Value(Object o):data(std::move(o)){}
    bool null()const{return std::holds_alternative<std::nullptr_t>(data);}
    bool string()const{return std::holds_alternative<std::string>(data);}
    template<class T>const T& as()const{
        auto p=std::get_if<T>(&data);require(p,"wrong JSON value type");return *p;
    }
    const std::string& str()const{return as<std::string>();}
    bool flag()const{return as<bool>();}
    double number()const{return std::holds_alternative<int64_t>(data)?double(as<int64_t>()):as<double>();}
    float real()const{double d=number();require(std::isfinite(d)&&std::abs(d)<=100000,"coordinate out of range");return float(d);}
    int64_t integer(int64_t lo=INT64_MIN,int64_t hi=INT64_MAX)const{
        int64_t i;
        if(std::holds_alternative<int64_t>(data))i=as<int64_t>();
        else {double d=number();require(d>=-9223372036854775808. && d<9223372036854775808. && std::trunc(d)==d,"expected integer");i=int64_t(d);}
        require(i>=lo&&i<=hi,"integer out of range");return i;
    }
    const Array& list(size_t lo=0,size_t hi=SIZE_MAX)const{
        const auto& a=as<Array>();require(a.size()>=lo&&a.size()<=hi,"array size out of range");return a;
    }
    const Object& object()const{return as<Object>();}
    bool has(std::string_view k)const{return object().count(k)!=0;}
    const Value& at(std::string_view k)const{
        auto it=object().find(k);if(it==object().end())throw std::runtime_error("missing "+std::string(k));return it->second;
    }
    const Value& get(std::string_view k)const{
        static const Value empty;return has(k)?at(k):empty;
    }
    std::string text(std::string_view k,std::string fallback={})const{return has(k)?at(k).str():fallback;}
    bool boolean(std::string_view k,bool fallback=false)const{return has(k)?at(k).flag():fallback;}
    Value& operator[](const std::string& k){if(null())data=Object{};return std::get<Object>(data)[k];}
    std::string dump(bool ascii=false)const{
        if(null())return "null";
        if(string())return quote(str(),ascii);
        if(auto b=std::get_if<bool>(&data))return *b?"true":"false";
        if(auto n=std::get_if<int64_t>(&data))return std::to_string(*n);
        if(auto d=std::get_if<double>(&data)){require(std::isfinite(*d),"non-finite number");std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(17)<<*d;return o.str();}
        std::string s;
        if(auto a=std::get_if<Array>(&data)){for(auto& v:*a){if(!s.empty())s+=',';s+=v.dump(ascii);}return "["+s+"]";}
        for(auto& kv:object()){if(!s.empty())s+=',';s+=quote(kv.first,ascii)+":"+kv.second.dump(ascii);}
        return "{"+s+"}";
    }
};

class Parser {
    std::string_view s;
    size_t i=0,nodes=0;
    bool ascii;
    char peek()const{return i<s.size()?s[i]:0;}
    bool take(char c){if(peek()!=c)return false;++i;return true;}
    void check(bool ok)const{if(!ok)throw std::runtime_error("invalid JSON at byte "+std::to_string(i));}
    void ws(){while(peek()==' '||peek()=='\r'||peek()=='\n'||peek()=='\t')++i;}
    unsigned hex(){
        unsigned u=0;
        for(int j=0;j<4;++j){char c=peek();int v=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;check(v>=0);u=u*16+v;++i;}
        return u;
    }
    std::string quoted(){
        check(take('"'));std::string out;
        while(!take('"')){
            check((unsigned char)peek()>=32);
            unsigned c;
            if(take('\\')){
                if(take('u')){
                    c=hex();
                    if(c>=0xd800 && c<=0xdbff){check(take('\\')&&take('u'));unsigned low=hex();check(low>=0xdc00&&low<=0xdfff);c=65536+((c-0xd800)<<10)+(low-0xdc00);}
                    check(c<0xd800 || c>0xdfff);
                }else{
                    auto j=std::string_view("\"\\/bfnrt").find(peek());check(j!=s.npos);
                    c="\"\\/\b\f\n\r\t"[j];++i;
                }
            }else c=codepoint(s,i);
            require(!ascii || (c<=126 && c!=0),"non-ASCII metadata");
            append(out,c);
        }
        return out;
    }
    bool digit()const{return peek()>='0'&&peek()<='9';}
    void digits(){check(digit());while(digit())++i;}
    Value number(){
        size_t start=i;take('-');if(!take('0'))digits();
        bool integral=true;
        if(take('.')){integral=false;digits();}
        if(take('e')||take('E')){integral=false;if(!take('-'))take('+');digits();}
        const auto word=s.substr(start,i-start);
        check(word.size()<=128);
        if(integral){int64_t value;auto rc=std::from_chars(word.data(),word.data()+word.size(),value);if(rc.ec==std::errc{})return value;}
        std::istringstream in{std::string(word)};in.imbue(std::locale::classic());
        double value=0;in>>value;check(!in.fail()&&std::isfinite(value)&&std::abs(value)<=100000);
        return value;
    }
    Value value(unsigned depth){
        check(depth<=64 && ++nodes<=1500000);ws();
        if(peek()=='"')return quoted();
        if(take('{')){
            Value::Object o;ws();if(take('}'))return o;
            do{ws();auto k=quoted();ws();check(take(':'));check(o.emplace(std::move(k),value(depth+1)).second);ws();}while(take(','));
            check(take('}'));return o;
        }
        if(take('[')){
            Value::Array a;ws();if(take(']'))return a;
            do{a.push_back(value(depth+1));ws();}while(take(','));
            check(take(']'));return a;
        }
        if(s.substr(i,4)=="true"){i+=4;return true;}
        if(s.substr(i,5)=="false"){i+=5;return false;}
        if(s.substr(i,4)=="null"){i+=4;return {};}
        return number();
    }
public:
    Parser(std::string_view input,bool strict):s(input),ascii(strict){}
    Value read(){
        if(ascii)for(unsigned char c:s)require(c<=126,"non-ASCII metadata");
        auto v=value(0);ws();check(i==s.size());return v;
    }
};
inline Value parse(std::string_view text,bool strictAsciiOnly=false){return Parser(text,strictAsciiOnly).read();}
}
