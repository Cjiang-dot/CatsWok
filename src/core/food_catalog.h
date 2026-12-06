#pragma once
#include "content_registry.h"
#include "messages.h"
#include <numeric>

inline int ingredientCount() {
    return int(plugins::content().of(plugins::Kind::ingredient).size());
}
inline int stapleCount() {
    return int(plugins::content().of(plugins::Kind::staple).size());
}
inline const plugins::Entry &ingredient(int i) {
    return plugins::content().at(plugins::Kind::ingredient, i);
}
inline const plugins::Entry &staple(int i) {
    return plugins::content().at(plugins::Kind::staple, i);
}
inline bool isPowder(int i) {
    return ingredient(i).physical == plugins::Physical::powder;
}
inline bool isWet(int i) {
    return ingredient(i).physical == plugins::Physical::wet;
}
inline bool needsSpoon(int i) {
    return isWet(i) || bool(ingredient(i).spoon);
}
inline bool isSeasoning(int i) {
    return ingredient(i).seasoning;
}
inline int ingredientGroup(int i) {
    return ingredient(i).group;
}
struct PortionBag {
    std::vector<int> counts = std::vector<int>(ingredientCount());
    std::map<std::string, int> missing;
    int &operator[](int i) { return counts.at(i); }
    int operator[](int i) const { return counts.at(i); }
    auto begin() { return counts.begin(); }
    auto end() { return counts.end(); }
    auto begin() const { return counts.begin(); }
    auto end() const { return counts.end(); }
    bool operator==(const PortionBag &b) const { return counts == b.counts && missing == b.missing; }
};
enum class StapleMode { ordered, random, mixed };
struct Staples {
    std::vector<int> items;
    std::set<std::string> missing;
    Staples(int initial = 0) : items{initial} {}
    bool contains(int i) const { return std::find(items.begin(), items.end(), i) != items.end(); }
    bool fallback = false;
    bool operator==(const Staples &s) const { return items == s.items && missing == s.missing; }
};
inline int stapleNumber(const Staples &s) {
    return int(s.items.size());
}
inline int singleStaple(const Staples &s) {
    return stapleNumber(s) == 1 ? s.items[0] : -1;
}
struct StaplePart {
    int kind, ordinal;
};
inline StaplePart staplePart(const Staples &s, int index) {
    if (s.items.empty())
        return {0, index};
    int n = stapleNumber(s);
    return {s.items[index % n], index / n};
}
inline bool stapleVisible(StaplePart p) {
    return p.ordinal % staple(p.kind).stride == 0;
}
inline std::wstring stapleText(const Staples &s) {
    std::wstring text;
    for (int i : s.items) {
        if (!text.empty())
            text += msg::stapleSeparator.wide();
        text += staple(i).name;
    }
    return text;
}
inline std::wstring portionText(const PortionBag &p) {
    std::wstring text;
    for (int i = 0; i < ingredientCount(); ++i)
        if (p[i]) {
            if (!text.empty())
                text += msg::portionSeparator.wide();
            text += msg::ingredientPortions.format(ingredient(i).name, p[i]);
        }
    return text.empty() ? msg::noToppings.wide() : text;
}
