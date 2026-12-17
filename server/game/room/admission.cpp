#include "room.hpp"
#include "support/entropy.hpp"
#include <spdlog/spdlog.h>

namespace ember {
void Room::deny(const Link& peer,wire::Op op,const char* reason) {
    if(peer) reject(peer,reason);
    if(op==wire::CREATE || op==wire::BOT) close();
}

void Room::enter(const Link& peer,const wire::Request& req) {
    const auto op=req.op();
    const bool fresh=op==wire::CREATE || op==wire::BOT;
    if(phase!=Lifecycle::Waiting || pendingSeat ||
       (!fresh && (op!=wire::JOIN || seats[0].token.empty()))) return reject(peer,"ROOM_BUSY");
    if(req.roster_version()!=bundle->roster.version) return deny(peer,op,"ROSTER_MISMATCH");
    if(req.catalogue_version()!=bundle->catalogueVersion) return deny(peer,op,"CATALOGUE_MISMATCH");
    if(!req.account()) {
        EntryTicket entry;
        entry.faction=req.faction();
        entry.cards.assign(req.deck().begin(),req.deck().end());
        return admit(peer,op,std::move(entry));
    }
    if(req.deck_size()!=0 || req.faction()!=0) return deny(peer,op,"TICKET");
    const auto generation=++nextAdmission;
    pendingSeat=Reservation{peer,op,generation};
    admissionTimer.expires_after(services.ticketWait);
    admissionTimer.async_wait([weak=weak_from_this(),generation](auto ec) {
        if(!ec) if(auto self=weak.lock()) self->redeemed(generation,std::nullopt,true);
    });
    services.exchange.redeem(req.ticket(),op,req.room(),strand,
        [weak=weak_from_this(),generation](auto ticket) {
            if(auto self=weak.lock()) self->redeemed(generation,std::move(ticket));
        });
}

void Room::redeemed(uint64_t generation,std::optional<EntryTicket> ticket,bool timeout) {
    if(phase!=Lifecycle::Waiting || !pendingSeat || pendingSeat->generation!=generation) return;
    auto peer=pendingSeat->link.lock();
    const auto op=pendingSeat->op;
    pendingSeat.reset();
    admissionTimer.cancel();
    if(!peer || !ticket) return deny(peer,op,timeout?"TICKET_TIMEOUT":"TICKET");
    if(ticket->rosterVersion!=bundle->roster.version) return deny(peer,op,"ROSTER_MISMATCH");
    if(op==wire::JOIN && seats[0].player==ticket->player) return deny(peer,op,"SELF_JOIN");
    admit(peer,op,std::move(*ticket));
}

void Room::admit(const Link& peer,wire::Op op,EntryTicket entry) {
    const bool fresh=op!=wire::JOIN;
    const int side=fresh?0:1;
    if(!bundle->valid(entry.faction,entry.cards)) return deny(peer,op,"DECK");
    log.decks[side]=std::move(entry.cards);
    log.factions[side]=entry.faction;
    seats[side].player=std::move(entry.player);
    seats[side].deckName=std::move(entry.deckName);
    seats[side].link=peer;
    seats[side].token=token();
    if(op==wire::CREATE) {
        send(0,{},true);
        return schedule();
    }
    if(op==wire::BOT) {
        bot=true;
        const auto& heroes=bundle->roster.heroes;
        const auto& [id,hero]=*std::next(heroes.begin(),entropy()%heroes.size());
        log.factions[1]=id;
        log.decks[1]=hero.deck;
    }
    log.seed=entropy();
    log.content=bundle->hash;
    log.rosterVersion=bundle->roster.version;
    log.matchId=matchId=token();
    try { state=std::make_unique<const State>(create(*bundle,log.seed,log.factions,log.decks)); }
    catch(const std::exception& e) {return fault(e.what());}
    phase=Lifecycle::Playing;
    spdlog::info("room={} match={} content={} started",code,matchId,log.content);
    ++services.stats.active;
    if(bot) ++services.stats.training;
    log.first=state->active;
    deadline=Clock::now()+services.turnTime;
    send(0,{},fresh);
    send(1,{},true);
    schedule();
}

}
