#include "battle/core/game.hpp"
#include <algorithm>

namespace ember {
void changeZone(State& s,const Bundle& b,const ZoneChange& action,Events& ev) {
    const int side=action.side;
    auto& p=s.players.at(side);
    auto& foe=s.players[1-side];
    const Id hero=leader(side);
    switch(action.op) {
    case ZoneOp::Bounce: {
        auto it=std::ranges::find(p.board,action.target,&Unit::id);
        if(it==p.board.end()) return;
        if(p.hand.size()>=handCap) {it->hp=0; return;}
        auto slot=p.fresh(it->card);
        slot.discount=action.amount;
        p.hand.push_back(slot);
        ev.push_back({"return",hero,it->id,it->card});
        p.board.erase(it);
        break;
    }
    case ZoneOp::CopyHand: {
        if(foe.hand.empty() || p.hand.size()>=handCap) return;
        auto slot=foe.hand[s.random(uint32_t(foe.hand.size()))];
        slot.instance=p.nextInstance++;
        p.hand.push_back(slot);
        ev.push_back({"copy",hero}); // The copied identity is private.
        break;
    }
    case ZoneOp::Discard: {
        if(p.hand.empty()) return;
        auto it=p.hand.begin()+s.random(uint32_t(p.hand.size()));
        ev.push_back({"discard",hero,0,it->card});
        p.hand.erase(it);
        break;
    }
    case ZoneOp::HandBuff:
        for(auto& slot:p.hand) if(b.cards.at(slot.card).kind=="unit") {
            slot.attack+=action.amount;
            slot.health+=action.amount;
        }
        ev.push_back({"hand_buff",hero,0,action.amount});
        break;
    case ZoneOp::Steal: {
        auto it=std::ranges::find(foe.board,action.target,&Unit::id);
        if(it==foe.board.end() || p.board.size()>=fieldCap) return;
        it->ready=(it->flags&Charge)!=0; it->attacks=0;
        p.board.push_back(*it);
        ev.push_back({"control",hero,it->id,it->card});
        foe.board.erase(it);
        break;
    }
    case ZoneOp::Destroy:
        for(auto& owner:s.players) for(auto& u:owner.board) if(!u.location() && u.id==action.target) u.hp=0;
        break;
    case ZoneOp::SetAttack:
    case ZoneOp::SetHealth:
    case ZoneOp::SwapStats: {
        if(action.op==ZoneOp::SetHealth && (action.target==1 || action.target==2)) {
            auto& hp=s.players[action.target-1].hp;
            ev.push_back({"life_delta",hero,action.target,action.amount-hp});
            hp=action.amount;
            break;
        }
        for(auto& owner:s.players) for(auto& u:owner.board) if(u.id==action.target && !u.location()) {
            const int atk=s.power(u.id),life=u.hp;
            if(action.op!=ZoneOp::SetHealth) {
                u.attack=action.op==ZoneOp::SwapStats?life:action.amount;
                ev.push_back({"power_delta",hero,u.id,s.power(u.id)-atk});
            }
            if(action.op!=ZoneOp::SetAttack) {
                u.maxHp=u.hp=action.op==ZoneOp::SwapStats?atk:action.amount;
                ev.push_back({"life_delta",hero,u.id,u.hp-life});
            }
        }
        break;
    }
    case ZoneOp::DestroyRandom: {
        std::vector<Unit*> candidates;
        for(auto& u:foe.board) if(!u.location()) candidates.push_back(&u);
        if(!candidates.empty()) candidates[s.random(uint32_t(candidates.size()))]->hp=0;
        break;
    }
    case ZoneOp::DestroyAll:
        for(auto& owner:s.players) for(auto& u:owner.board) u.hp=0;
        break;
    }
}
}
