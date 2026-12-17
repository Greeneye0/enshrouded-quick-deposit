#include <windows.h>
#include <fstream>
#include <iterator>
#include "custom_categories.h"
#include "inventory.h"

namespace {
std::string_view Trim(std::string_view text)
{
    const auto start = text.find_first_not_of(" \t\r");
    if (start == text.npos) return {};
    return text.substr(start, text.find_last_not_of(" \t\r") - start + 1);
}

std::string_view Take(std::string_view& rest, char delimiter)
{
    auto end = rest.find(delimiter);
    auto part = Trim(rest.substr(0, end));
    rest.remove_prefix(end == rest.npos ? rest.size() : end + 1);
    return part;
}

constexpr char example[] =
    "; Custom sorting example - remove the leading ; from a rule to enable it.\n"
    "; Name a chest exactly as on the left. Use exact item names, asset IDs or @Materials.\n"
    "; Exact items beat @categories. First match wins. Restart after editing.\n"
    "; Gardening=Climbing Rose,Flower_Pot_Round_Large_Indigo,Reed Seedling\n"
    "; Furniture=Wig Head,Fur Rug,Scaffold I,Scaffold II,Farm Animal Pillow\n"
    "; Cooking=Salt,Flour,Sugar\n"
    "; Brewing=Honey,Water,Chamomile\n";
}

bool CustomCategories::Equal(const char* a, const char* b)
{
    if (!*a || !*b) return false;
    wchar_t x[128], y[128];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, a, -1, x, 128) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, b, -1, y, 128)) return false;
    return CompareStringOrdinal(x, -1, y, -1, TRUE) == CSTR_EQUAL;
}

CustomCategories::CustomCategories(std::string_view ini)
{
    if (ini.starts_with("\xef\xbb\xbf")) ini.remove_prefix(3);
    bool active = false;
    while (!ini.empty()) {
        auto line = Take(ini, '\n');
        if (line.empty() || line.front() == ';' || line.front() == '#') continue;
        if (line.front() == '[') {
            active = Equal(std::string(line).c_str(), "[CustomCategories]");
            hasSection |= active;
            continue;
        }
        if (!active) continue;
        line = line.substr(0, line.find(';'));
        auto chest = Take(line, '=');
        if (chest.empty() || chest.size() >= 96) continue;
        while (!line.empty()) {
            auto item = Take(line, ',');
            if (!item.empty() && item.size() < 96)
                rules.push_back({std::string(chest), std::string(item)});
        }
    }
}

CustomCategories CustomCategories::Load(const char* path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) return CustomCategories("");
    std::string text(std::istreambuf_iterator<char>{file}, {});
    file.close();
    if (text.find('\0') != text.npos) return CustomCategories("");
    // Never rewrite existing rules or character sections on upgrade.
    CustomCategories parsed(text);
    if (text.find("; Custom sorting example") == text.npos) {
        std::ofstream out(path, std::ios::app);
        out << "\n";
        if (!parsed.hasSection) out << "[CustomCategories]\n";
        else out << "; [CustomCategories] - copy rules into your existing section.\n";
        out << example;
    }
    return parsed;
}

const char* CustomCategories::Target(const inv::ItemDesc& d) const
{
    if (!d.known) return nullptr;
    const char* category = nullptr;
    for (const auto& rule : rules) {
        const char* item = rule.item.c_str();
        if (*item == '@') {
            if (!category && Equal(item + 1, inv::CategoryName(d.category))) category = rule.chest.c_str();
        } else if (Equal(item, d.shown) || Equal(item, d.raw) || Equal(item, d.name)) {
            return rule.chest.c_str();
        }
    }
    return category;
}
