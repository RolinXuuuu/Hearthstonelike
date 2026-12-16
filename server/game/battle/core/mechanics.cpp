#include "battle/core/game.hpp"
#include <algorithm>

namespace ember {
void refreshAuras(State& s,const Bundle& b) {
    for(auto& p:s.players) {
        const bool any=p.has(1069544) || p.has(1069679);
        for(auto& u:p.board) {
            int n=0;
            if(any && !u.absent()) for(auto& source:p.board) {
                if(source.id==u.id || source.flags&Muted) continue;
                if(source.card==1069544 || (source.card==1069679 && b.cards.at(u.card).isRace("PIRATE"))) ++n;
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
        for(auto& u:p.board) if(u.card==1129847 && !(u.flags&Muted)) {
            Deck slots;
            for(int i=0;i<int(p.hand.size());++i) if(b.cards.at(p.hand[i].card).kind=="unit") slots.push_back(i);
            if(!slots.empty()) {
                auto& h=p.hand[slots[s.random(uint32_t(slots.size()))]];
                h.attack+=5; h.health+=5;
            }
        }
    }
}
void breakWeapon(State& s,int side,Events& ev,std::vector<Action>& out) {
    auto& p=s.players[side];
    if(!p.weapon) return;
    ev.push_back({"unequip",leader(side),0,p.weapon});
    if(p.weapon==1126892) out.emplace_back(Summon{side,9301,0,false});
    if(p.weapon==1111316) for(Id id:p.soulbound) out.emplace_back(Summon{side,id,0,false});
    if(p.weapon==1120462) {
        Deck ids;
        for(auto& u:p.board) if(!u.absent() && u.hp>0) ids.push_back(u.id);
        if(!ids.empty()) out.emplace_back(ZoneChange{side,ZoneOp::Bounce,ids[s.random(uint32_t(ids.size()))],2});
    }
    p.soulbound.clear();
    p.weapon=p.weaponAttack=p.durability=0;
}

void useMechanic(State& s,const Bundle& b,Skill k,Events& ev,std::vector<Action>& out) {
    const auto& card=b.cards.at(k.card);
    const auto& e=card.effect;
    const int side=k.side;
    auto& p=s.players[side];
    auto& foe=s.players[1-side];
    if(card.script=="offers") return discover(s,b,k,out);
    if(card.script=="decisions") return chooseEffect(s,b,k,out);
    if(card.script=="legacy") return resolveLegacy(s,b,k,ev,out);
    if(card.script=="special" && e!="bananas" && e!="chords") return special(s,b,k,ev,out);
    if(e=="bananas") {
        for(int i=0;i<2;++i) out.emplace_back(AddCard{1-side,9358});
    } else if(e=="chords") {
        for(int i:{side,1-side}) out.emplace_back(AddCard{i,card.offers[s.random(uint32_t(card.offers.size()))]});
    } else if(e=="duel") {
        if(k.target) out.emplace_back(Combat{side,k.source,k.target,AttackMode::Duel});
    } else if(e=="challenge") {
        for(auto& u:foe.board) if(!u.absent()) out.emplace_back(Combat{1-side,u.id,k.source,AttackMode::Forced});
    } else if(e=="weakest") {
        int hp=foe.hp; Deck ids{leader(1-side)};
        for(auto& u:foe.board) if(!u.absent()) {
            if(u.hp<hp) {hp=u.hp; ids.clear();}
            if(u.hp==hp) ids.push_back(u.id);
        }
        out.emplace_back(Combat{side,k.source,ids[s.random(uint32_t(ids.size()))],AttackMode::Forced});
    } else if(e=="shield_knight") {
        int n=0;
        for(auto& seat:s.players) for(auto& u:seat.board) if(!u.absent() && u.flags&Shield) {
            u.flags&=~Shield; n+=3; shieldLost(s,b,u.id); ev.push_back({"status_remove",0,u.id,Shield});
        }
        out.emplace_back(Modify{k.source,n,n});
    } else if(e=="weaken") {
        if(auto u=const_cast<Unit*>(s.find(k.target))) {u->weaken+=2; u->weakenUntil=s.turn+2;}
    } else if(e=="wisdom") {
        if(auto u=const_cast<Unit*>(s.find(k.target))) ++u->wisdom[side];
    } else if(e=="crusade") p.crusades.push_back(3);
    else if(e=="last_play") {
        if(foe.lastPlayed) out.emplace_back(AddCard{side,foe.lastPlayed});
    } else if(e=="last_spells") {
        for(auto id:p.previousSpells) out.emplace_back(AddCard{side,id});
    } else if(e=="return_next") p.returns.push_back(k.card);
    else if(e=="site_destroy") {
        for(auto& u:foe.board) if(u.id==k.target && u.location()) u.hp=0;
    } else if(e=="weapon_up" || e=="upgrade_weapon" || e=="poison_blade") {
        if(p.weapon) {
            p.weaponAttack+=e=="poison_blade"?2:1;
            if(e!="poison_blade") ++p.durability;
        } else if(e=="upgrade_weapon") out.emplace_back(Gain{side,Resource::Equip,9302});
    } else if(e=="beast_durability") {
        if(p.weapon==card.id && std::ranges::any_of(p.board,[](auto& u){return u.tribes&Animal;})) ++p.durability;
    } else if(e=="flurry") {
        Damage batch;
        for(auto& u:foe.board) if(!u.absent()) batch.hits.emplace_back(u.id,s.weaponPower(side)+s.spellPower(side));
        breakWeapon(s,side,ev,out);
        out.emplace_back(std::move(batch));
    } else if(e=="disarm" || e=="archaeology" || e=="chip") {
        if(!foe.weapon || (e=="chip" && --foe.durability>0)) return;
        const int draws=e=="archaeology"?foe.durability:0;
        breakWeapon(s,1-side,ev,out);
        for(int i=0;i<draws;++i) out.emplace_back(Draw{side});
    } else if(e=="lord" || e=="shadowform") {
        if(e=="lord") {
            p.heroCard=card.id;
            ev.push_back({"hero",leader(side),0,card.id});
        }
        p.powerOverride=e=="lord"?9306:9307;
        p.usedPower=false;
        ev.push_back({"new_power",leader(side),0,p.powerOverride});
    } else if(e=="break_secret") {
        if(!foe.secrets.empty()) {
            const auto id=foe.secrets[s.random(uint32_t(foe.secrets.size()))];
            std::erase(foe.secrets,id);
            ev.push_back({"reveal",leader(1-side),0,id});
        }
    } else if(e=="power_tax") foe.powerTax+=2;
    else throw std::logic_error("unknown mechanic: "+e);
}
}
