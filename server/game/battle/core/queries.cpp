#include "battle/engine.hpp"
#include <algorithm>
#include <utility>

namespace ember {
std::vector<Command> legal(const State& s,const Bundle& b,int side) {
    std::vector<Command> out;
    if(side<0 || side>1 || s.content!=b.hash || s.phase==Phase::Finished) return out;
    const auto& p=s.players[side];
    const auto& enemy=s.players[1-side];
    if(s.phase==Phase::Mulligan) {
        if(!p.kept) for (int mask=0;mask<(1<<p.hand.size());++mask) out.push_back({Move::Keep,mask});
        return out;
    }
    if (s.actor()!=side) return out;
    if(auto* q=s.prompt()) {
        for(auto answer:q->options) out.push_back({Move::Choose,0,answer,q->id});
        return out;
    }
    if(s.phase!=Phase::Main) return out;
    auto targets=[&](Move m,int from,const std::string& rule) {
        if(rule=="none" || (rule=="requiresAlly" && std::ranges::any_of(p.board,[](const Unit& u){return !u.absent();})))
            out.push_back({m,from});
        if(rule=="none" || rule=="requiresAlly") return;
        if(!enemy.invulnerable(b) && (rule=="enemy" || rule=="character" || rule=="hero")) out.push_back({m,from,leader(1-side)});
        if(rule=="friendly" || rule=="character" || rule=="hero") out.push_back({m,from,leader(side)});
        auto accepts=[&](const Unit& u,bool own) {
            if(rule=="foeSite") return !own && u.location();
            if(u.absent() || (!own && (u.flags&(Hidden|Immune)))) return false;
            if(rule=="bigUnit") return s.power(b,u.id)>=7;
            if(rule=="foeGuard") return !own && bool(u.flags&Guard);
            if(u.flags&Elusive) {
                if(m==Move::Power) return false;
                if(m==Move::Play && b.cards.at(p.hand[from].card).kind=="spell") return false;
            }
            if(rule=="borrow") return !own && s.power(b,u.id)<=3 && p.board.size()<fieldCap;
            if(rule=="unit" || rule=="character") return true;
            if(rule=="ally" || rule=="friendly") return own;
            if(rule=="enemy" || rule=="foeUnit") return !own;
            if(rule=="woundedFoe") return !own && u.hp<u.maxHp;
            if(rule=="woundedUnit") return u.hp<u.maxHp;
            if(rule=="unhurtUnit") return u.hp==u.maxHp;
            if(rule=="smallFoe") return !own && s.power(b,u.id)<=2 && p.board.size()+1<fieldCap;
            if(rule=="weakUnit") return s.power(b,u.id)<=3;
            if(rule=="strongUnit") return s.power(b,u.id)>=5;
            const auto& card=b.cards.at(u.card);
            if(rule=="murloc") return card.isRace("MURLOC");
            if(rule=="ownUndead") return own && card.isRace("UNDEAD");
            if(rule=="ownDemon") return own && card.isRace("DEMON");
            if(rule=="ownBeast") return own && card.isRace("BEAST");
            return false;
        };
        for(auto& u:p.board) if(accepts(u,true)) out.push_back({m,from,u.id});
        for(auto& u:enemy.board) if(accepts(u,false)) out.push_back({m,from,u.id});
    };
    for(int i=0;i<int(p.hand.size());++i) {
        const auto& slot=p.hand[i];
        const auto& card=b.cards.at(slot.card);
        const bool permanent=card.usesBoardSlot();
        if(card.tradeable && !p.deck.empty() && p.mana>0) out.push_back({Move::Trade,i,0,0,slot.instance});
        if((!p.weapon && (card.effect=="poison_blade" || card.effect=="flurry")) ||
            !s.price(b,side,i).affordable(p) ||
            (permanent && p.board.size()>=fieldCap) ||
            (card.kind=="secret" && (p.secrets.size()>=secretCap || std::ranges::find(p.secrets,card.id)!=p.secrets.end())) ||
            ((card.script=="copy" || card.effect=="steal") && p.board.size()>=fieldCap)) continue;
        const auto start=out.size();
        const bool inactive=(card.effect=="if_equipped" && !p.weapon) || (card.effect=="if_attacked" && !p.attacked) ||
            (card.kind=="unit" && card.combo && !p.played());
        targets(Move::Play,i,card.kind=="location" || inactive?"none":card.target);
        if(out.size()==start && card.trigger=="battlecry" && card.kind=="unit")
            out.push_back({Move::Play,i});
        const auto stop=out.size();
        for(auto j=start;j<stop;++j) {
            out[j].instance=slot.instance;
            if(!permanent) continue;
            for(int pos=1;pos<=int(p.board.size());++pos) {
                auto move=out[j]; move.position=pos;
                out.push_back(move);
            }
        }
    }
    const auto& power=p.power(b);
    const bool summons=power.effect=="ghoul" || power.effect=="totem" || power.effect=="recruit" || power.effect=="infernal";
    if(!p.usedPower && p.mana>=p.powerCost(b) && (!summons || p.board.size()<fieldCap) &&
        (power.effect!="totem" || !p.availableTotems(power).empty())) targets(Move::Power,0,power.target);
    const bool blocked=std::ranges::none_of(p.board,[](auto& u){return !u.absent() && (u.flags&IgnoreGuard);}) &&
        std::ranges::any_of(enemy.board,[](auto& u){return !u.absent() && (u.flags&Guard) && !(u.flags&(Hidden|Immune));});
    auto attack=[&](Id id,bool unitsOnly=false) {
        if(s.power(b,id)<=0) return;
        if(!blocked && !unitsOnly && !enemy.invulnerable(b)) out.push_back({Move::Attack,id,leader(1-side)});
        for(auto& v:enemy.board) if(!v.absent() && !(v.flags&(Hidden|Immune)) && (!blocked || (v.flags&Guard))) out.push_back({Move::Attack,id,v.id});
    };
    for(auto& u:p.board) if(s.canAct(side,u) && !(u.flags&Frozen)) {
        if(u.location()) targets(Move::Activate,u.id,b.cards.at(u.card).target);
        else attack(u.id,u.fresh && !(s.flags(side,u)&Charge));
    }
    if(!p.frozen && (!p.attacked || (p.weapon && (b.cards.at(p.weapon).flags&Windfury) && p.swings<2)))
        attack(leader(side),b.effect(p.weapon)=="armor_blade");
    out.push_back({Move::End});
    return out;
}
}
