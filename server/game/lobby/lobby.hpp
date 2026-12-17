#pragma once
#include "network/service.hpp"

namespace ember {
struct LobbyOptions {
    std::string versions="content.current",replays="replays",exchange="player-exchange",outbox="match-outbox";
    int ai=2,turn=75,grace=90,retain=90;
    bool accountsOnly=false;
};
std::shared_ptr<Service> makeLobby(net::io_context&, const LobbyOptions&);
}
