#include "record.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
namespace ember {
using Json=nlohmann::json;
void Record::append(const State& s,int side,Command cmd,std::string origin) {
    steps.push_back({side,cmd,std::move(origin),hash(s)});
}
void Record::save(const std::filesystem::path& path) const {
    Json j={{"engine","0.2.0"},{"protocol",2},{"rules",2},{"content",content},{"seed",seed},
            {"factions",factions},{"decks",decks},{"first",first},{"steps",Json::array()}};
    for(auto& [side,c,origin,after]:steps)
        j["steps"].push_back({side,int(c.kind),c.source,c.target,c.request,c.instance,c.position,origin,after});
    std::ofstream out(path,std::ios::binary);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<j.dump(1)<<'\n';
    out.close();
}
Record Record::load(const std::filesystem::path& path) {
    auto j=Json::parse(std::ifstream(path));
    if(j.at("engine")!="0.2.0" || j.at("protocol")!=2 || j.at("rules")!=2) throw std::runtime_error("unsupported replay");
    Record r{j.at("seed"),j.at("factions"),j.at("decks"),j.at("content"),j.at("first")};
    for(auto& k:j.at("steps"))
        r.steps.push_back({k.at(0),{Move(k.at(1).get<int>()),k.at(2),k.at(3),k.at(4),k.at(5),k.at(6)},k.at(7),k.at(8)});
    return r;
}
State Record::play(const Bundle& b,int through,bool verbose) const {
    if(b.hash!=content) throw std::runtime_error("requires bundle "+content);
    auto s=create(b,seed,factions,decks);
    if(s.active!=first) throw std::runtime_error("first player mismatch");
    for(auto& step:steps) {
        if(s.version==through) break;
        const int n=s.version+1;
        if(!apply(s,b,step.side,step.cmd)) throw std::runtime_error("illegal command at step "+std::to_string(n));
        const auto actual=hash(s);
        if(verbose) std::cout<<n<<" "<<step.origin<<" "<<actual<<'\n';
        if(step.after!=actual) throw std::runtime_error("first mismatch step "+std::to_string(n)+" expected="+step.after+" actual="+actual);
    }
    return s;
}
}
