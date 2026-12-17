#include "battle/engine.hpp"
#include "battle/core/board.hpp"
#include "battle/core/combat.hpp"
#include "battle/core/commands.hpp"
#include "battle/core/pricing.hpp"
#include "battle/core/resolution.hpp"
#include "battle/core/triggers.hpp"
#include <algorithm>
#include <utility>

namespace ember {
namespace {
void shuffle(State& s, Deck& d) {
    for (auto n=d.size();n>1;--n) std::swap(d[n-1],d[s.random(uint32_t(n))]);
}
void push(State& s,Action a,Cause cause={}) { s.queue.push_back({std::move(a),0,cause}); }
void keep(State& s,const Bundle& b,int side,int mask) {
    auto& p=s.players[side];
    Deck returned;
    for(int i=0;i<int(p.hand.size());++i) if(mask&(1<<i)) {
        returned.push_back(p.hand[i].card);
        p.hand[i]=p.fresh(p.deck.back());
        p.deck.pop_back();
    }
    p.deck.insert(p.deck.end(),returned.begin(),returned.end());
    if (!returned.empty()) shuffle(s,p.deck);
    p.kept=true;
    if(s.players[0].kept && s.players[1].kept) {
        auto& last=s.players[1-s.active];
        last.hand.push_back(last.fresh(b.bonusMana));
        s.pending={};
        push(s,Advance{Phase::TurnStart});
    }
}
}

void execute(State& s,const Bundle& b,int side,Command c,Events& ev,Id freeCard) {
    auto& p=s.players[side];
    auto schedule=[&](const std::string& window,Id subject,Id card=0) {
        std::vector<Action> reactions;
        notify(s,b,reactions,window,side,subject,card);
        for(auto it=reactions.rbegin();it!=reactions.rend();++it) push(s,std::move(*it));
    };
    if(!freeCard && !s.prompt()) { s.steps=0; s.births=0; }
    if(!freeCard && c.target && (c.kind==Move::Play || c.kind==Move::Attack || c.kind==Move::Power) &&
        (p.has(b,"chaos") || s.players[1-side].has(b,"chaos"))) {
        Deck ids;
        if(c.kind==Move::Attack) {
            if(!s.players[1-side].invulnerable(b)) ids.push_back(leader(1-side));
            for(auto& u:s.players[1-side].board) if(!u.absent() && !(u.flags&Immune)) ids.push_back(u.id);
        } else for(auto option:legal(s,b,side))
            if(option.kind==c.kind && option.source==c.source && option.position==c.position) ids.push_back(option.target);
        if(!ids.empty()) c.target=ids[s.random(uint32_t(ids.size()))];
    }
    switch(c.kind) {
    case Move::Keep: keep(s,b,side,c.source); break;
    case Move::Concede: finish(s,1-side); break;
    case Move::End: push(s,Advance{Phase::TurnEnd}); break;
    case Move::Trade: {
        const Id card=p.hand.at(c.source).card;
        p.hand.erase(p.hand.begin()+c.source);
        --p.mana;
        ev.push_back({EventKind::Trade,leader(side),0,card});
        push(s,Reaction{Timing::TradeIn,side,card});
        push(s,Draw{side});
        break;
    }
    case Move::Play: {
        const auto slot=freeCard?HandCard{freeCard}:p.hand.at(c.source);
        const Card& card=b.cards.at(slot.card);
        const bool edge=!freeCard && (c.source==0 || c.source==int(p.hand.size())-1);
        payForPlay(s,b,side,c.source,freeCard,ev);
        const auto index=p.plays.entries.size();
        p.plays.entries.push_back({card.id});
        if(!freeCard) p.hand.erase(p.hand.begin()+c.source);
        const bool spell=card.isSpell();
        const bool stopped=spell && intercept(s,b,side,c,ev);
        if(stopped) p.plays.entries[index].countered=true;
        if(p.played()==3 && !s.players[1-side].secrets.empty()) push(s,Reaction{Timing::Third,1-side,0});
        schedule("played",leader(side),card.id);
        if(card.outcast) for(const auto& u:p.board) if(b.effect(u.card)=="return_outcast" && !(u.flags&Muted))
            push(s,ZoneChange{side,ZoneOp::Bounce,u.id});
        if(stopped) {
            ev.push_back({EventKind::Counter,leader(side),c.target,card.id});
            break;
        }
        p.overload+=card.overload;
        if(spell) {
            for(auto& held:p.hand) if(b.effect(held.card)=="shadow_copy" || held.shadow) {
                held.shadow=true; held.card=card.id;
            }
            for(const auto& player:s.players) for(auto& u:player.board)
                if(b.effect(u.card)=="mirror_spell" && !(u.flags&Muted)) push(s,AddCard{1-side,card.id});
            if(!s.players[1-side].secrets.empty()) push(s,Reaction{Timing::PlayedSpell,1-side,0});
            schedule("afterSpell",leader(side),card.id);
        }
        if(card.kind=="secret") { p.secrets.push_back(card.id); ev.push_back({EventKind::Secret,leader(side)}); }
        else {
            Cause cause{card.id,leader(side),1,side};
            ev.push_back({EventKind::Play,leader(side),c.target,card.id,cause,1});
            if(card.usesBoardSlot()) {
                Summon unit{side,card.id,c.target,true,c.position,false,edge,slot.attack,slot.health};
                unit.inherited=slot.inherited; unit.extraFlags=slot.flags;
                push(s,unit,cause);
            }
            else if(card.kind=="weapon") {
                if(card.trigger=="battlecry") push(s,Skill{side,card.id,0,c.target});
                push(s,Gain{side,Resource::Equip,card.id});
            }
            else if(card.kind=="relic") p.relic=card.id;
            else push(s,Skill{side,card.id,0,c.target,0,0,0,edge});
        }
        if(spell) schedule("castSpell",leader(side),card.id);
        if(card.kind=="secret") schedule("secretPlayed",leader(side),card.id);
        break;
    }
    case Move::Attack: {
        if(intercept(s,b,side,c,ev)) break;
        auto* attacker=unit(s,c.source);
        Cause cause{attacker?attacker->card:p.weapon,c.source,1,side};
        if(attacker) {
            ++attacker->attacks;
            attacker->ready=(attacker->flags&Windfury) && attacker->attacks<2;
            if(attacker->flags&Hidden) ev.push_back({EventKind::StatusRemove,c.source,c.source,Hidden,cause,1});
            attacker->flags &= ~Hidden;
            attacker->mods.remove(UnitMod::Conceal);
        } else {p.attacked=true; ++p.swings;}
        ev.push_back({EventKind::Attack,c.source,c.target,0,cause,1});
        if(!attacker) schedule("heroAttack",c.source);
        if(attacker) {push(s,Combat{side,c.source,c.target},cause); break;}
        Damage batch{{{c.target,s.power(b,c.source)}}};
        batch.attacker=c.source;
        batch.owner=side;
        if(!attacker) batch.weapon=p.weapon;
        if(attacker) batch.strikeFlags=attacker->flags;
        if((attacker && (attacker->flags&LifeSteal)) || (!attacker && p.weapon && (b.cards.at(p.weapon).flags&LifeSteal)))
            batch.drain=leader(side);
        if(auto defender=unit(s,c.target)) {
            batch.hits.emplace_back(c.source,b.effect(batch.weapon)=="safe_strike"?0:s.power(b,c.target));
            const int defending=std::ranges::find(p.board,c.target,&Unit::id)!=p.board.end()?side:1-side;
            batch.counterDrain=defender->flags&LifeSteal?leader(defending):0;
            batch.counterFlags=defender->flags;
        }
        push(s,std::move(batch),cause);
        if(c.source<=2 && b.effect(p.weapon)=="truesilver") push(s,Heal{leader(side),3});
        break;
    }
    case Move::Activate: {
        auto* site=unit(s,c.source);
        push(s,Skill{side,site->card,site->id,c.target});
        site->cooldown=2;
        site->ready=false;
        ev.push_back({EventKind::Activate,site->id,c.target,site->card});
        if(--site->hp==0) {
            ev.push_back({EventKind::Collapse,site->id,0,site->card});
            std::erase_if(p.board,[&](const Unit& u){return u.id==c.source;});
        }
        break;
    }
    case Move::Power:
        p.mana-=p.powerCost(b);
        p.mods.remove(PlayerMod::PowerTax);
        p.usedPower=true;
        schedule("powerUsed",leader(side));
        push(s,Skill{side,p.power(b).id,leader(side),c.target});
        break;
    case Move::Choose: {
        auto resume=s.prompt()->resume;
        resume.answer=c.target;
        s.pending={};
        push(s,resume);
        break;
    }
    }
    if(freeCard) return;
    resolve(s,b,ev);
    ++s.version;
}

State create(const Bundle& b,uint64_t seed,const std::array<int,2>& factions,const std::array<Deck,2>& decks) {
    State s;
    s.content=b.hash;
    s.seed=seed;
    s.active=int(s.random(2));
    for(int side:{0,1}) {
        if(!b.valid(factions[side],decks[side])) throw std::invalid_argument("invalid deck");
        auto& p=s.players[side];
        p.faction=factions[side];
        p.deck=decks[side];
        shuffle(s,p.deck);
        for(int i=0;i<(side==s.active?3:4);++i) take(p);
    }
    s.fastMatch=std::ranges::all_of(decks,[&](const Deck& d){
        return std::ranges::any_of(d,[&](Id id){return b.effect(id)=="short_match";});
    });
    s.phase=Phase::Mulligan;
    s.pending=MulliganRequest{};
    return s;
}

void ActionResolver::operator()(const FreePlay& op) {
    State view=s;
    auto& owner=view.players[op.side];
    owner.hand={{op.card,1,1000}};
    auto moves=legal(view,b,op.side);
    std::erase_if(moves,[](auto& cmd){return cmd.kind!=Move::Play;});
    if(moves.empty()) return;
    auto deferred=std::move(s.queue); s.queue.clear();
    execute(s,b,op.side,moves[s.random(uint32_t(moves.size()))],ev,op.card);
    if(s.phase==Phase::Finished) return;
    // Keep each generated play's own event origin, including across a choice.
    for(auto& frame:s.queue) {
        frame.depth=depth+1;
        deferred.push_back(std::move(frame));
    }
    s.queue=std::move(deferred);
}
}
