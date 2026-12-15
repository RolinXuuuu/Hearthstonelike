#pragma once
#include "battle/core/game.hpp"
namespace ember {
struct Step {int side; Command cmd; std::string origin, after;};
struct Record {
    uint64_t seed;
    std::array<int,2> factions;
    std::array<Deck,2> decks;
    std::string content;
    int first;
    std::vector<Step> steps;
    void append(const State& s,int side,Command cmd,std::string origin);
    void save(const std::filesystem::path&) const;
    static Record load(const std::filesystem::path&);
    State play(const Bundle&,int through=-1,bool verbose=false) const;
};
}
