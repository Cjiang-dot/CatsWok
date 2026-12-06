// Build-host tool for the flat UUID-to-string YAML catalogs.
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include "character_guides.h"
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;
using Table = std::map<std::string, std::string>;

static std::string_view trim(std::string_view s) {
    const auto a=s.find_first_not_of(" \t\r"), b=s.find_last_not_of(" \t\r");
    return a==s.npos ? std::string_view{} : s.substr(a,b-a+1);
}
static bool uuid(std::string_view s) {
    if (s.size()!=36) return false;
    for (size_t i=0;i<s.size();++i) {
        if (i==8 || i==13 || i==18 || i==23) { if(s[i]!='-') return false; }
        else if (!((s[i]>='0' && s[i]<='9') || (s[i]>='a' && s[i]<='f'))) return false;
    }
    return true;
}
static void appendUnicode(std::string& out, unsigned n) {
    if (!n || n>0x10ffff || (n>=0xd800 && n<=0xdfff)) throw std::runtime_error("invalid Unicode scalar");
    if (n<0x80) out+=char(n);
    else {
        if (n<0x800) out+=char(0xc0 | n>>6);
        else {
            if (n<0x10000) out+=char(0xe0 | n>>12);
            else { out+=char(0xf0 | n>>18); out+=char(0x80 | ((n>>12)&63)); }
            out+=char(0x80 | ((n>>6)&63));
        }
        out+=char(0x80 | (n&63));
    }
}
static std::string scalar(std::string_view s) {
    s=trim(s);
    if (s.empty()) throw std::runtime_error("expected a text value");
    const char quote=s.front();
    if (quote!='\'' && quote!='"') {
        const auto comment=s.find(" #");
        s=trim(s.substr(0,comment));
        if(s.empty() || std::string_view("#&*!|>{}[]%@\x60").find(s.front())!=s.npos || s.find(": ")!=s.npos)
            throw std::runtime_error("use a quoted string for this value");
        return std::string(s);
    }
    std::string out;
    for(size_t i=1;i<s.size();++i) {
        const char c=s[i];
        if(c==quote) {
            if(quote=='\'' && i+1<s.size() && s[i+1]==quote){out+=quote;++i;continue;}
            const auto tail=trim(s.substr(i+1));
            if(!tail.empty() && tail.front()!='#')throw std::runtime_error("unexpected text after quoted string");
            return out;
        }
        if(c!='\\' || quote=='\''){out+=c;continue;}
        if(++i==s.size()) break;
        switch(s[i]) {
        case '"': case '/': case '\\': case ' ': out+=s[i]; break;
        case 'n': out+='\n';break;
        case 'r': out+='\r';break;
        case 't': out+='\t';break;
        case 'b': out+='\b';break;
        case 'f': out+='\f';break;
        case 'x': case 'u': case 'U': {
            const size_t digits=s[i]=='x'?2:(s[i]=='u'?4:8);
            unsigned n=0;
            for(size_t j=0;j<digits;++j) {
                if(++i==s.size() || !std::isxdigit(static_cast<unsigned char>(s[i])))
                    throw std::runtime_error("invalid hexadecimal escape");
                const char h=s[i];n=n*16+(h<='9'?h-'0':std::tolower(h)-'a'+10);
            }
            appendUnicode(out,n);break;
        }
        default: throw std::runtime_error("unsupported escape in quoted string");
        }
    }
    throw std::runtime_error("unterminated quoted string");
}
// A block scalar remains one value in the top-level mapping. Indentation beyond
// its content margin is part of the translation, including preformatted notices.
static std::string blockScalar(const std::vector<std::string>& lines,size_t& row,
                               size_t parent,std::string_view header) {
    const bool folded=header.front()=='>';
    char chomp=0;
    size_t margin=0;
    for(char c:header.substr(1)) {
        if(c==' ' || c=='\t' || c=='#')break;
        if((c=='+' || c=='-') && !chomp)chomp=c;
        else if(c>='1' && c<='9' && !margin)margin=parent+(c-'0');
        else throw std::runtime_error("invalid block scalar indicator");
    }
    std::vector<std::string> content;
    size_t end=row+1;
    for(;end<lines.size();++end) {
        const auto& line=lines[end];
        const auto first=line.find_first_not_of(' ');
        if(first==line.npos){content.emplace_back();continue;}
        if(first<=parent)break;
        if(!margin)margin=first;
        if(first<margin)throw std::runtime_error("inconsistent block scalar indentation");
        content.push_back(line.substr(margin));
    }
    row=end-1;
    std::string value;
    for(size_t i=0;i<content.size();++i) {
        value+=content[i];
        if(folded && i+1<content.size() && !content[i].empty() && content[i][0]!=' ') {
            if(!content[i+1].empty() && content[i+1][0]!=' '){value+=' ';continue;}
            if(content[i+1].empty() && std::any_of(content.begin()+i+2,content.end(),
                    [](const auto& part){return !part.empty();}))continue;
        }
        value+='\n';
    }
    if(chomp!='+') {
        const bool nonempty=value.find_last_not_of('\n')!=value.npos;
        while(!value.empty() && value.back()=='\n')value.pop_back();
        if(nonempty && chomp!='-')value+='\n';
    }
    return value;
}
static Table readCatalog(const fs::path& file) {
    std::ifstream in(file,std::ios::binary);
    if(!in)throw std::runtime_error("cannot open "+file.u8string());
    std::vector<std::string> lines;
    for(std::string line;std::getline(in,line);) {
        if(lines.empty() && line.compare(0,3,"\xef\xbb\xbf")==0)line.erase(0,3);
        if(!line.empty() && line.back()=='\r')line.pop_back();
        lines.push_back(std::move(line));
    }
    if(in.bad())throw std::runtime_error("could not read "+file.u8string());
    Table entries;
    size_t margin=std::string::npos;
    for(size_t row=0;row<lines.size();++row) {
        const auto& line=lines[row];
        const auto s=trim(line);
        if(s.empty() || s.front()=='#' || s=="---" || s=="...")continue;
        const auto number=row+1;
        try {
            const auto indent=line.find_first_not_of(' ');
            if(margin==std::string::npos)margin=indent;
            if(indent!=margin || line[indent]=='\t')throw std::runtime_error("expected a flat mapping");
            const auto colon=s.find(':');
            if(colon==s.npos || (colon+1<s.size() && s[colon+1]!=' ' && s[colon+1]!='\t'))
                throw std::runtime_error("expected UUID: value");
            const auto key=scalar(s.substr(0,colon));
            if(!uuid(key))throw std::runtime_error("expected a lowercase UUID key");
            auto v=trim(s.substr(colon+1));
            std::string value;
            if(!v.empty() && v.front()!='#')
                value=(v.front()=='|' || v.front()=='>')?blockScalar(lines,row,margin,v):scalar(v);
            if(!entries.emplace(key,std::move(value)).second)throw std::runtime_error("duplicate UUID "+key);
        } catch(const std::exception& e) {
            throw std::runtime_error(file.u8string()+":"+std::to_string(number)+": "+e.what());
        }
    }
    return entries;
}
// Each locale can rearrange or repeat any parameter of the original message.
static std::set<unsigned> parameters(const std::string& text) {
    std::set<unsigned> result;
    for(size_t i=0;i<text.size();++i) {
        const char c=text[i];
        if(c!='{' && c!='}')continue;
        if(i+1<text.size() && text[i+1]==c){++i;continue;}
        if(c!='{' || i+1==text.size() || text[i+1]<'0' || text[i+1]>'9')
            throw std::runtime_error("expected a numbered placeholder or a doubled brace");
        unsigned n=0;
        while(++i<text.size() && text[i]>='0' && text[i]<='9') {
            n=n*10+unsigned(text[i]-'0');
            if(n>=32)throw std::runtime_error("placeholder index exceeds 31");
        }
        if(i==text.size() || text[i]!='}')throw std::runtime_error("unclosed placeholder");
        result.insert(n);
    }
    return result;
}
static std::string quoted(const std::string& s) {
    std::string out="\"";
    for(unsigned char c:s) {
        switch(c) {
        case '"':case '\\':out+='\\';out+=char(c);break;
        case '\n':out+="\\n";break;
        case '\r':out+="\\r";break;
        case '\t':out+="\\t";break;
        default:
            if(c<32){out+='\\';out+=char('0'+(c>>6));out+=char('0'+((c>>3)&7));out+=char('0'+(c&7));}
            else out+=char(c);
        }
    }
    return out+'"';
}
static void generate(const fs::path& source,const fs::path& output) {
    std::map<std::string,Table> tables;
    for(const auto& f:fs::directory_iterator(source)) {
        if(!f.is_regular_file() || f.path().extension()!=".yaml")continue;
        const auto tag=f.path().stem().u8string();
        if(tag.empty() || tag.front()=='-' || tag.back()=='-' || tag.find("--")!=tag.npos ||
           !std::all_of(tag.begin(),tag.end(),[](unsigned char c){return std::isalnum(c)||c=='-';}))
            throw std::runtime_error("expected a language tag in "+f.path().filename().u8string());
        std::string folded=tag;
        std::transform(folded.begin(),folded.end(),folded.begin(),[](unsigned char c){return std::tolower(c);});
        if(!tables.emplace(folded,readCatalog(f.path())).second)throw std::runtime_error("duplicate language tag "+tag);
    }
    const auto base=tables.find("en-us");
    if(base==tables.end() || base->second.empty())throw std::runtime_error("a populated strings/en-US.yaml is required");
    std::map<std::string,std::set<unsigned>> args;
    for(const auto& [id,value]:base->second) {
        try {
            if(value.empty())throw std::runtime_error("empty fallback string");
            auto p=parameters(value);
            if(!p.empty() && *p.rbegin()+1!=p.size())throw std::runtime_error("placeholder indices must start at zero and be contiguous");
            args.emplace(id,std::move(p));
        } catch(const std::exception& e){throw std::runtime_error("en-US "+id+": "+e.what());}
    }
    for(const auto& [tag,table]:tables)for(const auto& [id,value]:table) {
        try {
            if(!args.count(id))throw std::runtime_error("UUID missing from en-US");
            if(!value.empty() && parameters(value)!=args.at(id))throw std::runtime_error("placeholder set differs from en-US");
        } catch(const std::exception& e){throw std::runtime_error(tag+" "+id+": "+e.what());}
    }
    fs::create_directories(output);
    std::ofstream ids(output/"catswok_ids.h",std::ios::binary), data(output/"catswok_strings.inc",std::ios::binary);
    ids.exceptions(std::ios::badbit|std::ios::failbit);data.exceptions(std::ios::badbit|std::ios::failbit);
    ids<<"#pragma once\n#include <string_view>\nnamespace i18n::compiled {\ninline constexpr std::string_view ids[]={\n";
    for(const auto& [id,value]:base->second)ids<<quoted(id)<<",\n";
    ids<<"};\ninline constexpr unsigned char arity[]={";
    for(const auto& [id,value]:base->second)ids<<args.at(id).size()<<',';
    ids<<"};\n}\n";
    size_t ordinal=0;
    for(const auto& [tag,table]:tables) {
        data<<"static constexpr Text table"<<ordinal++<<"[]={\n";
        for(const auto& [id,unused]:base->second) {
            const auto it=table.find(id);
            if(it==table.end() || it->second.empty())data<<"{},\n";
            else {const auto literal=quoted(it->second); data<<"{L"<<literal<<",u8"<<literal<<"},\n";}
        }
        data<<"};\n";
    }
    data<<"static constexpr Catalog catalogs[]={\n";ordinal=0;
    for(const auto& [tag,table]:tables)data<<"{"<<quoted(tag)<<",table"<<ordinal++<<"},\n";
    data<<"};\n";ids.close();data.close();
}
// Adjacent string literals keep the original font bytes in one object shared by both editions.
static void generateFonts(const fs::path& font,const fs::path& license,const fs::path& output) {
    std::ifstream input(font,std::ios::binary),notice(license,std::ios::binary);
    if(!input || input.peek()==std::char_traits<char>::eof())throw std::runtime_error("missing or empty "+font.u8string());
    if(!notice || notice.peek()==std::char_traits<char>::eof())throw std::runtime_error("missing or empty "+license.u8string());
    const std::string ofl{std::istreambuf_iterator<char>(notice),std::istreambuf_iterator<char>()};
    std::ofstream out(output/"catswok_fonts.cpp",std::ios::binary);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<"#include \"core/embedded_fonts.h\"\nnamespace embedded_fonts {\n"
           "alignas(4) static const unsigned char data[]=\n";
    char block[64];
    while(input.read(block,sizeof(block)) || input.gcount()) {
        out.put('"');
        for(std::streamsize i=0;i<input.gcount();++i) {
            const unsigned char byte=block[i];
            const char escape[]={'\\',char('0'+(byte>>6)),char('0'+((byte>>3)&7)),char('0'+(byte&7))};
            out.write(escape,sizeof(escape));
        }
        out<<"\"\n";
    }
    if(input.bad() || notice.bad())throw std::runtime_error("could not read the font or its license");
    out<<";\nconst Bytes sourceHanSans{data,sizeof(data)-1};\nconst wchar_t ofl[]=L"<<quoted(ofl)<<";\n}\n";
    out.close();
}
static std::string readSvg(const fs::directory_entry& entry, std::uintmax_t limit) {
    const auto path = entry.path().u8string();
    if (entry.is_symlink() || !entry.is_regular_file())
        throw std::runtime_error("expected a regular SVG file: " + path);
    if (entry.file_size() > limit)
        throw std::runtime_error("SVG asset exceeds its size limit: " + path);
    std::ifstream file(entry.path(), std::ios::binary);
    if (!file) throw std::runtime_error("could not open SVG asset: " + path);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

static bool assetSlug(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
}

static void generateSvg(const fs::path& source,const fs::path& output) {
    std::map<std::string,svg_source::Image> images;
    std::map<std::string,character_source::Model> characters;
    for(const auto& entry:fs::recursive_directory_iterator(source)){
        if(entry.path().extension()!=".svg")continue;
        const auto filePath=entry.path();
        auto name=filePath.lexically_relative(source).replace_extension().generic_u8string();
        if(name.empty() || !std::all_of(name.begin(),name.end(),[](char c){return assetSlug(c) || c=='/';}))
            throw std::runtime_error("expected lowercase SVG asset path: "+name);
        const auto svg = readSvg(entry, 64 * 1024);
        try {
            images.emplace(name,svg_source::parse(svg));
        }
        catch(const std::exception& e){throw std::runtime_error(filePath.u8string()+": "+e.what());}
    }
    // Only the master enters the game. Artists can keep editable projects and studies beside it.
    const auto root = fs::canonical(source).parent_path() / "character";
    for (const auto& folder : fs::directory_iterator(root)) {
        if (folder.is_symlink() || !folder.is_directory()) continue;
        const auto master = folder.path() / "character.svg";
        if (!fs::exists(master)) continue;
        const auto key = folder.path().filename().u8string();
        if (!std::all_of(key.begin(), key.end(), assetSlug))
            throw std::runtime_error("expected a lowercase character folder name: " + key);
        const auto svg = readSvg(fs::directory_entry(master), 1024 * 1024);
        try {
            auto model = character_source::parse(svg, key);
            for (int i = 0; i < character::partCount; ++i) {
                if (model.paint[i].layers.empty()) continue;
                const auto id = "characters/" + key + "/" + std::string(character::parts[i]);
                if (!images.emplace(id, model.paint[i]).second)
                    throw std::runtime_error("duplicate SVG asset: " + id);
            }
            characters.emplace(key, std::move(model));
        } catch (const std::exception& e) {
            throw std::runtime_error(master.u8string() + ": " + e.what());
        }
    }
    if (characters.empty()) throw std::runtime_error("expected a character master at " + root.u8string() + "/<id>/character.svg");
    if(images.empty())throw std::runtime_error("no SVG assets found");
    std::ofstream out(output/"catswok_svg_assets.inc",std::ios::binary);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    svg_source::emit(out,images);
    std::vector<character_source::Model> ordered;
    for(auto& item:characters)ordered.push_back(std::move(item.second));
    std::ofstream rigs(output/"catswok_characters.inc",std::ios::binary);rigs.exceptions(std::ios::badbit|std::ios::failbit);
    character_source::emit(rigs,ordered);rigs.close();
    out.close();
}
#ifdef _WIN32
int wmain(int argc,wchar_t** argv) {
#else
int main(int argc,char** argv) {
#endif
    if(argc==4 && fs::path(argv[1])=="--character-guides"){
        try {
            const fs::path input=argv[2],output=argv[3];
            std::ifstream in(input,std::ios::binary);if(!in)throw std::runtime_error("cannot read "+input.u8string());
            const std::string bytes{std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
            const auto result=character_source::withGuides(bytes);
            std::ofstream out(output,std::ios::binary);out.exceptions(std::ios::badbit|std::ios::failbit);out<<result;out.close();
            return 0;
        }catch(const std::exception& e){std::cerr<<fs::path(argv[2]).u8string()<<": "<<e.what()<<'\n';return 1;}
    }
    if(argc!=3 && argc!=5 && argc!=6){std::cerr<<"Usage: compile_strings CATALOG_DIRECTORY OUTPUT_DIRECTORY [FONT_FILE OFL_FILE [SVG_DIRECTORY]]\n";return 2;}
    try {generate(argv[1],argv[2]);if(argc>=5)generateFonts(argv[3],argv[4],argv[2]);if(argc==6)generateSvg(argv[5],argv[2]);}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    return 0;
}
