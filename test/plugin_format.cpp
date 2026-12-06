#include "core/content_id.h"
#include "core/zip_reader.h"
#include <cassert>
#include <iostream>
template<class F>void reject(F f){try{f();}catch(const std::exception&){return;}throw std::logic_error("accepted invalid input");}
static std::string bytes(std::string h){std::string b;for(size_t i=0;i<h.size();i+=2)b+=char(std::stoi(h.substr(i,2),nullptr,16));return b;}
int main(){
    using namespace plugins;
    assert(sha256_hex("abc")=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    assert(sha256_hex(std::string(1000000,'a'))=="cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    Author a("My  Artist","HTTPS://EXAMPLE.ORG:443/Path///#ref");
    assert(a.key=="my artist|https://example.org/Path");
    reject([]{Author("bad","https://user@host");});
    reject([]{Author("bad","javascript:alert(1)");});
    for(auto s:{R"({"a":1,"a":2})",R"("\ud800")",R"("\u4e2d")",u8"\"中\"","01","1.","1e999","[0,]","true false"})
        reject([&]{json_min::parse(s,true);});
    assert(json_min::parse(R"("\ud83d\ude3a")").str()==u8"😺");
    using namespace zip_reader;
    assert(crc32("123456789")==0xcbf43926);
    assert(inflate(bytes("cb48cdc9c957c8409000"),17)=="hello hello hello");
    std::string sample;for(int i=0;i<8000;++i)sample+=char(i%17);
    assert(inflate(bytes("edc8c901c0100000305a7ab8f79fd620926742bcee949ff7fb4b6d7dcc1584104208218410420821841042082184104288f36203"),8000)==sample);
    Files f={{"manifest.json","{}"},{"assets/a.png","test"}};
    assert(read(store({{"repeat",std::string(100000,0)},{"pattern",sample}},true)).at("pattern")==sample);
    auto z=store(f);assert(read(z)==f);
    for(size_t n=0;n<z.size();++n)reject([&]{read(z.substr(0,n));});
    z[42]^=1;reject([&]{read(z);});
    std::cout<<"Content identity, JSON, SHA-256, ZIP and Inflate passed.\n";
}
