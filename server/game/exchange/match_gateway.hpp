#pragma once
#include "battle/model/types.hpp"
#include <optional>
#include <string>
#include <utility>
#include <boost/asio/any_io_executor.hpp>
#include <functional>

namespace ember {
struct EntryTicket {
    std::string player, deckName, rosterVersion;
    int faction{};
    Deck cards;
};

struct MatchResult {
    std::array<std::string,2> players, decks;
    std::array<int,2> factions;
    int winner, turns;
    std::string reason, id, content, rosterVersion;
};

// The room supplies the executor that owns its seats and committed state.
class MatchGateway {
public:
    using Admission=std::function<void(std::optional<EntryTicket>)>;
    virtual ~MatchGateway()=default;
    virtual void redeem(std::string token,int op,std::string room,boost::asio::any_io_executor owner,Admission)=0;
    virtual void publish(const MatchResult&,boost::asio::any_io_executor owner,std::function<void()> stored)=0;
};
}
