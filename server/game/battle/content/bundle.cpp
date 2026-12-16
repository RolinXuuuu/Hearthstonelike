#include "battle/core/game.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>
#include <algorithm>

namespace ember {
using Json=nlohmann::json;
namespace {
std::string read(const std::filesystem::path& file) {
    std::ifstream in(file,std::ios::binary);
    if(!in) throw std::runtime_error("missing "+file.string());
    std::string text{std::istreambuf_iterator<char>(in),{}};
    std::erase(text,'\r');
    return text;
}
}
bool Bundle::valid(int f,const Deck& d) const {
    return roster.valid(f,d) && std::ranges::all_of(d,[&](Id id){return cards.at(id).script!="pending";});
}
std::shared_ptr<const Bundle> Bundle::load(const std::filesystem::path& root) {
    auto b=std::make_shared<Bundle>();
    const auto registry=root/"config/roster.json";
    b->roster=Roster::load(registry);
    auto rows=Json::parse(read(root/"config/cards.json"));
    if(rows.size()!=b->roster.cards.size()) throw std::invalid_argument("collectible registry size mismatch");
    for(const auto& row:rows) {
        auto id=row.at("id").get<Id>();
        if(!b->roster.cards.contains(id) || b->roster.cards.at(id).classes.front()!=row.at("faction"))
            throw std::invalid_argument("collectible registry mismatch: "+std::to_string(id));
    }
    auto rules=Json::parse(read(root/"config/rules.json"));
    for(const auto& c:rules.at("extras")) rows.push_back(c);
    std::set<std::string> names;
    const std::set<std::string> targets{"none","ally","requiresAlly","enemy","foeUnit","unit","character","friendly","woundedFoe","unhurtUnit",
        "woundedUnit","weakUnit","strongUnit","smallFoe","hero","ownBeast","ownUndead","ownDemon","murloc","borrow",
        "foeSite","bigUnit","foeGuard"};
    const std::set<std::string> triggers{"enter","play","start","end","ambush","death","battlecry","enterDeath","counter","defend",
        "hurt","fallen","restored","overheal","castSpell","afterSpell","secretPlayed","played","heroAttack","powerUsed",
        "summoned","eachEnd","eachStart","drew"};
    const std::set<std::string> kinds{"unit","spell","secret","relic","power","weapon","location","hero"};
    for(const auto& row:rows) {
        Card c;
#define GET(k) row.at(#k).get_to(c.k)
        GET(id); GET(name); GET(faction); GET(kind); GET(cost); GET(attack); GET(health); GET(text);
        GET(trigger); GET(script); GET(target); GET(value); GET(count); GET(art);
#undef GET
        c.effect=row.value("effect","");
        c.spendsCorpses=row.value("spendsCorpses",false);
        if(row.value("core",false)) b->core.insert(c.id);
        if(c.kind=="location") c.flags|=Location;
        c.overload=row.value("overload",0);
        static const std::map<std::string,int> flags{{"TAUNT",Guard},{"DIVINE_SHIELD",Shield},
            {"STEALTH",Hidden},{"CHARGE",Charge},{"EPHEMERAL",Ephemeral},{"WINDFURY",Windfury},
            {"REBORN",Reborn},{"LIFESTEAL",LifeSteal},{"SPELLPOWER",SpellPower},{"RUSH",Rush},
            {"POISONOUS",Poison},{"ELUSIVE",Elusive},{"CANT_ATTACK",Pacifist}};
        static const std::map<std::string,Trait> traits{{"wounded_one",Trait::WoundedOne},{"wounded_five",Trait::WoundedFive},
            {"wounded_six",Trait::WoundedSix},{"health_power",Trait::HealthPower},{"enemy_turn",Trait::EnemyTurn},
            {"weapon_two",Trait::WeaponTwo},{"weapon_charge",Trait::WeaponCharge},{"adjacent_two",Trait::AdjacentTwo},
            {"wolf",Trait::TribeWolf},{"demons",Trait::TribeDemon},{"murlocs_one",Trait::TribeMurloc},
            {"murlocs_two",Trait::TribeMurlocTwo},{"beast_charge",Trait::TribeCharge},{"all_murlocs",Trait::AllMurlocs},
            {"team",Trait::Team},{"spell_five",Trait::SpellFive},{"cleave",Trait::Cleave},{"blacksmith",Trait::Blacksmith},
            {"no_heal",Trait::NoHeal}};
        if(traits.contains(c.effect)) c.trait=traits.at(c.effect);
        if(c.effect=="chill") c.flags|=Chill;
        if(c.effect=="ignore_guard") c.flags|=IgnoreGuard;
        if(c.effect=="adjacent_one") c.flags|=Adjacent;
        if(c.effect=="wounded_three") c.flags|=Enraged;
        for(const auto& tag:row.value("keywords",std::vector<std::string>{})) {
            if(flags.contains(tag)) c.flags|=flags.at(tag);
            if(tag=="COMBO") c.combo=true;
            if(tag=="TRADEABLE") c.tradeable=true;
            if(tag=="OUTCAST") c.outcast=true;
            if(tag=="BATTLECRY") c.battlecry=true;
        }
        if(row.contains("outputs")) c.offers=row.at("outputs").value("gain",Deck{});
        c.races=row.value("races",std::vector<std::string>{});
        c.school=row.value("school","");
        c.rarity=row.value("rarity","");
        if(c.isRace("BEAST")) c.flags|=Beast;
        if(c.isRace("BEAST")) c.tribes|=Animal;
        if(c.isRace("DEMON")) c.tribes|=Demon;
        if(c.isRace("MURLOC")) c.tribes|=Murloc;
        const bool reference=c.script=="conjure" || (c.script=="piles" && (c.effect=="add" || c.effect=="fill_hand"));
        if(c.id<=0 || (c.faction && !b->roster.heroes.contains(c.faction)) || c.cost<0 || c.cost>100 || c.count<1 || c.count>32 ||
           c.value<0 || (!reference && c.value>1000000) || c.attack<0 || c.attack>100 || c.health>100 || c.overload<0 || c.overload>10 ||
           ((c.kind=="unit" || c.kind=="location") && c.health<=0) || !kinds.contains(c.kind) || !targets.contains(c.target) ||
           !triggers.contains(c.trigger) || c.script.empty() || c.script.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789")!=std::string::npos ||
           !names.insert(c.name).second || !b->cards.emplace(c.id,c).second) throw std::invalid_argument("bad card: "+c.name);
        if(c.script!="pending" && !b->scripts.contains(c.script)) b->scripts[c.script]=read(root/"scripts"/(c.script+".lua"));
    }
    for(const auto& [id,c]:b->cards) {
        for(Id option:c.offers) if(!b->cards.contains(option) || b->cards.at(option).script=="pending" || b->cards.at(option).kind=="power")
            throw std::invalid_argument("invalid choice: "+c.name);
        const bool unit=c.script=="conjure" || (c.script=="branches" && c.value);
        if(!unit && !(c.script=="piles" && (c.effect=="add" || c.effect=="fill_hand"))) continue;
        const int variants=c.effect=="sequence"?c.count:
            (c.effect=="upgrade" || c.effect=="shapeshift" || c.effect=="otters")?2:1;
        for(int i=0;i<variants;++i) {
            auto it=b->cards.find(c.value+i);
            if(it==b->cards.end() || it->second.script=="pending" || it->second.kind=="power" || (unit && it->second.kind!="unit"))
                throw std::invalid_argument("invalid card reference: "+c.name);
        }
    }
    for(const auto& [id,hero]:b->roster.heroes) {
        const auto& skill=b->power(id);
        if(skill.kind!="power" || skill.faction!=id || !b->valid(id,hero.deck) ||
           (skill.script=="hero_power" && hero.effect!=skill.effect))
            throw std::invalid_argument("bad hero: "+std::to_string(id));
    }
    b->hash=digest(Json::array({rows,rules,b->scripts,Json::parse(read(registry))}).dump());
    validate_scripts(*b);
    return b;
}
}
