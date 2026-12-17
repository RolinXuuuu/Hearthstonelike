#include "battle/core/board.hpp"
#include "battle/core/combat.hpp"
#include "battle/core/resolution.hpp"
#include <algorithm>

namespace ember {
void expireEffects(State& s,Events& ev,bool start) {
    for(int seat:{0,1}) {
        auto& board=s.players[seat].board;
        for(auto it=board.begin();it!=board.end();) {
            auto& u=*it;
            if(start) {
                const bool concealed=u.mods.has(UnitMod::Conceal);
                for(const auto& m:u.mods.entries) if(m.rule==UnitMod::Destroy && m.until.tick<=s.turn) u.hp=0;
                u.mods.start(s.turn);
                if(concealed && !u.mods.has(UnitMod::Conceal)) {
                    u.flags&=~Hidden;
                    ev.push_back({EventKind::StatusRemove,0,u.id,Hidden});
                }
                ++it; continue;
            }
            const int before=u.mods.sum(UnitMod::Attack);
            u.mods.end(seat==s.active);
            const int delta=u.mods.sum(UnitMod::Attack)-before;
            if(delta) ev.push_back({EventKind::PowerDelta,0,u.id,delta});
            if(u.flags&Immune) {u.flags&=~Immune; ev.push_back({EventKind::StatusRemove,0,u.id,Immune});}
            if(u.returnTo && u.returnTo!=leader(seat) && u.hp>0) {
                const Id hero=u.returnTo;
                auto& dest=s.players.at(hero-1).board;
                u.returnTo=0;
                if(dest.size()>=fieldCap) u.hp=0;
                else {
                    u.ready=false; u.fresh=true;
                    ev.push_back({EventKind::Control,hero,u.id,u.card});
                    dest.push_back(std::move(u)); it=board.erase(it); continue;
                }
            }
            ++it;
        }
    }
}

namespace {
void changeZone(State& s,const Bundle& b,const ZoneChange& action,Events& ev,Cause cause) {
    const int side=action.side;
    const auto by=origin(side,cause);
    auto& p=s.players.at(side);
    auto& foe=s.players[1-side];
    const Id hero=leader(side);
    switch(action.op) {
    case ZoneOp::Bounce: {
        for(int owner:{side,1-side}) {
            auto& dest=s.players[owner];
            auto it=std::ranges::find(dest.board,action.target,&Unit::id);
            if(it==dest.board.end() || it->absent()) continue;
            if(dest.hand.size()>=handCap) {it->hp=0; return;}
            auto slot=dest.fresh(it->card);
            slot.discount=action.amount;
            dest.hand.push_back(slot);
            ev.push_back({EventKind::Return,leader(owner),it->id,it->card});
            dest.board.erase(it);
            break;
        }
        break;
    }
    case ZoneOp::CopyHand: {
        if(foe.hand.empty() || p.hand.size()>=handCap) return;
        auto slot=foe.hand[s.random(uint32_t(foe.hand.size()))];
        slot.instance=p.nextInstance++;
        p.hand.push_back(slot);
        ev.push_back({EventKind::Copy,hero}); // The copied identity is private.
        break;
    }
    case ZoneOp::Discard: {
        if(p.hand.empty()) return;
        auto it=p.hand.begin()+s.random(uint32_t(p.hand.size()));
        ev.push_back({EventKind::Discard,hero,0,it->card});
        p.hand.erase(it);
        break;
    }
    case ZoneOp::DiscardAll:
        for(const auto& slot:p.hand) ev.push_back({EventKind::Discard,hero,0,slot.card});
        p.hand.clear();
        break;
    case ZoneOp::HandBuff:
        for(auto& slot:p.hand) if(b.cards.at(slot.card).kind=="unit" &&
            (!action.target || (b.cards.at(slot.card).flags&action.target))) {
            slot.attack+=action.amount;
            slot.health+=action.amount;
        }
        ev.push_back({EventKind::HandBuff,hero,0,action.amount});
        break;
    case ZoneOp::Borrow:
    case ZoneOp::Steal: {
        auto it=std::ranges::find(foe.board,action.target,&Unit::id);
        if(it==foe.board.end() || it->absent() || p.board.size()>=fieldCap) return;
        it->ready=(it->flags&(Charge|Rush))!=0; it->attacks=0; it->fresh=true;
        it->returnTo=0;
        if(action.op==ZoneOp::Borrow) {it->returnTo=leader(1-side); it->ready=true; it->fresh=false;}
        p.board.push_back(*it);
        ev.push_back({EventKind::Control,hero,it->id,it->card});
        foe.board.erase(it);
        break;
    }
    case ZoneOp::Destroy:
        for(auto& owner:s.players) for(auto& u:owner.board) if(!u.absent() && u.id==action.target) u.hp=0;
        break;
    case ZoneOp::LastStand: p.mods.add(PlayerMod::DamageFloor,by,turnEnd); break;
    case ZoneOp::Expose:
        for(auto& player:s.players) for(auto& u:player.board) if(u.flags&Hidden) {
            u.flags&=~Hidden; u.mods.remove(UnitMod::Conceal); ev.push_back({EventKind::StatusRemove,hero,u.id,Hidden});
        }
        for(Id id:foe.secrets) ev.push_back({EventKind::Reveal,leader(1-side),0,id});
        foe.secrets.clear();
        break;
    case ZoneOp::Temporary:
    case ZoneOp::Conceal:
    case ZoneOp::Doom:
    case ZoneOp::Legacy:
        for(auto& player:s.players) for(auto& u:player.board) if(!u.absent() && u.id==action.target) {
            if(action.op==ZoneOp::Temporary) {
                u.mods.add(UnitMod::Attack,by,turnEnd,{action.amount});
                ev.push_back({EventKind::PowerDelta,hero,u.id,action.amount});
            } else if(action.op==ZoneOp::Legacy) {
                if(u.mods.sum(UnitMod::SummonOnDeath)>=64) throw std::runtime_error("legacy limit");
                u.mods.add(UnitMod::SummonOnDeath,by,{},{.card=action.amount});
            } else if(action.op==ZoneOp::Doom) {
                u.mods.add(UnitMod::Destroy,by,turnStart(s.turn+2));
            } else if(!(u.flags&Hidden) || u.mods.has(UnitMod::Conceal)) {
                u.mods.add(UnitMod::Conceal,by,turnStart(s.turn+2));
                u.flags|=Hidden; ev.push_back({EventKind::StatusAdd,hero,u.id,Hidden});
            }
        }
        break;
    case ZoneOp::SetAttack:
    case ZoneOp::SetHealth:
    case ZoneOp::SwapStats: {
        if(action.op==ZoneOp::SetHealth && (action.target==1 || action.target==2)) {
            auto& hp=s.players[action.target-1].hp;
            ev.push_back({EventKind::LifeDelta,hero,action.target,action.amount-hp});
            hp=action.amount;
            break;
        }
        for(auto& owner:s.players) for(auto& u:owner.board) if(u.id==action.target && !u.absent()) {
            const int atk=s.power(b,u.id),life=u.hp;
            if(action.op!=ZoneOp::SetHealth) {
                u.mods.remove(UnitMod::Attack);
                u.attack=action.op==ZoneOp::SwapStats?life:action.amount;
                ev.push_back({EventKind::PowerDelta,hero,u.id,s.power(b,u.id)-atk});
            }
            if(action.op!=ZoneOp::SetAttack) {
                // Set the intrinsic health, then reapply live auras. Removing an aura
                // later must never subtract a bonus the replacement value did not get.
                u.maxHp=u.hp=(action.op==ZoneOp::SwapStats?atk:action.amount)+u.auraLife;
                ev.push_back({EventKind::LifeDelta,hero,u.id,u.hp-life});
            }
        }
        break;
    }
    case ZoneOp::DestroyRandom: {
        std::vector<Unit*> candidates;
        for(auto& u:foe.board) if(!u.absent()) candidates.push_back(&u);
        if(!candidates.empty()) candidates[s.random(uint32_t(candidates.size()))]->hp=0;
        break;
    }
    case ZoneOp::DestroyAll:
        for(auto& owner:s.players) for(auto& u:owner.board) if(!u.sleep) u.hp=0;
        break;
    case ZoneOp::DestroyUnits:
    case ZoneOp::Cull:
    case ZoneOp::Brawl: {
        std::vector<Unit*> group;
        for(auto& owner:s.players) for(auto& u:owner.board) {
            if(u.absent() || u.id==action.target) continue;
            if(action.op==ZoneOp::Cull && s.power(b,u.id)<action.amount) continue;
            group.push_back(&u);
        }
        if(action.op==ZoneOp::Brawl && !group.empty()) group.erase(group.begin()+s.random(uint32_t(group.size())));
        for(auto* u:group) u->hp=0;
        break;
    }
    }
}

}

void ActionResolver::operator()(const ZoneChange& op) {
    changeZone(s,b,op,ev,cause);
    deaths(s,b,ev,children);
}
}
