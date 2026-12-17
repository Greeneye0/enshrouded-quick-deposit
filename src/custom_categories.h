#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace inv { struct ItemDesc; }

// Parsed once at startup. Config copies share this immutable list.
class CustomCategories {
    bool hasSection = false;
    struct Rule { std::string chest, item; };
    std::vector<Rule> rules;
public:
    explicit CustomCategories(std::string_view ini);
    bool Empty() const { return rules.empty(); }
    const char* Target(const inv::ItemDesc& item) const;
    static bool Equal(const char* a, const char* b);
    static CustomCategories Load(const char* path);
};
