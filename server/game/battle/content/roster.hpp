#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ember {
struct DeckRule {
    std::vector<int> classes;
    int limit{};
    std::array<int,3> runes{};
    bool allows(int hero) const;
};
struct HeroDefinition {
    int power{};
    std::vector<int32_t> deck;
};
struct Roster {
    std::string version;
    std::map<int,HeroDefinition> heroes;
    std::map<int32_t,DeckRule> cards;
    bool valid(int hero, const std::vector<int32_t>& ids, bool complete=true) const;
};
}
