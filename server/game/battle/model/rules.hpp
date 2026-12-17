#pragma once
#include "battle/model/types.hpp"
#include "battle/content/roster.hpp"
#include <set>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <stdexcept>

namespace ember {
struct Card {
    Id id{};
    std::string name, kind, text, trigger, script{"none"}, target{"none"}, art;
    int faction{}, cost{}, attack{}, health{}, value{}, count{};
    std::string effect;
    int flags{}, overload{};
    std::vector<std::string> races;
    std::string school, rarity;
    bool combo{};
    bool outcast{},tradeable{},battlecry{},spendsCorpses{};
    Deck offers, summons, enemySummons, legacy, equipment, transforms;
    Id replacementPower{};
    std::vector<Deck> pools;
    Trait trait{};
    int tribes{};
    bool isSpell() const {return kind=="spell" || kind=="secret";}
    bool usesBoardSlot() const {return kind=="unit" || kind=="location";}
    bool isRace(const std::string& name) const {
        for(const auto& race:races) if(race==name || race=="ALL") return true;
        return false;
    }
};
class EffectContext;
// Content adapters provide immutable programs. No match state or callbacks into a room.
struct SkillProgram {
    virtual ~SkillProgram()=default;
    virtual void expand(EffectContext&) const=0;
};
struct Bundle {
    std::map<Id,Card> cards;
    std::map<std::string,std::shared_ptr<const SkillProgram>> scripts;
    std::string hash;
    Roster roster;
    std::set<Id> core;
    Id bonusMana{}, recruit{};
    std::string_view effect(Id card) const {
        return card?std::string_view(cards.at(card).effect):std::string_view{};
    }
    const Card& power(int hero) const {return cards.at(roster.heroes.at(hero).power);}
    std::array<Deck,2> presets(int left,int right) const {
        return {roster.heroes.at(left).deck,roster.heroes.at(right).deck};
    }
    bool valid(int faction, const Deck& deck) const { return roster.valid(faction,deck); }
};
}
