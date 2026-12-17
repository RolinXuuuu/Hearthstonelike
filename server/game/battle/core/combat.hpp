#pragma once
#include "battle/state/state.hpp"
#include "battle/model/events.hpp"

namespace ember {
void breakWeapon(State&,const Bundle&,int,Events&,std::vector<Action>&);
void strike(State&,const Bundle&,Combat,Events&,std::vector<Action>&);
void afterStrike(State&,const Bundle&,const Damage&,std::vector<Action>&);
void dealDamage(State&,const Bundle&,const Damage&,Events&,std::vector<Action>&);
void deaths(State&,const Bundle&,Events&,std::vector<Action>&);
void finish(State&,int);
}
