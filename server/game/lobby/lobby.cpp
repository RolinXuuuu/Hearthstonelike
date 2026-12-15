#include "lobby.hpp"
#include "app/entropy.hpp"
#include "content/versions.hpp"
#include "room/room.hpp"
#include <mutex>
#include <unordered_map>

namespace ember {
namespace {
class Lobby final:public Service {
    net::io_context& io;
    const bool accountsOnly;
    Versions versions;
    Metrics stats;
    ai::Worker bots;
    Archive archive;
    PlayerExchange exchange;
    const RoomServices services;
    std::mutex gate;
    std::unordered_map<std::string,std::shared_ptr<Room>> table;

    std::shared_ptr<Room> lookup(const std::string& code) {
        std::lock_guard lock(gate);
        auto it=table.find(code);
        return it==table.end()?nullptr:it->second;
    }
    std::shared_ptr<Room> allocate() {
        std::lock_guard lock(gate);
        if(table.size()>=10000) return nullptr;
        std::string code;
        do {code=std::to_string(100000+entropy()%900000);} while(table.contains(code));
        auto room=std::make_shared<Room>(io,code,versions.snapshot(),services,[this,code] {
            std::lock_guard guard(gate);
            table.erase(code);
        });
        table.emplace(code,room);
        return room;
    }
public:
    Lobby(net::io_context& ctx,const LobbyOptions& opt)
        :io(ctx),accountsOnly(opt.accountsOnly),versions(io,opt.versions),bots(opt.ai,stats),
         archive(opt.replays),exchange(opt.exchange),
         services{std::chrono::seconds(opt.turn),std::chrono::seconds(opt.grace),stats,bots,archive,exchange} {}
    void shutdown() override { bots.shutdown(); exchange.shutdown(); archive.shutdown(); }
    std::string metrics() override { return stats.render(); }
    void receive(Link peer,wire::Request req) override {
        if(req.protocol()!=1 && req.protocol()!=2) return reject(peer,"PROTOCOL");
        if(req.protocol()==1 && (accountsOnly || !req.ticket().empty())) return reject(peer,"ACCOUNT_REQUIRED");
        auto op=req.op();
        const bool fresh=op==wire::CREATE || op==wire::BOT;
        if((op==wire::ACT)!=!peer->room.empty()) return reject(peer,"SESSION");
        auto room=fresh?allocate():lookup(op==wire::ACT?peer->room:req.room());
        if(!room) return reject(peer,fresh?"FULL":"NO_ROOM");
        // Only the socket executor writes membership, even for a failed join.
        peer->room=room->code;
        room->receive(std::move(peer),std::move(req));
    }
    void lost(Link peer) override {
        if(auto room=lookup(peer->room)) room->lost(std::move(peer));
    }
};
}
std::shared_ptr<Service> makeLobby(net::io_context& io,const LobbyOptions& opt) {
    return std::make_shared<Lobby>(io,opt);
}
}
