#pragma once
#include "ai/observation.hpp"
#include <filesystem>
namespace ember::ai {
struct Weights {
    int leader=6, attack=7, life=4, guard=6, shield=10, hand=8, relic=13, mana=1;
    static Weights load(const std::filesystem::path&);
};
struct Limits { int width=8,depth=8,nodes=1024,millis=50; };
struct Decision { Command command; int nodes=0; };
Decision search(const Observation&,const Bundle&,const Weights& = {},Limits = {});
}
