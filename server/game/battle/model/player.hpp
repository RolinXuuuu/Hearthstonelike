#pragma once
#include "battle/model/rules.hpp"
#include "battle/model/modifiers.hpp"
#include "battle/model/history.hpp"

namespace ember {
struct Unit {
    Id id{}, card{};
    int attack{}, hp{}, maxHp{}, flags{};
    bool ready{};
    int attacks{}, cooldown{};
    bool fresh{};
    Id returnTo{}; // A control lease survives silence, but never follows a copy.
    Trait trait{};
    int tribes{},spellBonus{};
    int auraLife{},sleep{};
    Modifiers<UnitMod> mods;
    int attackAura() const {return mods.sum(UnitMod::FriendlyAttackAura);}
    bool absent() const {return location() || sleep;}
    bool location() const { return flags&Location; }
    bool operator==(const Unit&) const = default;
};
// The inheritance counter remains in State. Only its resolved bonus is public.
constexpr int inheritedSpellPower(int stacks) { return 2*stacks; }
struct HandCard {
    Id card{}, instance{};
    int discount{}, attack{}, health{};
    bool temporary{},shadow{};
    int inherited{},flags{};
    bool blood{};
    bool operator==(const HandCard&) const = default;
};
struct Player {
    int faction{}, hp{hpCap}, mana{}, crystals{}, fatigue{};
    bool kept{}, usedPower{};
    Deck deck;
    std::vector<HandCard> hand;
    Id nextInstance{1};
    HandCard fresh(Id id) {return {id,nextInstance++};}
    std::vector<Unit> board;
    Id relic{};
    Deck secrets;
    int armor{}, bonusAttack{}, durability{}, weaponAttack{}, corpses{};
    Id weapon{};
    bool attacked{}, frozen{};
    int overload{},locked{},corpsesSpent{},swings{};
    Modifiers<PlayerMod> mods;
    Id heroCard{},powerOverride{};
    bool immune{},healed{},heroHealed{};
    History<Play> plays;
    History<Id> grave;
    Deck inserted;
    Id lastDraw{};
    int played() const {return int(plays.current().size());}
    bool invulnerable(const Bundle& b) const {return immune || has(b,"free_demon");}
    void insert(int index,Id id,bool generated=true);
    bool remove(int index);
    void gainCorpses(const Bundle&,int n);
    bool has(const Bundle& b,std::string_view effect) const {
        for(auto& u:board) if(!(u.flags&Muted) && u.hp>0 && b.effect(u.card)==effect) return true;
        return false;
    }
    const Card& power(const Bundle& b) const {return powerOverride?b.cards.at(powerOverride):b.power(faction);}
    Deck availableTotems(const Card& power) const;
    int powerCost(const Bundle& b) const {return power(b).cost+mods.sum(PlayerMod::PowerTax);}
    bool operator==(const Player&) const = default;
};
}
