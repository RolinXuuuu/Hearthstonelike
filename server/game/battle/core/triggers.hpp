#pragma once
#include "battle/state/state.hpp"
#include "battle/model/events.hpp"
#include "battle/model/command.hpp"

namespace ember {
void notify(const State&,const Bundle&,std::vector<Action>&,const std::string& window,int owner,Id subject,Id card=0);
bool expose(State&,const Bundle&,int,Id,Id,Events&);
bool intercept(State&,const Bundle&,int,Command&,Events&);
void react(State&,const Bundle&,Reaction,Events&,std::vector<Action>&);
Id reveal(State&,const Bundle&,int,const std::string&,Id,Events&);
}
