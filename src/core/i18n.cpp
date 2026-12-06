#include "i18n.h"
#include "i18n_catalog.h"
#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace i18n {
namespace {
using detail::Text;
using detail::Catalog;
std::vector<std::string> requested;
#include "catswok_strings.inc"

const Catalog& fallback(const Catalog* available,std::size_t count) {
    for(std::size_t i=0;i<count;++i)if(available[i].tag=="en-us")return available[i];
    throw std::logic_error("Missing fallback catalog");
}
auto& active() {
    static std::array<Text,std::size(compiled::ids)> table=[]{
        std::array<Text,std::size(compiled::ids)> initial{};
        std::copy_n(fallback(catalogs,std::size(catalogs)).entries,initial.size(),initial.begin());
        return initial;
    }();
    return table;
}

struct Language {
    std::string tag,language,script,region;
    bool hasVariant=false;
    explicit Language(std::string value) {
        for(char& c:value)c=c=='_'?'-':char(std::tolower(static_cast<unsigned char>(c)));
        const auto at=value.find('@');
        const auto modifier=at==value.npos?std::string{}:value.substr(at+1);
        tag=value.substr(0,value.find_first_of(".@"));
        if(tag=="c" || tag=="posix")tag="en-us";
        auto dash=tag.find('-');
        language=tag.substr(0,dash);
        while(dash!=tag.npos) {
            const auto end=tag.find('-',dash+1);
            const auto part=tag.substr(dash+1,end==tag.npos?end:end-dash-1);
            if(part.size()==1){tag.resize(dash);break;} // BCP 47 extensions do not change message selection.
            if(part.size()==4 && std::isalpha(static_cast<unsigned char>(part[0])) && script.empty())script=part;
            else if(part.size()==2 || (part.size()==3 && std::isdigit(static_cast<unsigned char>(part[0]))))region=part;
            else hasVariant=true;
            dash=end;
        }
        if(script.empty() && (modifier=="latin" || modifier=="cyrillic"))script=modifier=="latin"?"latn":"cyrl";
        if(script.empty() && language=="zh") {
            if(region=="tw" || region=="hk" || region=="mo")script="hant";
            if(region=="cn" || region=="sg" || region=="my")script="hans";
        }
    }
};

// Lower ranks are closer. An equal rank keeps the stable catalog order from the build.
int distance(const Language& want,const Language& have) {
    if(want.tag==have.tag)return 0;
    if(want.language!=have.language)return 100;
    if(!have.hasVariant && !want.region.empty() && want.region==have.region && want.script==have.script)return 1;
    if(have.tag!=have.language && want.tag.size()>have.tag.size() &&
       want.tag.compare(0,have.tag.size(),have.tag)==0 && want.tag[have.tag.size()]=='-')
        return 2 + int(std::count(want.tag.begin()+have.tag.size(),want.tag.end(),'-'));
    if(!want.script.empty() && want.script==have.script) {
        if(!want.region.empty() && want.region==have.region)return 20;
        if(have.region.empty())return 21;
        return 22;
    }
    if(have.tag==want.language)return 30;
    if(!want.region.empty() && want.region==have.region && (want.script.empty() || have.script.empty()))return 31;
    if(have.tag=="zh-cn" || have.tag=="en-us")return 32;
    return 33;
}
}

const std::vector<std::string>& preferences(){return requested;}
std::vector<size_t> languageOrder(const std::vector<std::string>& tags,const std::vector<std::string>& preferences){
    std::vector<size_t> order;
    auto add=[&](size_t c){
        if(std::find(order.begin(),order.end(),c)==order.end())order.push_back(c);
    };
    for(const auto& preference:preferences) {
        const Language wanted(preference);
        std::vector<std::pair<int,size_t>> matches;
        for(std::size_t i=0;i<tags.size();++i) {
            const int rank=distance(wanted,Language(tags[i]));
            if(rank<100)matches.emplace_back(rank,i);
        }
        std::stable_sort(matches.begin(),matches.end(),[](const auto& a,const auto& b){return a.first<b.first;});
        for(const auto& match:matches)add(match.second);
    }
    for(size_t i=0;i<tags.size();++i)if(Language(tags[i]).tag=="en-us"){add(i);return order;}
    throw std::logic_error("Missing fallback catalog");
}

void detail::resolve(const Catalog* available,std::size_t count,const std::vector<std::string>& preferences,
                     Text* output,std::size_t messages) {
    std::vector<std::string> tags;
    for(size_t i=0;i<count;++i)tags.emplace_back(available[i].tag);
    const auto order=languageOrder(tags,preferences);
    for(size_t i=0;i<messages;++i)
        for(auto index:order)if(available[index].entries[i].wide){output[i]=available[index].entries[i];break;}
}

void selectLanguages(const std::vector<std::string>& preferences) {
    requested=preferences;
    auto& table=active();
    detail::resolve(catalogs,std::size(catalogs),preferences,table.data(),table.size());
}

const wchar_t* Message::wide() const{return index<std::size(compiled::ids)?active()[index].wide:L"";}
const char* Message::utf8() const{return index<std::size(compiled::ids)?active()[index].utf8:"";}

std::wstring detail::substitute(std::wstring_view pattern,const std::wstring* args) {
    std::wstring out;
    for(std::size_t i=0;i<pattern.size();++i) {
        const auto c=pattern[i];
        if(c!=L'{' && c!=L'}'){out+=c;continue;}
        if(pattern[i+1]==c){out+=c;++i;continue;}
        // All stored patterns and their argument sets have been checked by compile_strings.
        std::size_t n=0;
        while(pattern[++i]!=L'}')n=n*10+(pattern[i]-L'0');
        out+=args[n];
    }
    return out;
}
}
