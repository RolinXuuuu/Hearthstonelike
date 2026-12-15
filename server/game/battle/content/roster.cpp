#include "roster.hpp"
#include <algorithm>
#include <fstream>
#include <set>
#include <nlohmann/json.hpp>

namespace ember {
bool DeckRule::allows(int hero) const {
    return std::ranges::find(classes,0)!=classes.end() || std::ranges::find(classes,hero)!=classes.end();
}

bool Roster::valid(int hero, const std::vector<int32_t>& ids, bool complete) const {
    if(!heroes.contains(hero) || ids.size()>30 || (complete && ids.size()!=30)) return false;
    std::map<int32_t,int> used;
    std::array<int,3> runes{};
    for(auto id:ids) {
        const auto it=cards.find(id);
        if(it==cards.end()) return false;
        const auto& rule=it->second;
        if(!rule.allows(hero) || ++used[id]>rule.limit) return false;
        for(size_t k=0;k<3;k++) runes[k]=std::max(runes[k],rule.runes[k]);
    }
    return runes[0]+runes[1]+runes[2]<=3;
}

Roster Roster::load(const std::filesystem::path& file) {
    const auto source=nlohmann::json::parse(std::ifstream(file));
    Roster result;
    std::set<int> powers;
    for(auto& row:source.at("classes")) {
        const int hero=row.at("id");
        const auto& power=row.at("power");
        HeroDefinition h{power.at("id"),power.at("effect"),row.at("deck")};
        if(hero<=0 || h.power<=0 || !powers.insert(h.power).second || !result.heroes.emplace(hero,h).second)
            throw std::invalid_argument("invalid hero registry");
    }
    if(result.heroes.empty()) throw std::invalid_argument("empty hero registry");
    for(auto& row:source.at("cards")) {
        int id=row.at("id");
        DeckRule rule{row.at("classIds"),row.at("limit"),row.at("runes")};
        bool invalid=row.at("runes").size()!=3 || rule.classes.empty() || rule.limit<1 || rule.limit>2;
        for(int f:rule.classes) if(f==0 ? rule.classes.size()!=1 : !result.heroes.contains(f)) invalid=true;
        for(int n:rule.runes) if(n<0 || n>3) invalid=true;
        if(invalid || id<=0 || powers.contains(id) || !result.cards.emplace(id,rule).second)
            throw std::invalid_argument("bad collectible rule: "+std::to_string(id));
    }
    for(const auto& [id,h]:result.heroes) if(!result.valid(id,h.deck))
        throw std::invalid_argument("invalid class deck: "+std::to_string(id));
    return result;
}
}
