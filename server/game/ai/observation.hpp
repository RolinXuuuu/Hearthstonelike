#pragma once
#include "battle/engine.hpp"
#include <utility>

namespace ember::ai {
// Only observe() can supply a position to a planner or its worker thread.
class Observation {
    State sampled;
    explicit Observation(State&& s):sampled(std::move(s)) {}
    friend Observation observe(const State&,const Bundle&,int,uint64_t);
public:
    const State& sample() const {return sampled;}
    int side() const {return sampled.actor();}
};
Observation observe(const State&,const Bundle&,int side,uint64_t simSeed);
}
