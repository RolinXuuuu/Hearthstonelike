#include "battle/core/pricing.hpp"
#include <algorithm>

namespace ember {
namespace {
bool lifePayment(const Player& p,const Card& card,bool blood) {
    return blood || (p.heroHealed && card.effect=="life_payment");
}

int amount(const State& s,const Bundle& b,int side,int index,const HandCard& slot,const Card& card) {
    const auto& p=s.players[side];
    const auto& mods=p.mods;
    const bool spell=card.isSpell();
    if((spell && mods.has(PlayerMod::FreeSpells)) || (card.kind=="secret" && mods.has(PlayerMod::FreeSecret)) || (mods.has(PlayerMod::FreeDemon) && card.isRace("DEMON"))) return 0;
    int n=card.cost;
    if(card.effect=="outcast_price" && (!index || index+1==int(p.hand.size()))) n=1;
    if(card.effect=="hand_price") n-=int(p.hand.size())-1;
    if(card.effect=="health_price") n-=hpCap-p.hp;
    if(card.effect=="corpse_price") n-=p.corpsesSpent;
    if(card.effect=="weapon_price") n-=s.weaponPower(b,side);
    if(card.effect=="board_price") for(const auto& seat:s.players)
        n-=int(std::ranges::count_if(seat.board,[](auto& u){return !u.absent();}));
    n-=slot.discount;
    int floorDiscount=0;
    if(spell) n+=mods.sum(PlayerMod::SpellTax);
    if(card.kind=="unit" || spell) for(int seat:{side,1-side}) for(const auto& u:s.players[seat].board) {
        if(u.flags&Muted) continue;
        const auto& aura=b.cards.at(u.card).effect;
        if(card.kind=="unit" && aura=="units_tax") ++n;
        if(seat!=side) continue;
        if(spell && aura=="spell_floor") ++floorDiscount;
        if(card.kind=="unit") {
            if(aura=="units_floor") floorDiscount+=2;
            if(aura=="own_tax") n+=3;
            if(aura=="first_unit" && (side!=s.active || std::ranges::none_of(p.plays.current(),
               [&](Play play){return play.card && b.cards.at(play.card).kind=="unit";}))) --n;
        }
    }
    // A minimum-cost aura cannot raise a card that was already free.
    if(n>0) n=std::max(1,n-floorDiscount);
    if(spell) n-=mods.sum(PlayerMod::NextSpell);
    if(card.kind=="weapon") n-=mods.sum(PlayerMod::NextWeapon);
    if(card.isRace("DEMON")) n-=mods.sum(PlayerMod::NextDemon);
    if(card.combo) n-=mods.sum(PlayerMod::NextCombo);
    if(card.outcast) n-=mods.sum(PlayerMod::NextOutcast);
    return std::max(0,n);
}
}

// Legality, the owner's projection and the committed debit share this calculation.
CardPrice State::price(const Bundle& b,int side,int index) const {
    const auto& p=players.at(side);
    const auto& slot=p.hand.at(index);
    const auto& card=b.cards.at(slot.card);
    return {amount(*this,b,side,index,slot,card),lifePayment(p,card,slot.blood)};
}

void payForPlay(State& s,const Bundle& b,int side,int index,Id freeCard,Events& ev) {
    auto& p=s.players[side];
    const auto& card=b.cards.at(freeCard?freeCard:p.hand.at(index).card);
    const auto cost=freeCard?CardPrice{0,lifePayment(p,card,false)}:s.price(b,side,index);
    if(cost.life) {
        p.hp-=cost.amount;
        ev.push_back({EventKind::LifeCost,leader(side),0,cost.amount});
    } else p.mana-=cost.amount;

    // A countered play still consumes the applicable one-shot reductions.
    if(card.isSpell()) p.mods.remove(PlayerMod::NextSpell);
    if(card.kind=="secret") p.mods.remove(PlayerMod::FreeSecret);
    if(card.kind=="weapon") p.mods.remove(PlayerMod::NextWeapon);
    if(card.isRace("DEMON")) {
        p.mods.remove(PlayerMod::NextDemon);
        p.mods.remove(PlayerMod::FreeDemon);
    }
    if(card.combo) p.mods.remove(PlayerMod::NextCombo);
    if(card.outcast) p.mods.remove(PlayerMod::NextOutcast);
}
}
