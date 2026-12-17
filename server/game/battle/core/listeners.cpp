#include "battle/core/triggers.hpp"

namespace ember {
void notify(const State& s,const Bundle& b,std::vector<Action>& out,const std::string& window,int owner,Id subject,Id card) {
    for(int seat:{s.active,1-s.active}) {
        if(seat!=owner && (window=="castSpell" || window=="afterSpell" || window=="played" || window=="heroAttack" ||
           window=="powerUsed" || window=="summoned" || window=="drew")) continue;
        for(const auto& u:s.players[seat].board) {
            if(u.flags&(Muted|Location)) continue;
            const auto& listener=b.cards.at(u.card);
            if(listener.trigger!=window) continue;
            const auto& filter=listener.effect;
            if(window=="summoned" && u.id==subject) continue;
            if(filter=="overload" && (!card || !b.cards.at(card).overload)) continue;
            if(filter=="holy" && (!card || b.cards.at(card).school!="HOLY")) continue;
            if(filter=="low_attack" && s.power(b,subject)>3) continue;
            if(filter=="self" && u.id!=subject) continue;
            if(filter=="unit" && subject<=2) continue;
            if(filter=="ally" && seat!=owner) continue;
            if(filter.starts_with("race:") && (seat!=owner || !card || !b.cards.at(card).isRace(filter.substr(5)))) continue;
            out.emplace_back(Skill{seat,u.card,u.id,subject});
        }
    }
}
}
