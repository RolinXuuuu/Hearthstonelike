#pragma once
#include "battle/core/game.hpp"
namespace ember::ai {
struct Weights {
    int leader=6, attack=7, life=4, guard=6, shield=10, hand=8, relic=13, mana=1;
    static Weights load(const std::filesystem::path&);
};
struct Limits { int width=8,depth=8,nodes=1024,millis=50; };
struct Decision { Command command; int nodes=0; };
// The planner only accepts a sanitized observation, including a new RNG stream.
struct Observation { State sample; int side; };
Observation observe(const State&, const Bundle&, int side, uint64_t simSeed);
int score(const State&, int side,const Weights&);
Decision search(const Observation&,const Bundle&,const Weights& = {},Limits = {});
}
