#include "battle/core/combat.hpp"
#include "battle/core/resolution.hpp"
#include <algorithm>

namespace ember {
namespace {
const Card* beside(const Player& p,const Bundle& b,Id source,std::string_view effect,bool includeSource=false) {
    const auto it=std::ranges::find(p.board,source,&Unit::id);
    if(it==p.board.end()) return nullptr;
    auto active=[&](const Unit& u){return u.hp>0 && !(u.flags&Muted) && b.effect(u.card)==effect;};
    if(includeSource && active(*it)) return &b.cards.at(it->card);
    if(it!=p.board.begin() && active(*(it-1))) return &b.cards.at((it-1)->card);
    if(it+1!=p.board.end() && active(*(it+1))) return &b.cards.at((it+1)->card);
    return nullptr;
}
}

void strike(State& s,const Bundle& b,Combat op,Events& ev,std::vector<Action>& out) {
    auto& p=s.players[op.side];
    auto it=std::ranges::find(p.board,op.source,&Unit::id);
    auto target=s.find(op.target);
    if(it==p.board.end() || it->absent() || (op.target>2 && (!target || target->absent()))) return;
    const bool automatic=op.mode!=AttackMode::Normal;
    if(automatic && (it->flags&(Frozen|Pacifist) || s.power(b,it->id)<=0)) return;
    if(op.mode==AttackMode::Duel && (!target || (target->flags&Immune) ||
       (target->hp==1 && !(target->flags&Shield) && s.players[1-op.side].mods.has(PlayerMod::DamageFloor)))) return;
    if(automatic) {
        it->flags&=~Hidden;
        ev.push_back({EventKind::Attack,it->id,op.target});
    }
    for(const auto& m:p.mods.entries) if(m.rule==PlayerMod::StrikeBuff) {
        it->attack+=m.value.amount; it->hp+=m.value.health; it->maxHp+=m.value.health;
    }
    for(const auto& m:it->mods.entries) if(m.rule==UnitMod::DrawOnStrike)
        out.emplace_back(Draw{m.by.side});
    if(!(it->flags&Muted)) {
        if(b.effect(it->card)=="train_hand") out.emplace_back(ZoneChange{op.side,ZoneOp::HandBuff,0,1});
        if(b.effect(it->card)=="other_class") out.emplace_back(PileChange{op.side,PileOp::Generate,"other"});
    }
    Damage batch{{{op.target,s.power(b,it->id)}}};
    batch.attacker=it->id; batch.owner=op.side; batch.strikeFlags=it->flags;
    if(it->flags&LifeSteal) batch.drain=leader(op.side);
    if(target) {
        const int owner=std::ranges::find(p.board,op.target,&Unit::id)==p.board.end()?1-op.side:op.side;
        batch.hits.emplace_back(it->id,beside(p,b,it->id,"safe_neighbors")?0:s.power(b,op.target));
        batch.counterDrain=target->flags&LifeSteal?leader(owner):0;
        batch.counterFlags=target->flags;
        if(it->trait==Trait::Cleave) {
            const auto& line=s.players[owner].board;
            auto center=std::ranges::find(line,op.target,&Unit::id);
            if(center!=line.begin() && !(center-1)->absent()) batch.hits.emplace_back((center-1)->id,s.power(b,it->id));
            if(center+1!=line.end() && !(center+1)->absent()) batch.hits.emplace_back((center+1)->id,s.power(b,it->id));
        }
    }
    out.emplace_back(std::move(batch));
}

void afterStrike(State& s,const Bundle& b,const Damage& hit,std::vector<Action>& out) {
    const Id target=hit.hits.front().first;
    auto& p=s.players[hit.owner];
    auto victim=s.find(target);
    auto attacker=std::ranges::find(p.board,hit.attacker,&Unit::id);
    if(hit.attacker<=2) {
        for(auto& u:p.board) if(b.effect(u.card)=="pursue" && !(u.flags&Muted) && u.hp>0)
            out.emplace_back(Combat{hit.owner,u.id,target,AttackMode::Forced});
    } else if(attacker!=p.board.end()) {
        if(const auto* source=beside(p,b,attacker->id,"bolt_on_strike",true))
            out.emplace_back(AddCard{hit.owner,source->offers.at(0)});
        if(victim && victim->hp<=0 && attacker->hp>0 && !(attacker->flags&Muted)) {
            if(b.effect(attacker->card)=="repeat_strike") {attacker->attacks=0; attacker->ready=true;}
            if(b.effect(attacker->card)=="recruit_murlocs") for(int i=0;i<2;++i) out.emplace_back(PileChange{hit.owner,PileOp::Recruit,"race:MURLOC"});
        }
    }
    if(victim && victim->hp>0 && b.effect(victim->card)=="spines" && !(victim->flags&Muted)) {
        Damage pulse{{{leader(hit.owner),1}}};
        for(auto& u:p.board) if(!u.absent() && u.hp>0) pulse.hits.emplace_back(u.id,1);
        out.emplace_back(std::move(pulse));
    }
}

void ActionResolver::operator()(const Combat& op) {
    strike(s,b,op,ev,children);
    // A duel repeats at the same depth, after all consequences of the
    // previous exchange. Global action limits still apply.
    if(op.mode==AttackMode::Duel && !children.empty()) s.queue.push_back({op,depth,cause});
}
}
