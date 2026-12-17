#pragma once
#include "battle/state/state.hpp"
#include "battle/model/events.hpp"

namespace ember {
bool cast(State&, const Bundle&, Skill, std::vector<Action>&);
void useMechanic(State&,const Bundle&,Skill,Events&,std::vector<Action>&);
// Native instructions can only be requested by their registered script.
enum class Native {
#define EMBER_NATIVE(script, effect, handler) script##_##effect,
#include "battle/core/native.inc"
#undef EMBER_NATIVE
    offers_idol_unit, offers_idol_spell
};
using NativeHandler=void(State&,const Bundle&,Skill,Events&,std::vector<Action>&,Native);
void requireNative(const Card&);
NativeHandler discover, chooseEffect, resolveLegacy, special;
}
