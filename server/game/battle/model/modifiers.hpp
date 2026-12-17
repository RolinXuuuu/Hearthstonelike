#pragma once
#include "battle/model/actions.hpp"
#include <algorithm>

namespace ember {
// Each list belongs to a single target. Insertion order is resolution order
// within a window. Moving the target does not change who applied the effect.
enum class UnitMod : uint8_t {
    Attack, Conceal, Destroy, FriendlyAttackAura, DrawOnStrike,
    SummonOnDeath, SameCostOnDeath, ReturnOnDeath, PassOnDeath, Count
};
enum class PlayerMod : uint8_t {
    NextSpell, NextWeapon, NextDemon, NextCombo, NextOutcast,
    FreeSecret, FreeSpells, FreeDemon, SpellTax,
    StrikeBuff, SummonBuff, EndDamage, UsedOnce, ReturnNext, NextDrawPower,
    DamageFloor, PowerTax, SummonOnUnequip, Count
};
struct AppliedBy {
    int side{};
    Id card{}, entity{};
    bool operator==(const AppliedBy&) const = default;
};
inline AppliedBy origin(const Skill& skill) {
    return {skill.side,skill.card,skill.source?skill.source:leader(skill.side)};
}
inline AppliedBy origin(int side,Cause cause) {
    const int owner=cause.controller>=0?cause.controller:side;
    return {owner,cause.card,cause.origin?cause.origin:leader(owner)};
}

enum class Expiry : uint8_t { Attached, TurnEnd, TurnStart, OwnerEnd };
struct Lifetime {
    Expiry kind{Expiry::Attached};
    int tick{}; // Absolute turn for TurnStart, remaining owner ends for OwnerEnd.
    bool valid() const {
        switch(kind) {
        case Expiry::Attached: case Expiry::TurnEnd: return tick==0;
        case Expiry::TurnStart: case Expiry::OwnerEnd: return tick>0;
        }
        return false;
    }
    bool operator==(const Lifetime&) const = default;
};
constexpr Lifetime turnEnd{Expiry::TurnEnd};
constexpr Lifetime turnStart(int turn) {return {Expiry::TurnStart,turn};}
constexpr Lifetime ownerEnds(int count=1) {return {Expiry::OwnerEnd,count};}

struct Adjustment {
    int amount{1}, health{};
    Id card{}; // Matched or produced card. Never stored in a numeric amount.
    bool operator==(const Adjustment&) const = default;
};
template<class Rule> struct Modifier {
    Rule rule{};
    AppliedBy by;
    Lifetime until;
    Adjustment value;
    bool valid() const {
        return rule<Rule::Count && by.side>=0 && by.side<2 && until.valid();
    }
    bool operator==(const Modifier&) const = default;
};

template<class Rule> struct Modifiers {
    std::vector<Modifier<Rule>> entries;

    void add(Rule rule,AppliedBy by,Lifetime until={},Adjustment value={}) {
        entries.push_back({rule,by,until,value});
    }
    bool has(Rule rule,Id card=0) const {
        for(const auto& m:entries) if(m.rule==rule && (!card || m.value.card==card)) return true;
        return false;
    }
    int sum(Rule rule,Id card=0) const {
        int total=0;
        for(const auto& m:entries) if(m.rule==rule && (!card || m.value.card==card)) total+=m.value.amount;
        return total;
    }
    void remove(Rule rule) {
        std::erase_if(entries,[rule](const auto& m){return m.rule==rule;});
    }
    void start(int turn) {
        std::erase_if(entries,[turn](const auto& m){
            return m.until.kind==Expiry::TurnStart && m.until.tick<=turn;
        });
    }
    void end(bool owner) {
        if(owner) for(auto& m:entries) if(m.until.kind==Expiry::OwnerEnd) --m.until.tick;
        std::erase_if(entries,[](const auto& m){
            return m.until.kind==Expiry::TurnEnd || (m.until.kind==Expiry::OwnerEnd && !m.until.tick);
        });
    }
    bool operator==(const Modifiers&) const = default;
};
}
