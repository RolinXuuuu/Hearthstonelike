#include "battle/core/game.hpp"
#include <algorithm>

namespace ember {
void breakWeapon(State& s,int side,Events& ev,std::vector<Action>& out) {
    auto& p=s.players[side];
    if(!p.weapon) return;
    ev.push_back({"unequip",leader(side),0,p.weapon});
    if(p.weapon==1126892) out.emplace_back(Summon{side,9301,0,false});
    if(p.weapon==1111316) for(Id id:p.soulbound) out.emplace_back(Summon{side,id,0,false});
    if(p.weapon==1120462) {
        Deck ids;
        for(auto& u:p.board) if(!u.location() && u.hp>0) ids.push_back(u.id);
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
    if(e=="last_play") {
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
        for(auto& u:foe.board) if(!u.location()) batch.hits.emplace_back(u.id,s.weaponPower(side)+s.spellPower(side));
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
