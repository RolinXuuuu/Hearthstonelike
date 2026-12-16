#include "battle/core/game.hpp"
#include <algorithm>

namespace ember {
namespace {
bool beside(const Player& p,Id source,Id effect,bool includeSource=false) {
    const auto it=std::ranges::find(p.board,source,&Unit::id);
    if(it==p.board.end()) return false;
    auto active=[&](auto& u){return u.card==effect && u.hp>0 && !(u.flags&Muted);};
    return (includeSource && active(*it)) || (it!=p.board.begin() && active(*(it-1))) ||
        (it+1!=p.board.end() && active(*(it+1)));
}
}

void strike(State& s,const Bundle&,Combat op,Events& ev,std::vector<Action>& out) {
    auto& p=s.players[op.side];
    auto it=std::ranges::find(p.board,op.source,&Unit::id);
    auto target=s.find(op.target);
    if(it==p.board.end() || it->absent() || (op.target>2 && (!target || target->absent()))) return;
    const bool automatic=op.mode!=AttackMode::Normal;
    if(automatic && (it->flags&(Frozen|Pacifist) || s.power(it->id)<=0)) return;
    if(op.mode==AttackMode::Duel && (!target || (target->flags&Immune) ||
       (target->hp==1 && !(target->flags&Shield) && s.players[1-op.side].lastStand))) return;
    if(automatic) {
        it->flags&=~Hidden;
        ev.push_back({"attack",it->id,op.target});
    }
    for(auto remaining:p.crusades) {it->attack+=2; ++it->hp; ++it->maxHp;}
    for(int i:{0,1}) for(int n=0;n<it->wisdom[i];++n) out.emplace_back(Draw{i});
    if(!(it->flags&Muted)) {
        if(it->card==1066858) out.emplace_back(ZoneChange{op.side,ZoneOp::HandBuff,0,1});
        if(it->card==1120463) out.emplace_back(PileChange{op.side,PileOp::Generate,"other"});
    }
    Damage batch{{{op.target,s.power(it->id)}}};
    batch.attacker=it->id; batch.owner=op.side; batch.strikeFlags=it->flags;
    if(it->flags&LifeSteal) batch.drain=leader(op.side);
    if(target) {
        const int owner=std::ranges::find(p.board,op.target,&Unit::id)==p.board.end()?1-op.side:op.side;
        batch.hits.emplace_back(it->id,beside(p,it->id,1109166)?0:s.power(op.target));
        batch.counterDrain=target->flags&LifeSteal?leader(owner):0;
        batch.counterFlags=target->flags;
        if(it->trait==Trait::Cleave || (it->card==1109169 && !(it->flags&Muted))) {
            const auto& line=s.players[owner].board;
            auto center=std::ranges::find(line,op.target,&Unit::id);
            if(center!=line.begin() && !(center-1)->absent()) batch.hits.emplace_back((center-1)->id,s.power(it->id));
            if(center+1!=line.end() && !(center+1)->absent()) batch.hits.emplace_back((center+1)->id,s.power(it->id));
        }
    }
    out.emplace_back(std::move(batch));
}

void afterStrike(State& s,const Damage& hit,std::vector<Action>& out) {
    const Id target=hit.hits.front().first;
    auto& p=s.players[hit.owner];
    auto victim=s.find(target);
    auto attacker=std::ranges::find(p.board,hit.attacker,&Unit::id);
    if(hit.attacker<=2) {
        for(auto& u:p.board) if(u.card==1066176 && !(u.flags&Muted) && u.hp>0)
            out.emplace_back(Combat{hit.owner,u.id,target,AttackMode::Forced});
    } else if(attacker!=p.board.end()) {
        if(beside(p,attacker->id,1127407,true)) out.emplace_back(AddCard{hit.owner,1069625});
        if(victim && victim->hp<=0 && attacker->hp>0 && !(attacker->flags&Muted)) {
            if(attacker->card==1109168) {attacker->attacks=0; attacker->ready=true;}
            if(attacker->card==1120428) for(int i=0;i<2;++i) out.emplace_back(PileChange{hit.owner,PileOp::Recruit,"race:MURLOC"});
        }
    }
    if(victim && victim->hp>0 && victim->card==1129168 && !(victim->flags&Muted)) {
        Damage pulse{{{leader(hit.owner),1}}};
        for(auto& u:p.board) if(!u.absent() && u.hp>0) pulse.hits.emplace_back(u.id,1);
        out.emplace_back(std::move(pulse));
    }
}
}
