#pragma once
#include "catswok_ids.h"
#include <array>
#include <iterator>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace i18n {

// Each host supplies its ordered UI language preferences before creating its first window.
void selectLanguages(const std::vector<std::string>& preferences);
const std::vector<std::string>& preferences();
std::vector<std::size_t> languageOrder(const std::vector<std::string>& tags,const std::vector<std::string>& preferences);

struct Message {
    std::size_t index=std::size(compiled::ids);
    const wchar_t* wide() const;
    const char* utf8() const;
    operator const wchar_t*() const { return wide(); }
};

namespace detail {
constexpr std::size_t indexOf(std::string_view id) {
    std::size_t lo=0, hi=std::size(compiled::ids);
    while(lo<hi) {
        const auto mid=lo+(hi-lo)/2;
        if(compiled::ids[mid]<id)lo=mid+1;
        else hi=mid;
    }
    if(lo==std::size(compiled::ids) || compiled::ids[lo]!=id)throw "UUID missing from en-US.yaml";
    return lo;
}
inline std::wstring argument(std::wstring_view s){return std::wstring(s);}
inline std::wstring argument(Message m){return m.wide();}
template<class N, std::enable_if_t<std::is_integral_v<N>,int> = 0>
std::wstring argument(N value){return std::to_wstring(value);}
std::wstring substitute(std::wstring_view pattern,const std::wstring* arguments);
}

template<unsigned Arity>
struct Pattern : Message {
    template<class... Args>
    std::wstring format(const Args&... args) const {
        static_assert(sizeof...(Args)==Arity,"Wrong argument count for the catalog message");
        const std::array<std::wstring,Arity> values{detail::argument(args)...};
        return detail::substitute(wide(),values.data());
    }
};
template<std::size_t Index>
constexpr auto message() {return Pattern<compiled::arity[Index]>{{Index}};}
}
#define CATSWOK_MESSAGE(uuid) ::i18n::message<::i18n::detail::indexOf(uuid)>()
