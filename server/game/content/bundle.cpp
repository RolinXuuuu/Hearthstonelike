#include "content/load.hpp"
#include "battle/state/state.hpp"
#include "abilities.hpp"
#include "support/digest.hpp"
#include "scripting/runtime.hpp"
#include <algorithm>
#include <fstream>
#include <iterator>
#include "content/json.hpp"
#include <set>
#include <stdexcept>

namespace ember {
using Json=nlohmann::json;
namespace {
const Json& contracts() {
    static const Json rules=Json::parse(abilityDeclarations);
    return rules;
}
void validateAbility(const Card& c,const Json& row) {
    const auto& rules=contracts();
    const auto entry=c.trigger+"/"+c.target;
    if(rules.contains(c.script) && rules.at(c.script).contains(c.effect)) {
        const auto& spec=rules.at(c.script).at(c.effect);
        const auto& patterns=spec.at("windows");
        if(std::find(patterns.begin(),patterns.end(),entry)!=patterns.end()) {
            auto parameter=[&](const char* key,int value,int fallback) {
                if(!spec.contains(key)) return value==fallback;
                const auto& bounds=spec.at(key);
                return value>=bounds.at(0).get<int>() && value<=bounds.at(1).get<int>();
            };
            if(!parameter("value",c.value,0) || !parameter("count",c.count,1))
                throw std::invalid_argument("invalid ability parameter: "+c.name);
            const auto expected=spec.value("outputs",Json::object());
            const auto actual=row.value("outputs",Json::object());
            if(!actual.is_object() || actual.size()!=expected.size())
                throw std::invalid_argument("invalid output categories: "+c.name);
            for(const auto& [kind,count]:expected.items()) {
                if(!actual.contains(kind) || !actual.at(kind).is_array() || actual.at(kind).size()!=count.get<size_t>())
                    throw std::invalid_argument("invalid "+kind+" outputs: "+c.name);
                content::integers(actual.at(kind),"outputs."+kind);
            }
            if(row.contains("replacementPower")!=spec.value("replacementPower",false) ||
               (row.contains("replacementPower") && row.at("replacementPower")<=0))
                throw std::invalid_argument("invalid power replacement: "+c.name);
            if(c.pools.size()!=spec.value("pools",0u)) throw std::invalid_argument("invalid pools: "+c.name);
            return;
        }
    }
    throw std::invalid_argument("card="+std::to_string(c.id)+" script="+c.script+
        " effect="+c.effect+" trigger/target="+entry+" not registered");
}

std::string read(const std::filesystem::path& file) {
    std::ifstream in(file,std::ios::binary);
    if(!in) throw std::runtime_error("missing "+file.string());
    std::string text{std::istreambuf_iterator<char>(in),{}};
    // Only normalize Windows line endings. A stray CR must not join tokens.
    size_t pos=0;
    while((pos=text.find("\r\n",pos))!=std::string::npos) text.erase(pos++,1);
    return text;
}
}
std::shared_ptr<const PublishedBundle> loadBundle(const std::filesystem::path& root) {
    auto b=std::make_shared<PublishedBundle>();
    const auto registry=root/"config/roster.json";
    const auto rosterData=read(registry);
    b->roster=parseRoster(rosterData);
    auto rows=content::parse(read(root/"config/cards.json"));
    if(!rows.is_array() || rows.size()!=b->roster.cards.size()) throw std::invalid_argument("collectible registry size mismatch");
    for(const auto& row:rows) {
        auto id=content::integer(row.at("id"),"id");
        if(!b->roster.cards.contains(id) || b->roster.cards.at(id).classes.front()!=row.at("faction"))
            throw std::invalid_argument("collectible registry mismatch: "+std::to_string(id));
    }
    auto rules=content::parse(read(root/"config/rules.json"));
    if(!rules.at("extras").is_array()) throw std::invalid_argument("invalid extras");
    for(const auto& c:rules.at("extras")) rows.push_back(c);
    b->catalogueVersion=rules.at("catalogueVersion").get<std::string>();
    if(b->catalogueVersion.size()!=64 || b->catalogueVersion.find_first_not_of("0123456789abcdef")!=std::string::npos)
        throw std::invalid_argument("invalid catalogue version");
    // Catch manual changes to compiled metadata even if the candidate retained
    // the previous exporter's digest. Numeric references are inspection links.
    auto fixed=rows;
    for(auto& row:fixed) {
        for(const char* key:{"id","faction","cost","attack","health","value","count","overload","armor","replacementPower"})
            if(row.contains(key)) content::integer(row.at(key),key);
        if(row.contains("pools")) {
            if(!row.at("pools").is_array()) throw std::invalid_argument("invalid pools");
            for(const auto& pool:row.at("pools")) content::integers(pool,"pools");
        }
        for(const char* key:{"name","text","cost","attack","health","target","trigger","spendsCorpses","pools","trait"})
            row.erase(key);
        // Inspection links are declared in outputs. Scalars never identify cards.
        for(const char* key:{"script","effect","value","count"}) row.erase(key);
    }
    b->fixedFields=digest(fixed.dump());
    std::map<std::string,std::string> sources;
    std::set<std::string> names;
    const std::set<std::string> targets{"none","ally","requiresAlly","enemy","foeUnit","unit","character","friendly","woundedFoe","unhurtUnit",
        "woundedUnit","weakUnit","strongUnit","smallFoe","hero","ownBeast","ownUndead","ownDemon","murloc","borrow",
        "foeSite","bigUnit","foeGuard"};
    const std::set<std::string> triggers{"enter","play","start","end","ambush","death","battlecry","enterDeath","counter","defend",
        "hurt","fallen","restored","overheal","castSpell","afterSpell","secretPlayed","played","heroAttack","powerUsed",
        "summoned","eachEnd","eachStart","drew","draw"};
    const std::set<std::string> kinds{"unit","spell","secret","relic","power","weapon","location","hero"};
    for(const auto& row:rows) {
        Card c;
#define GET(k) row.at(#k).get_to(c.k)
        GET(id); GET(name); GET(faction); GET(kind); GET(cost); GET(attack); GET(health); GET(text);
        GET(trigger); GET(script); GET(target); GET(value); GET(count); GET(art);
#undef GET
        c.effect=row.value("effect","");
        c.pools=row.value("pools",std::vector<Deck>{});
        validateAbility(c,row);
        c.replacementPower=row.value("replacementPower",0);
        if(row.contains("role")) {
            const auto& role=row.at("role");
            if(b->roster.cards.contains(c.id)) throw std::invalid_argument("collectible with token role: "+c.name);
            if(role=="bonus_mana" && c.kind=="spell" && !b->bonusMana) b->bonusMana=c.id;
            else if(role=="recruit" && c.kind=="unit" && !b->recruit) b->recruit=c.id;
            else throw std::invalid_argument("invalid token role: "+c.name);
        }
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
        if(row.contains("trait")) {
            if(row.at("trait")!="cleave" || c.trait!=Trait::None)
                throw std::invalid_argument("invalid trait: "+c.name);
            c.trait=Trait::Cleave;
        }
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
        if(row.contains("outputs")) {
            const auto& outputs=row.at("outputs");
            c.offers=outputs.value("gain",Deck{});
            c.summons=outputs.value("summon",Deck{});
            c.enemySummons=outputs.value("enemy",Deck{});
            c.legacy=outputs.value("legacy",Deck{});
            c.transforms=outputs.value("transform",Deck{});
            c.equipment=outputs.value("equip",Deck{});
        }
        c.races=row.value("races",std::vector<std::string>{});
        c.school=row.value("school","");
        c.rarity=row.value("rarity","");
        if(c.isRace("BEAST")) c.flags|=Beast;
        if(c.isRace("BEAST")) c.tribes|=Animal;
        if(c.isRace("DEMON")) c.tribes|=Demon;
        if(c.isRace("MURLOC")) c.tribes|=Murloc;
        if(c.id<=0 || (c.faction && !b->roster.heroes.contains(c.faction)) || c.cost<0 || c.cost>100 ||
           c.attack<0 || c.attack>100 || c.health<0 || c.health>100 || c.overload<0 || c.overload>10 ||
           ((c.kind=="unit" || c.kind=="location") && c.health<=0) || !kinds.contains(c.kind) || !targets.contains(c.target) ||
           !triggers.contains(c.trigger) || c.script.empty() || c.script.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789")!=std::string::npos ||
           !names.insert(c.name).second || !b->cards.emplace(c.id,c).second) throw std::invalid_argument("bad card: "+c.name);
        if(!sources.contains(c.script)) sources[c.script]=read(root/"scripts"/(c.script+".lua"));
    }
    if(!b->bonusMana || !b->recruit) throw std::invalid_argument("missing required token role");
    for(const auto& [id,c]:b->cards) {
        for(const auto& pool:c.pools) {
            if(pool.size()<2 || pool.size()>handCap) throw std::invalid_argument("invalid pool size: "+c.name);
            for(const Id ref:pool) if(!b->roster.cards.contains(ref)) throw std::invalid_argument("invalid pool card: "+c.name);
        }
        if(c.replacementPower && (!b->cards.contains(c.replacementPower) ||
           b->cards.at(c.replacementPower).kind!="power"))
            throw std::invalid_argument("invalid power reference: "+c.name);
        for(const auto ref:c.equipment)
            if(!b->cards.contains(ref) || b->cards.at(ref).kind!="weapon")
                throw std::invalid_argument("invalid equipment: "+c.name);
        for(const auto* pool:{&c.summons,&c.enemySummons,&c.legacy,&c.transforms}) for(const Id ref:*pool)
            if(!b->cards.contains(ref) || b->cards.at(ref).kind!="unit") throw std::invalid_argument("invalid output: "+c.name);
        for(Id option:c.offers) if(!b->cards.contains(option) || b->cards.at(option).kind=="power")
            throw std::invalid_argument("invalid choice: "+c.name);
    }
    for(const auto& [id,hero]:b->roster.heroes) {
        const auto& skill=b->power(id);
        if(skill.kind!="power" || skill.faction!=id || !b->valid(id,hero.deck))
            throw std::invalid_argument("bad hero: "+std::to_string(id));
    }
    b->hash=digest(Json::array({rows,rules,sources,Json::parse(rosterData),contracts()}).dump());
    for(const auto& [name,source]:sources) b->scripts.emplace(name,compileScript(name,source));
    State sample;
    sample.content=b->hash;
    sample.players[0].board.push_back({3,b->recruit,1,1,1});
    sample.players[1].board.push_back({4,b->recruit,1,1,1});
    for(const auto& [id,card]:b->cards) probe(sample,*b,Skill{0,id,3,3});
    return b;
}
}
