#pragma once
#include "battle/state/state.hpp"
#include "battle/model/events.hpp"
#include "battle/model/command.hpp"

namespace ember {
void execute(State&,const Bundle&,int,Command,Events&,Id freeCard=0);
void resolve(State&, const Bundle&, Events&);
void advanceTurn(State&,const Bundle&,Advance,Events&,std::vector<Action>&);
}
