#include "player_exchange.hpp"
#include "app/entropy.hpp"
#include <boost/asio/post.hpp>
#include <boost/asio/steady_timer.hpp>
#include <chrono>
#include <fstream>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

namespace ember {
namespace fs=std::filesystem;
namespace {
int64_t nowSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

void writeResult(const fs::path& dir, const std::string& id, const std::string& data) {
    fs::create_directories(dir);
    const auto tmp=dir/(id+".tmp");
    std::ofstream out(tmp,std::ios::binary);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<data;
    out.close();
    fs::rename(tmp,dir/(id+".json"));
}
}

std::optional<EntryTicket> PlayerExchange::redeem(const std::string& token, int op, const std::string& room) const {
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

struct PlayerExchange::Delivery {
    std::string id, data;
    boost::asio::any_io_executor owner;
    std::function<void()> done;
};

void PlayerExchange::publish(const MatchResult& result, boost::asio::any_io_executor owner, std::function<void()> done) {
    const auto id=digest(std::to_string(entropy())+":"+std::to_string(entropy()));
    nlohmann::json data={{"id",id},{"players",result.players},{"decks",result.decks},{"factions",result.factions},
        {"winner",result.winner},{"turns",result.turns},{"finished",nowSeconds()},{"reason",result.reason}};
    enqueue({id,data.dump(),std::move(owner),std::move(done)});
}

// Reuse the exact payload on retry. Only a published .json may unlock the final view.
void PlayerExchange::enqueue(Delivery delivery) {
    boost::asio::post(writer,[this,pending=std::move(delivery)]() mutable {
        try {
            writeResult(folder/"results",pending.id,pending.data);
        } catch(const std::exception& e) {
            spdlog::error("pending match {}: {}",pending.id,e.what());
            auto retry=std::make_shared<boost::asio::steady_timer>(pending.owner,std::chrono::seconds(2));
            retry->async_wait([this,retry,pending=std::move(pending)](auto ec) mutable {
                if(!ec) enqueue(std::move(pending));
            });
            return;
        }
        boost::asio::post(pending.owner,std::move(pending.done));
    });
}
}
