#include "core/food_catalog.h"
#include "core/i18n_catalog.h"
#include <cstdio>
#include <stdexcept>

static void require(bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
}
int main() {
    using namespace std::literals;
    using i18n::detail::Text;
    using i18n::detail::Catalog;
    const Text en[]={{L"English A","English A"},{L"English B","English B"},{L"English C","English C"},{L"English D","English D"}};
    const Text cn[]={{L"简体A",u8"简体A"},{},{L"简体C",u8"简体C"},{}};
    const Text hant[]={{L"繁體A",u8"繁體A"},{L"繁體B",u8"繁體B"},{},{}};
    const Text tw[]={{L"臺灣A",u8"臺灣A"},{},{},{}};
    const Catalog tables[]={{"en-us",en},{"zh-cn",cn},{"zh-hant",hant},{"zh-tw",tw}};
    Text output[4]{};
    for(const char* preference:{"zh-TW","zh-Hant-TW","zh_TW.UTF-8","zh-Hant-TW-u-nu-latn"}) {
        i18n::detail::resolve(tables,4,{preference},output,4);
        require(output[0].wide==L"臺灣A"sv && output[1].wide==L"繁體B"sv &&
                output[2].utf8==u8"简体C"sv && output[3].wide==L"English D"sv,"per-message script and region fallback");
    }
    for(const char* preference:{"zh-Hant-HK","zh-MO","zh-SG","zh"}) {
        i18n::detail::resolve(tables,2,{preference},output,4);
        require(output[0].wide==L"简体A"sv && output[3].wide==L"English D"sv,"Chinese family fallback");
    }
    i18n::detail::resolve(tables,4,{"fr-CA","zh-TW","en-US"},output,4);
    require(output[0].wide==L"臺灣A"sv,"ordered system preferences");
    for(const auto& preferences:std::vector<std::vector<std::string>>{{"en-GB"},{"de-DE"},{"POSIX"},{"C.UTF-8"},{}}) {
        i18n::detail::resolve(tables,4,preferences,output,4);
        require(output[0].wide==L"English A"sv,"final en-US fallback");
    }
    i18n::selectLanguages({"en-US"});
    require(msg::kitchenTitle.wide()==L"Kitchen"sv && msg::kitchenTitle.utf8()=="Kitchen"sv,"embedded English UI");
    require(msg::twoBaseDish.format(L"rice",L"noodles")==L"rice & noodles combo","two-base dish template");
    const auto ingredient=catalog[egg].name;
    i18n::selectLanguages({"zh-CN"});
    require(ingredient.wide()==L"鸡蛋"sv && msg::currentBalance.format(1234)==L"当前金币：1234","localized static data");
    const std::wstring arguments[]={L"A{1}",L"B"};
    require(i18n::detail::substitute(L"{{{1}}} {0} {1}",arguments)==L"{B} A{1} B",
            "reordered, repeated and literal braces");
    std::puts("Locale negotiation, embedded gameplay text and message formatting passed.");
}
