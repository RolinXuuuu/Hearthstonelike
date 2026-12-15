#pragma once
#include "battle/core/game.hpp"
#include <utility>
#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/thread_pool.hpp>
#include <functional>

namespace ember {
struct EntryTicket {
    std::string player, deckName;
    int faction{};
    Deck cards;
};

struct MatchResult {
    std::array<std::string,2> players, decks;
    std::array<int,2> factions;
    int winner, turns;
    std::string reason;
};

class PlayerExchange {
    struct Delivery;
    const std::filesystem::path folder;
    boost::asio::thread_pool writer{1};
    void enqueue(Delivery);
public:
    explicit PlayerExchange(const std::filesystem::path& path):folder(path) {}
    std::optional<EntryTicket> redeem(const std::string& token, int op, const std::string& room) const;
    void publish(const MatchResult&, boost::asio::any_io_executor owner, std::function<void()> done);
    void shutdown() { writer.join(); }
};
}
