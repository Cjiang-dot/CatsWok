#pragma once
#include "json_min.h"
#include "sha256.h"
#include <array>

namespace plugins {
using ContentId=std::string;
using Handle=uint32_t;
constexpr Handle invalid=UINT32_MAX;
inline constexpr std::string_view officialAuthor="chujiang|https://github.com/Cjiang-dot/CatsWok";
inline constexpr std::array<std::string_view,7> kinds={"character","hat","wok","spatula","ingredient","staple","prop"};
inline bool alnum(char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');}
inline std::string lower(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
inline bool slug(std::string_view s){
    if(s.empty()||s.size()>48||s.front()=='-')return false;
    for(char c:s)if(!(c>='a'&&c<='z')&&!(c>='0'&&c<='9')&&c!='-')return false;
    return true;
}
inline std::string normalizeUrl(std::string url){
    using json_min::require;
    require(url.size()<=256,"author.url length");
    for(unsigned char c:url)require(c>32&&c<=126&&c!='\\',"invalid author.url");
    auto pos=url.find("://");auto scheme=lower(url.substr(0,pos));
    require(pos!=url.npos&&(scheme=="http"||scheme=="https"),"author.url must use HTTP or HTTPS");
    url=url.substr(pos+3);url=url.substr(0,url.find('#'));
    auto stop=url.find_first_of("/?");std::string host=lower(url.substr(0,stop));
    std::string path=stop==url.npos?"":url.substr(stop);
    require(!host.empty()&&host.find('@')==host.npos,"invalid author host");
    auto colon=host.find(':');
    if(host.front()=='['){
        auto close=host.find(']');require(close!=host.npos&&close>2,"invalid IPv6 host");
        for(char c:host.substr(1,close-1))require(std::string_view("0123456789abcdef:.").find(c)!=url.npos,"invalid IPv6 host");
        colon=close+1<host.size()?close+1:host.npos;
        require(colon==host.npos||host[colon]==':',"invalid IPv6 port");
    }else{
        auto name=host.substr(0,colon);
        require(!name.empty()&&alnum(name.front())&&alnum(name.back())&&name.find("..")==name.npos,"invalid host");
        for(char c:name)require(alnum(c)||c=='.'||c=='-',"invalid host");
    }
    if(colon!=host.npos){
        auto port=host.substr(colon+1);unsigned number=0;
        require(!port.empty(),"empty port");
        for(char c:port){require(c>='0'&&c<='9',"invalid port");number=number*10+c-'0';require(number<=65535,"invalid port");}
        require(number,"invalid port");
        host.resize(colon);
        if(number!=(scheme=="https"?443u:80u))host+=":"+port;
    }
    auto query=path.find('?');std::string tail=query==path.npos?"":path.substr(query);
    path=path.substr(0,query);while(!path.empty()&&path.back()=='/')path.pop_back();
    return scheme+"://"+host+path+tail;
}
struct Author {
    std::string name,url,key,hash;
    Author()=default;
    Author(std::string n,std::string u):name(std::move(n)),url(std::move(u)){
        using json_min::require;
        require(!name.empty()&&name.size()<=64&&alnum(name.front())&&(name.size()<64||alnum(name.back())),"invalid author.name");
        for(char c:lower(name)){
            require(alnum(c)||c=='.'||c=='_'||c==' '||c=='-',"invalid author.name");
            if(c!=' '||key.back()!=' ')key+=c;
        }
        key+="|"+normalizeUrl(url);hash=sha256_hex(key).substr(0,12);
    }
    explicit Author(const json_min::Value& v):Author(v.at("name").str(),v.at("url").str()){}
    std::string packKey(std::string_view pack)const{json_min::require(slug(pack),"invalid pack.id");return hash+"/"+std::string(pack);}
};
inline bool validId(std::string_view s){
    if(s.substr(0,5)=="core:")s.remove_prefix(5);
    else{
        if(s.size()<17||s.substr(0,2)!="p:"||s[14]!='/')return false;
        for(char c:s.substr(2,12))if(std::string_view("0123456789abcdef").find(c)==s.npos)return false;
        auto colon=s.find(':',15);if(colon==s.npos||!slug(s.substr(15,colon-15)))return false;
        s.remove_prefix(colon+1);
    }
    auto slash=s.find('/');
    return slash!=s.npos&&std::find(kinds.begin(),kinds.end(),s.substr(0,slash))!=kinds.end()&&slug(s.substr(slash+1));
}
inline std::string overrideId(const json_min::Value& value,std::string_view kind){
    std::string result;
    if(value.string()){
        result=value.str();json_min::require(result.substr(0,5)=="core:","string override must target core");
    }else{
        Author author(value.at("author"));auto pack=value.at("pack").str();
        auto target=value.at("target").str();
        if(target.find('/')==target.npos)target=std::string(kind)+"/"+target;
        result=(author.key==officialAuthor&&pack=="core"?"core:":"p:"+author.packKey(pack)+":")+target;
    }
    json_min::require(validId(result)&&result.substr(result.rfind(':')+1,kind.size()+1)==std::string(kind)+"/","invalid override target");
    return result;
}
}
