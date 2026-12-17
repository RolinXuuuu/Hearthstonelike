#include "record.hpp"
#include "game.pb.h"
#include "replay/snapshot.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
namespace ember {
using Json=nlohmann::json;
void Record::append(const State& s,int side,Command cmd,std::string origin,const Events& events) {
    steps.push_back({side,cmd,std::move(origin),hash(s),eventHash(events)});
}
void Record::save(const std::filesystem::path& path) const {
    Json j={{"engine",EMBER_ENGINE_VERSION},{"protocol",int(wire::PROTOCOL_VERSION_CURRENT)},{"snapshot",snapshotFormat},
            {"content",content},{"rosterVersion",rosterVersion},{"matchId",matchId},{"seed",seed},
            {"factions",factions},{"decks",decks},{"first",first},{"steps",Json::array()}};
    for(auto& [side,c,origin,after,events]:steps)
        j["steps"].push_back({side,int(c.kind),c.source,c.target,c.request,c.instance,c.position,origin,after,events});
    std::ofstream out(path,std::ios::binary);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<j.dump(1)<<'\n';
    out.close();
}
Record Record::load(const std::filesystem::path& path) {
    auto j=Json::parse(std::ifstream(path));
    if(j.at("engine")!=EMBER_ENGINE_VERSION) throw std::runtime_error("unsupported replay engine");
    if(j.at("protocol")!=int(wire::PROTOCOL_VERSION_CURRENT)) throw std::runtime_error("unsupported replay protocol");
    if(j.at("snapshot")!=snapshotFormat) throw std::runtime_error("unsupported snapshot format");
    Record r{j.at("seed"),j.at("factions"),j.at("decks"),j.at("content"),j.at("rosterVersion"),
             j.at("first"),j.at("matchId")};
    for(auto& k:j.at("steps"))
        r.steps.push_back({k.at(0),{Move(k.at(1).get<int>()),k.at(2),k.at(3),k.at(4),k.at(5),k.at(6)},k.at(7),k.at(8),k.at(9)});
    return r;
}
State Record::play(const Bundle& b,int through,bool verbose) const {
    if(b.hash!=content) throw std::runtime_error("requires bundle "+content);
    if(b.roster.version!=rosterVersion) throw std::runtime_error("requires roster "+rosterVersion);
    if(through < -1 || (through>=0 && size_t(through)>steps.size()))
        throw std::runtime_error("step outside replay");
    auto s=create(b,seed,factions,decks);
    if(s.active!=first) throw std::runtime_error("first player mismatch");
    for(auto& step:steps) {
        if(s.version==through) break;
        const int n=s.version+1;
        auto result=ember::step(s,b,step.side,step.cmd);
        if(!result) throw std::runtime_error("illegal command at step "+std::to_string(n));
        s=std::move(result->state);
        const auto actual=hash(s);
        const auto emitted=eventHash(result->events);
        if(verbose) std::cout<<n<<" "<<step.origin<<" "<<actual<<" events="<<emitted<<'\n';
        if(step.events!=emitted) throw std::runtime_error("first event mismatch step "+std::to_string(n)+
            " expected="+step.events+" actual="+emitted);
        if(step.after!=actual) throw std::runtime_error("first mismatch step "+std::to_string(n)+" expected="+step.after+" actual="+actual);
    }
    return s;
}
}
