#pragma once
#include "battle/engine.hpp"
#include "battle/core/commands.hpp"
#include "battle/core/board.hpp"
#include "battle/core/triggers.hpp"
#include "battle/core/combat.hpp"
#include "battle/core/skills.hpp"

namespace ember {
// White-box fixtures can inject resolution frames. Production callers use step().
inline bool apply(State& s,const Bundle& b,int side,Command c,Events* events=nullptr) {
    auto result=step(s,b,side,c);
    if(!result) return false;
    s=std::move(result->state);
    if(events) *events=std::move(result->events);
    return true;
}
}
