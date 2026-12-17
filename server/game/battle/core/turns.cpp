#include "battle/core/board.hpp"
#include "battle/core/combat.hpp"
#include "battle/core/commands.hpp"
#include "battle/core/resolution.hpp"
#include "battle/core/triggers.hpp"
#include <algorithm>
#include <utility>

namespace ember {
namespace {
void triggers(const State& s,const Bundle& b,int side,const std::string& type,std::vector<Action>& out) {
    const auto& p=s.players[side];
    for (auto& u:p.board) if (!(u.flags&Muted) && b.cards.at(u.card).trigger==type)
        out.emplace_back(Skill{side,u.card,u.id});
    if(p.relic && b.cards.at(p.relic).trigger==type) out.emplace_back(Skill{side,p.relic});
}
}

void advanceTurn(State& s,const Bundle& b,Advance op,Events& ev,std::vector<Action>& children) {
    s.phase=op.phase;
    if(op.phase==Phase::TurnEnd) {
        triggers(s,b,s.active,"end",children);
        for(const auto& m:s.players[s.active].mods.entries) if(m.rule==PlayerMod::EndDamage)
            children.emplace_back(Damage{{{leader(1-s.active),m.value.amount}}});
        notify(s,b,children,"eachEnd",s.active,leader(s.active));
        for(auto& u:s.players[s.active].board) if((u.flags&Frozen) && u.ready) {
            u.flags&=~Frozen; ev.push_back({EventKind::StatusRemove,0,u.id,Frozen});
        }
        children.emplace_back(Expire{s.active});
        children.emplace_back(Advance{Phase::TurnStart});
    } else if(op.phase==Phase::TurnStart) {
        if(s.turn++) s.active=1-s.active;
        auto& p=s.players[s.active];
        p.crystals=std::min(p.crystals+1,manaCap);
        p.locked=std::min(p.crystals,std::exchange(p.overload,0));
        p.mana=p.crystals-p.locked;
        p.plays.advance();
        for(auto& seat:s.players) seat.grave.advance();
        for(const auto& m:p.mods.entries) if(m.rule==PlayerMod::ReturnNext)
            children.emplace_back(AddCard{s.active,m.value.card});
        p.mods.remove(PlayerMod::ReturnNext);
        p.attacked=false;
        p.swings=0;
        p.usedPower=false;
        for(auto& u:p.board) {
            if(u.cooldown>0) --u.cooldown;
            u.ready=!u.cooldown; u.attacks=0; u.fresh=false;
            if(u.sleep && !--u.sleep) {u.fresh=true; ev.push_back({EventKind::Awaken,u.id,0,u.card});}
        }
        ev.push_back({EventKind::Turn,leader(s.active),0,s.turn});
        expireEffects(s,ev,true);
        deaths(s,b,ev,children);
        children.emplace_back(Draw{s.active});
        triggers(s,b,s.active,"start",children);
        notify(s,b,children,"eachStart",s.active,leader(s.active));
        children.emplace_back(Advance{Phase::Main});
    }
}

void ActionResolver::operator()(const Advance& op) {
    advanceTurn(s,b,op,ev,children);
}

void ActionResolver::operator()(const Expire& op) {
    auto& p=s.players.at(op.side);
    p.bonusAttack=0;
    for(int seat:{0,1}) s.players[seat].mods.end(seat==op.side);
    for(auto& seat:s.players) seat.healed=seat.heroHealed=false;
    std::erase_if(p.hand,[](const auto& slot){return slot.temporary;});
    for(int i:{0,1}) if(std::exchange(s.players[i].immune,false)) ev.push_back({EventKind::StatusRemove,0,leader(i),Immune});
    if(p.frozen && !p.attacked) {
        p.frozen=false;
        ev.push_back({EventKind::StatusRemove,0,leader(op.side),Frozen});
    }
    for(auto& u:p.board) if(u.flags&Ephemeral) u.hp=0;
    expireEffects(s,ev,false);
    deaths(s,b,ev,children);
}
}
