#include "room.hpp"

namespace ember {
void Room::settle(Events events,const std::string& reason) {
    phase=Lifecycle::Settling;
    ++timerGeneration;
    // The final move is committed. Neither a turn timeout nor a disconnect can
    // generate another command. The recovery window starts at durable storage.
    for(auto& seat:seats) seat.expires=Clock::time_point::max();
    timer.expires_after(std::chrono::milliseconds(250));
    timer.async_wait([self=shared_from_this()](auto ec) {
        if(!ec && self->phase==Lifecycle::Settling)
            for(int side:{0,1}) self->send(side);
    });
    MatchResult result{{seats[0].player,seats[1].player},{seats[0].deckName,seats[1].deckName},
                       log.factions,state->winner,state->turn,reason,matchId,bundle->hash,bundle->roster.version};
    services.exchange.publish(result,strand,[self=shared_from_this(),events=std::move(events)] {
        if(self->phase!=Lifecycle::Settling) return;
        self->phase=Lifecycle::Finished;
        self->archive();
        for(int side:{0,1}) self->send(side,events);
        self->timer.expires_after(self->services.retain);
        self->timer.async_wait([self](auto ec) {
            if(!ec && self->phase==Lifecycle::Finished) self->close();
        });
    });
}
}
