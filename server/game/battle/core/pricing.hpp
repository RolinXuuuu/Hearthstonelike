#pragma once
#include "battle/state/state.hpp"
#include "battle/model/events.hpp"

namespace ember {
void payForPlay(State&,const Bundle&,int side,int slot,Id freeCard,Events&);
}
