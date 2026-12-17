#include "content/load.hpp"
#include "support/digest.hpp"
#include <fstream>
#include "content/json.hpp"
#include <set>
#include <stdexcept>

namespace ember {
Roster loadRoster(const std::filesystem::path& file) {
    std::ifstream stream(file);
    if(!stream) throw std::runtime_error("missing "+file.string());
    return parseRoster(std::string{std::istreambuf_iterator<char>(stream),{}});
}
Roster parseRoster(const std::string& text) {
    const auto source=content::parse(text);
    if(!source.at("classes").is_array() || !source.at("cards").is_array())
        throw std::invalid_argument("invalid roster arrays");
    Roster result;
    result.version=digest(text);
    std::set<int> powers;
    for(auto& row:source.at("classes")) {
        const int hero=content::integer(row.at("id"),"hero");
        const auto& power=row.at("power");
        content::integers(row.at("deck"),"deck");
        HeroDefinition h{content::integer(power.at("id"),"power"),row.at("deck")};
        if(hero<=0 || h.power<=0 || !powers.insert(h.power).second || !result.heroes.emplace(hero,h).second)
            throw std::invalid_argument("invalid hero registry");
    }
    if(result.heroes.empty()) throw std::invalid_argument("empty hero registry");
    for(auto& row:source.at("cards")) {
        const int id=content::integer(row.at("id"),"collectible");
        content::integer(row.at("limit"),"limit");
        content::integers(row.at("classIds"),"classIds");
        content::integers(row.at("runes"),"runes");
        DeckRule rule{row.at("classIds"),row.at("limit"),row.at("runes")};
        bool invalid=row.at("runes").size()!=3 || rule.classes.empty() ||
            std::set<int>(rule.classes.begin(),rule.classes.end()).size()!=rule.classes.size() || rule.limit<1 || rule.limit>2;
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
