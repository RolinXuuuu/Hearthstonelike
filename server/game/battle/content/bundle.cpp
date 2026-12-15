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
    if((f!=1 && f!=2) || d.size()!=30) return false;
    std::map<Id,int> copies;
    for(auto id:d) {
        if(id<10001 || !cards.contains(id) || ++copies[id]>2) return false;
        const auto& c=cards.at(id);
        if(c.faction!=0 && c.faction!=f) return false;
    }
    return true;
}
std::shared_ptr<const Bundle> Bundle::load(const std::filesystem::path& root) {
    auto b=std::make_shared<Bundle>();
    auto rows=Json::parse(read(root/"config/cards.json"));
    auto rules=Json::parse(read(root/"config/rules.json"));
    for(const auto& c:rules.at("extras")) rows.push_back(c);
    std::set<std::string> names;
    const std::set<std::string> targets{"none","ally","requiresAlly","enemy","foeUnit","unit"};
    const std::set<std::string> triggers{"enter","play","start","end","ambush","death"};
    const std::set<std::string> kinds{"unit","spell","secret","relic","power"};
    for(const auto& row:rows) {
        Card c;
#define GET(k) row.at(#k).get_to(c.k)
        GET(id); GET(name); GET(faction); GET(kind); GET(cost); GET(attack); GET(health); GET(text);
        GET(trigger); GET(script); GET(target); GET(value); GET(count); GET(art);
#undef GET
        if(c.id<=0 || c.faction<0 || c.faction>2 || c.cost<0 || c.cost>10 || c.count<1 || c.count>32 ||
           c.value<0 || c.value>1000000 || c.attack<0 || c.attack>100 || c.health>100 ||
           (c.kind=="unit" && c.health<=0) || !kinds.contains(c.kind) || !targets.contains(c.target) ||
           !triggers.contains(c.trigger) || c.script.empty() || c.script.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789")!=std::string::npos ||
           !names.insert(c.name).second || !b->cards.emplace(c.id,c).second) throw std::invalid_argument("bad card: "+c.name);
        if(!b->scripts.contains(c.script)) b->scripts[c.script]=read(root/"scripts"/(c.script+".lua"));
    }
    for(int i:{0,1}) {
        for(int id:rules.at("presets").at(i)) b->presets[i].insert(b->presets[i].end(),2,id);
        if(!b->valid(i+1,b->presets[i]) || !b->cards.contains(9101+i)) throw std::invalid_argument("bad preset");
    }
    b->hash=digest(Json::array({rows,rules,b->scripts}).dump());
    validate_scripts(*b);
    return b;
}
}
