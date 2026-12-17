#include "battle/core/board.hpp"
#include "battle/core/combat.hpp"
#include "battle/core/skills.hpp"
#include <algorithm>

namespace ember {
void refreshAuras(State& s,const Bundle& b) {
    for(auto& p:s.players) {
        const bool any=p.has(b,"champion") || p.has(b,"pirate_captain");
        for(auto& u:p.board) {
            int n=0;
            if(any && !u.absent()) for(auto& source:p.board) {
                if(source.id==u.id || source.flags&Muted) continue;
                if(b.effect(source.card)=="champion" || (b.effect(source.card)=="pirate_captain" && b.cards.at(u.card).isRace("PIRATE"))) ++n;
            }
            if(n==u.auraLife) continue;
            const int diff=n-u.auraLife;
            u.auraLife=n; u.maxHp+=diff;
            u.hp=std::min(u.maxHp,u.hp+std::max(0,diff));
        }
    }
}

void shieldLost(State& s,const Bundle& b,Id id) {
    for(auto& p:s.players) if(std::ranges::find(p.board,id,&Unit::id)!=p.board.end()) {
        for(auto& u:p.board) if(b.effect(u.card)=="shield_loss" && !(u.flags&Muted)) {
            Deck slots;
            for(int i=0;i<int(p.hand.size());++i) if(b.cards.at(p.hand[i].card).kind=="unit") slots.push_back(i);
            if(!slots.empty()) {
                auto& h=p.hand[slots[s.random(uint32_t(slots.size()))]];
                h.attack+=5; h.health+=5;
            }
        }
    }
}
void breakWeapon(State& s,const Bundle& b,int side,Events& ev,std::vector<Action>& out) {
    auto& p=s.players[side];
    if(!p.weapon) return;
    ev.push_back({EventKind::Unequip,leader(side),0,p.weapon});
    if(b.effect(p.weapon)=="twilight") out.emplace_back(Summon{side,b.cards.at(p.weapon).legacy.at(0),0,false});
    for(const auto& m:p.mods.entries) if(m.rule==PlayerMod::SummonOnUnequip)
        out.emplace_back(Summon{side,m.value.card,0,false});
    if(b.effect(p.weapon)=="pick_return") {
        Deck ids;
        for(auto& u:p.board) if(!u.absent() && u.hp>0) ids.push_back(u.id);
        if(!ids.empty()) out.emplace_back(ZoneChange{side,ZoneOp::Bounce,ids[s.random(uint32_t(ids.size()))],2});
    }
    p.mods.remove(PlayerMod::SummonOnUnequip);
    p.weapon=p.weaponAttack=p.durability=0;
}

namespace {
void gift(State& s,const Bundle& b,Skill k,Events&,std::vector<Action>& out,Native e) {
    const auto& card=b.cards.at(k.card);
    const int side=k.side;
    if(e==Native::special_bananas) {
        for(int i=0;i<2;++i) out.emplace_back(AddCard{1-side,card.offers.at(0)});
    } else if(e==Native::special_chords) {
        for(int i:{side,1-side}) out.emplace_back(AddCard{i,card.offers[s.random(uint32_t(card.offers.size()))]});
    } else throw std::logic_error("invalid gift handler");
}

void sequence(State& s,const Bundle& b,Skill k,Events& ev,std::vector<Action>& out,Native e) {
    const int side=k.side;
    auto& p=s.players[side];
    auto& foe=s.players[1-side];
    if(e==Native::sequence_duel) {
        if(k.target) out.emplace_back(Combat{side,k.source,k.target,AttackMode::Duel});
    } else if(e==Native::sequence_challenge) {
        for(auto& u:foe.board) if(!u.absent()) out.emplace_back(Combat{1-side,u.id,k.source,AttackMode::Forced});
    } else if(e==Native::sequence_weakest) {
        int hp=foe.hp; Deck ids{leader(1-side)};
        for(auto& u:foe.board) if(!u.absent()) {
            if(u.hp<hp) {hp=u.hp; ids.clear();}
            if(u.hp==hp) ids.push_back(u.id);
        }
        out.emplace_back(Combat{side,k.source,ids[s.random(uint32_t(ids.size()))],AttackMode::Forced});
    } else if(e==Native::sequence_shield_knight) {
        int n=0;
        for(auto& seat:s.players) for(auto& u:seat.board) if(!u.absent() && u.flags&Shield) {
            u.flags&=~Shield; n+=3; shieldLost(s,b,u.id); ev.push_back({EventKind::StatusRemove,0,u.id,Shield});
        }
        out.emplace_back(Modify{k.source,n,n});
    } else if(e==Native::sequence_weaken) {
        if(auto u=unit(s,k.target)) u->mods.add(UnitMod::Attack,origin(k),turnStart(s.turn+2),{-2});
    } else if(e==Native::sequence_wisdom) {
        if(auto u=unit(s,k.target)) u->mods.add(UnitMod::DrawOnStrike,origin(k));
    } else if(e==Native::sequence_crusade) p.mods.add(PlayerMod::StrikeBuff,origin(k),ownerEnds(3),{2,1});
    else if(e==Native::sequence_last_play) {
        if(!foe.plays.entries.empty() && foe.plays.entries.back().card)
            out.emplace_back(AddCard{side,foe.plays.entries.back().card});
    } else if(e==Native::sequence_last_spells) {
        for(auto play:p.plays.previous()) if(!play.countered && play.card && b.cards.at(play.card).isSpell())
            out.emplace_back(AddCard{side,play.card});
    } else if(e==Native::sequence_return_next) p.mods.add(PlayerMod::ReturnNext,origin(k),{},{.card=k.card});
    else if(e==Native::sequence_site_destroy) {
        for(auto& u:foe.board) if(u.id==k.target && u.location()) u.hp=0;
    } else throw std::logic_error("invalid sequence handler");
}

void equipment(State& s,const Bundle& b,Skill k,Events& ev,std::vector<Action>& out,Native e) {
    const auto& card=b.cards.at(k.card);
    const int side=k.side;
    auto& p=s.players[side];
    auto& foe=s.players[1-side];
    if(e==Native::armory_weapon_up || e==Native::armory_upgrade_weapon || e==Native::armory_poison_blade) {
        if(p.weapon) {
            p.weaponAttack+=e==Native::armory_poison_blade?2:1;
            if(e!=Native::armory_poison_blade) ++p.durability;
        } else if(e==Native::armory_upgrade_weapon) out.emplace_back(Gain{side,Resource::Equip,card.equipment.at(0)});
    } else if(e==Native::armory_beast_durability) {
        if(p.weapon==card.id && std::ranges::any_of(p.board,[](auto& u){return u.tribes&Animal;})) ++p.durability;
    } else if(e==Native::armory_flurry) {
        Damage batch;
        for(auto& u:foe.board) if(!u.absent()) batch.hits.emplace_back(u.id,s.weaponPower(b,side)+s.spellPower(side));
        breakWeapon(s,b,side,ev,out);
        out.emplace_back(std::move(batch));
    } else if(e==Native::armory_disarm || e==Native::armory_archaeology || e==Native::armory_chip) {
        if(!foe.weapon || (e==Native::armory_chip && --foe.durability>0)) return;
        const int draws=e==Native::armory_archaeology?foe.durability:0;
        breakWeapon(s,b,1-side,ev,out);
        for(int i=0;i<draws;++i) out.emplace_back(Draw{side});
    } else if(e==Native::armory_lord || e==Native::armory_shadowform) {
        if(e==Native::armory_lord) {
            p.heroCard=card.id;
            ev.push_back({EventKind::Hero,leader(side),0,card.id});
        }
        p.powerOverride=card.replacementPower;
        p.usedPower=false;
        ev.push_back({EventKind::NewPower,leader(side),0,p.powerOverride});
    } else if(e==Native::armory_break_secret) {
        if(!foe.secrets.empty()) {
            const auto id=foe.secrets[s.random(uint32_t(foe.secrets.size()))];
            std::erase(foe.secrets,id);
            ev.push_back({EventKind::Reveal,leader(1-side),0,id});
        }
    } else if(e==Native::armory_power_tax) foe.mods.add(PlayerMod::PowerTax,origin(k),{},{2});
    else throw std::logic_error("invalid equipment handler");
}

using BindingKey=std::pair<std::string_view,std::string_view>;
struct Binding {
    BindingKey key;
    Native instruction;
    NativeHandler* handle;
};
constexpr Binding bindings[]{
#define EMBER_NATIVE(script, effect, handler) {{#script,#effect},Native::script##_##effect,handler},
#include "battle/core/native.inc"
#undef EMBER_NATIVE
};
static_assert([] {
    for(size_t i=1;i<std::size(bindings);++i)
        if(!(bindings[i-1].key<bindings[i].key)) return false;
    return true;
}(),"Native handlers must be unique and sorted by script and effect");

const Binding& binding(const Card& c) {
    const BindingKey key{c.script,c.effect};
    const auto it=std::ranges::lower_bound(bindings,key,{},&Binding::key);
    if(it==std::end(bindings) || it->key!=key)
        throw std::invalid_argument("unregistered native handler: "+c.script+"/"+c.effect);
    return *it;
}
}

void requireNative(const Card& c) {
    (void)binding(c);
}

void useMechanic(State& s,const Bundle& b,Skill k,Events& ev,std::vector<Action>& out) {
    const auto& action=binding(b.cards.at(k.card));
    action.handle(s,b,std::move(k),ev,out,action.instruction);
}
}
