#include "battle/core/board.hpp"
#include "battle/core/combat.hpp"
#include "battle/core/resolution.hpp"
#include "battle/core/triggers.hpp"
#include <algorithm>
#include <utility>

namespace ember {
namespace {
// The printed form is shared by entry, rebirth and transformation. Temporary
// bonuses, attack budget and the identity belong to the specific transition.
Unit baseUnit(Id id,const Card& card) {
    Unit u{id,card.id,card.attack,card.health,card.health,card.flags};
    u.trait=card.trait;
    u.tribes=card.tribes;
    if(card.effect=="dormant") u.sleep=2;
    if(card.effect=="inheritance") u.spellBonus=1;
    return u;
}
}

void ActionResolver::operator()(const Summon& op) {
    auto& p=s.players.at(op.side);
    if(p.board.size()>=fieldCap) return;
    if(++s.births>64) throw std::runtime_error("summon budget exceeded");
    auto& card=b.cards.at(op.card);
    const Id id=s.nextId++;
    const auto at=op.right?size_t(std::ranges::find(p.board,op.right,&Unit::id)-p.board.begin()):
        op.position<0?p.board.size():std::min(size_t(op.position),p.board.size());
    const int flags=(op.reborn?card.flags&~Reborn:card.flags)|(op.frozen?Frozen:0)|op.extraFlags;
    auto incoming=baseUnit(id,card);
    incoming.attack+=op.attack;
    incoming.maxHp+=op.health;
    incoming.hp=(op.reborn || op.rescue)?1:incoming.maxHp;
    incoming.flags=flags;
    incoming.ready=flags&(Charge|Rush);
    incoming.fresh=true;
    if(op.inherited) incoming.mods.add(UnitMod::PassOnDeath,{op.side,card.id,id},{},{op.inherited});
    incoming.spellBonus+=inheritedSpellPower(op.inherited);
    incoming.attack+=p.mods.sum(PlayerMod::SummonBuff,card.id);
    p.board.insert(p.board.begin()+at,std::move(incoming));
    if(op.copy) if(auto original=s.find(op.copy)) {
        auto& clone=p.board[at];
        clone=*original; clone.id=id; clone.attacks=0; clone.fresh=true; clone.returnTo=0;
        clone.ready=bool(clone.flags&(Charge|Rush));
    }
    if(flags&Location) {
        p.board[at].ready=true;
        ev.push_back({EventKind::Build,leader(op.side),id,op.card});
        return;
    }
    ev.push_back({EventKind::Summon,leader(op.side),id,op.card});
    if(!op.enter && !op.reborn && !op.duplicate) {
        int copies=1;
        for(auto& u:p.board) if(u.id!=id && b.effect(u.card)=="double_summon" && !(u.flags&Muted)) copies*=2;
        auto extra=op; extra.duplicate=true;
        for(int n=1;n<copies && p.board.size()+n<=fieldCap;++n) children.emplace_back(extra);
    }
    const bool battlecry=card.trigger=="battlecry" || card.trigger=="enterDeath";
    if(card.script!="none" && ((op.enter && battlecry) ||
       (card.trigger=="enter" && (op.enter || card.target=="none"))))
        children.emplace_back(Skill{op.side,op.card,id,op.target,0,0,0,op.edge,
            at+1<p.board.size()?p.board[at+1].id:0});
    if(p.board[at].sleep) return;
    if(b.effect(p.weapon)=="justice") {
        children.emplace_back(Modify{id,1,1});
        if(!--p.durability) breakWeapon(s,b,op.side,ev,children);
    }
    notify(s,b,children,"summoned",op.side,id,op.card);
    if(op.enter && !s.players[1-op.side].secrets.empty()) children.emplace_back(Reaction{Timing::PlayedUnit,1-op.side,id});
    if(auto revealed=reveal(s,b,1-op.side,"ambush",id,ev)) {
        children.emplace_back(Skill{1-op.side,revealed,0,id});
    }
}

void ActionResolver::operator()(const Modify& op) {
    if(auto u=unit(s,op.target)) {
        u->attack+=op.attack; u->hp+=op.life; u->maxHp+=op.life;
        if(op.attack) ev.push_back({EventKind::PowerDelta,0,u->id,op.attack});
        if(op.life) ev.push_back({EventKind::LifeDelta,0,u->id,op.life});
    }
}

void ActionResolver::operator()(const Status& op) {
    if(op.flag==Frozen && (op.target==1 || op.target==2)) {
        s.players[op.target-1].frozen=true;
        ev.push_back({EventKind::StatusAdd,0,op.target,Frozen});
        return;
    }
    if(auto u=unit(s,op.target)) {
        const int old=u->flags;
        if(op.flag==Muted) {
            auto& c=b.cards.at(u->card);
            if(u->attackAura()) ev.push_back({EventKind::Aura,u->id,u->id,0});
            u->flags=Muted; u->attack=c.attack; u->maxHp=c.health; u->hp=std::min(u->hp,c.health);
            u->mods.entries.clear();
            u->trait=Trait::None; u->spellBonus=0;
            u->auraLife=0;
        } else if(op.flag==SpellPower) {
            ++u->spellBonus;
        } else u->flags|=op.flag;
        if(op.flag==Charge && !u->attacks) u->ready=true;
        if(op.flag==Muted && u->fresh) u->ready=false;
        if(u->attacks==1) u->ready=bool(u->flags&Windfury);
        if(old&~u->flags) ev.push_back({EventKind::StatusRemove,0,u->id,old&~u->flags});
        if(u->flags&~old) ev.push_back({EventKind::StatusAdd,0,u->id,u->flags&~old});
    }
}

void ActionResolver::operator()(const Aura& op) {
    for(int side:{0,1}) for(auto& u:s.players[side].board) if(u.id==op.source) {
        u.mods.remove(UnitMod::FriendlyAttackAura);
        if(op.attack) u.mods.add(UnitMod::FriendlyAttackAura,{side,u.card,u.id},{},{op.attack});
        ev.push_back({EventKind::Aura,op.source,u.id,u.attackAura()});
        return;
    }
}

void ActionResolver::operator()(const Transform& op) {
    if(auto u=unit(s,op.target)) {
        const auto& c=b.cards.at(op.card);
        if(u->flags) ev.push_back({EventKind::StatusRemove,0,u->id,u->flags});
        if(u->attackAura()) ev.push_back({EventKind::Aura,u->id,u->id,0});
        const bool ready=(!u->fresh || (c.flags&(Charge|Rush))) && u->attacks<((c.flags&Windfury)?2:1);
        auto transformed=baseUnit(u->id,c);
        transformed.ready=ready;
        transformed.attacks=u->attacks;
        transformed.fresh=u->fresh;
        transformed.returnTo=u->returnTo;
        *u=std::move(transformed);
        ev.push_back({EventKind::Transform,0,u->id,c.id});
    }
}
}
