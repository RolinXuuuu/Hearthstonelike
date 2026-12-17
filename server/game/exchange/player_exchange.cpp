#include "player_exchange.hpp"
#include "support/digest.hpp"
#include <boost/asio/post.hpp>
#include <chrono>
#include <fstream>
#include <nlohmann/json.hpp>

namespace ember {
namespace fs=std::filesystem;
namespace {
int64_t nowSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

}

void PlayerExchange::redeem(std::string token,int op,std::string room,boost::asio::any_io_executor owner,Admission done) {
    boost::asio::post(readers,[this,token=std::move(token),op,room=std::move(room),
                               owner=std::move(owner),done=std::move(done)]() mutable {
        auto entry=take(token,op,room);
        boost::asio::post(owner,[done=std::move(done),entry=std::move(entry)]() mutable {done(std::move(entry));});
    });
}

std::optional<EntryTicket> PlayerExchange::take(const std::string& token, int op, const std::string& room) const {
    if(token.size()!=64) return std::nullopt;
    const auto name=digest(token);
    const auto dir=folder/"tickets";
    const auto used=dir/(name+".used");
    std::error_code ec;
    fs::rename(dir/(name+".json"),used,ec);
    if(ec) return std::nullopt;
    try {
        auto ticket=nlohmann::json::parse(std::ifstream(used));
        fs::remove(used,ec);
        if(ticket.at("expires").get<int64_t>()<=nowSeconds() || ticket.at("op")!=op || ticket.at("room")!=room)
            return std::nullopt;
        const auto& snapshot=ticket.at("deck");
        EntryTicket entry;
        entry.rosterVersion=ticket.value("rosterVersion","");
        ticket.at("player").get_to(entry.player);
        if(entry.player.size()!=64) return std::nullopt;
        snapshot.at("name").get_to(entry.deckName);
        snapshot.at("faction").get_to(entry.faction);
        snapshot.at("cards").get_to(entry.cards);
        return entry;
    } catch(const nlohmann::json::exception&) {
        fs::remove(used,ec);
        return std::nullopt;
    }
}

void PlayerExchange::publish(const MatchResult& result, boost::asio::any_io_executor owner, std::function<void()> done) {
    const auto finished=nowSeconds();
    nlohmann::json data={{"id",result.id},{"players",result.players},{"decks",result.decks},{"factions",result.factions},
        {"winner",result.winner},{"turns",result.turns},{"finished",finished},{"reason",result.reason},
        {"content",result.content},{"rosterVersion",result.rosterVersion}};
    outbox.enqueue(result.id,data.dump(),finished,[owner=std::move(owner),done=std::move(done)]() mutable {
        boost::asio::post(owner,std::move(done));
    });
}
}
