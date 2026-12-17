#pragma once
#include "battle/state/state.hpp"
#include "battle/model/events.hpp"

namespace ember {
void changePile(State&,const Bundle&,const PileChange&,Events&,std::vector<Action>&);
void expireEffects(State&,Events&,bool start);
void take(Player&);
void onDraw(State&,const Bundle&,int,std::vector<Action>&);
Id randomUnit(State&,const Bundle&,int cost,const std::string& filter={});
void refreshAuras(State&,const Bundle&);
void shieldLost(State&,const Bundle&,Id);

inline Unit* unit(State& s,Id id) {
    for(auto& p:s.players) for(auto& u:p.board) if(u.id==id) return &u;
    return nullptr;
}
}
