#include "room.hpp"

namespace ember {
void Room::settle(Events events,const std::string& reason) {
    settling=true;
    ++timerGeneration;
    timer.cancel();
    MatchResult result{{seats[0].player,seats[1].player},{seats[0].deckName,seats[1].deckName},
                       log.factions,state->winner,state->turn,reason};
    services.exchange.publish(result,strand,[self=shared_from_this(),events=std::move(events)] {
        for(int side:{0,1}) self->send(side,events);
        self->close();
    });
}
}
