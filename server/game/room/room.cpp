#include "room.hpp"
#include "app/entropy.hpp"
#include "projection/projection.hpp"
#include <algorithm>
#include <spdlog/spdlog.h>

namespace ember {
namespace {
std::string token() { return digest(std::to_string(entropy())+":"+std::to_string(entropy())); }
}

Room::Room(net::io_context& io,std::string id,std::shared_ptr<const Bundle> data,
           RoomServices resources,std::function<void()> release)
    :code(std::move(id)),strand(net::make_strand(io)),timer(strand),bundle(std::move(data)),
     services(resources),unregister(std::move(release)) {}

void Room::receive(Link peer,wire::Request req) {
    net::post(strand,[self=shared_from_this(),peer=std::move(peer),req=std::move(req)] {
        if(self->closed || self->settling) return reject(peer,"NO_ROOM");
        if(!self->seats[0].token.empty() && (req.protocol()==2)!=!self->seats[0].player.empty())
            return reject(peer,"ROOM_MODE");
        switch(req.op()) {
        case wire::ACT: return self->submit(peer,req);
        case wire::RESUME: return self->resume(peer,req.token());
        default: return self->enter(peer,req);
        }
    });
}

void Room::enter(const Link& peer,const wire::Request& req) {
    const bool fresh=req.op()==wire::CREATE || req.op()==wire::BOT;
    if(!fresh && (req.op()!=wire::JOIN || state || seats[0].token.empty())) return reject(peer,"ROOM_BUSY");
    int side=fresh?0:1;
    auto deny=[&](const char* reason) {
        reject(peer,reason);
        if(fresh) close();
    };
    EntryTicket entry;
    if(req.protocol()==2) {
        if(req.deck_size()!=0 || req.faction()!=0) return deny("TICKET");
        auto ticket=services.exchange.redeem(req.ticket(),req.op(),req.room());
        if(!ticket) return deny("TICKET");
        if(side==1 && seats[0].player==ticket->player) return deny("SELF_JOIN");
        entry=std::move(*ticket);
    } else {
        entry.faction=req.faction();
        entry.cards.assign(req.deck().begin(),req.deck().end());
    }
    if(!bundle->valid(entry.faction,entry.cards)) return deny("DECK");
    log.decks[side]=std::move(entry.cards);
    log.factions[side]=entry.faction;
    seats[side].player=std::move(entry.player);
    seats[side].deckName=std::move(entry.deckName);
    seats[side].link=peer;
    seats[side].token=token();
    if(req.op()==wire::CREATE) {
        send(0,{},true);
        return schedule();
    }
    if(req.op()==wire::BOT) {
        bot=true;
        const auto& heroes=bundle->roster.heroes;
        const auto& [id,hero]=*std::next(heroes.begin(),entropy()%heroes.size());
        log.factions[1]=id;
        log.decks[1]=hero.deck;
    }
    log.seed=entropy();
    log.content=bundle->hash;
    try { state=create(*bundle,log.seed,log.factions,log.decks); }
    catch(const std::exception& e) {return fault(e.what());}
    ++services.stats.active;
    if(bot) ++services.stats.training;
    log.first=state->active;
    deadline=Clock::now()+services.turnTime;
    send(0,{},fresh);
    send(1,{},true);
    schedule();
}

void Room::resume(const Link& peer,const std::string& credential) {
    for(int side:{0,1}) {
        auto& seat=seats[side];
        if(seat.token.empty() || credential!=seat.token || seat.expires<=Clock::now()) continue;
        if(auto prev=seat.link.lock()) prev->close();
        seat.link=peer;
        seat.expires=Clock::time_point::max();
        seat.token=token();
        send(side,{},true);
        send(1-side);
        return schedule();
    }
    reject(peer,"SESSION");
}

void Room::lost(Link peer) {
    net::post(strand,[self=shared_from_this(),peer=std::move(peer)] {
        if(self->closed || self->settling) return;
        for(int side:{0,1}) {
            auto& seat=self->seats[side];
            if(seat.link.lock()!=peer) continue;
            seat.link.reset();
            seat.expires=Clock::now()+self->services.grace;
            self->send(1-side);
            return self->schedule();
        }
    });
}

void Room::submit(const Link& peer,const wire::Request& req) {
    for(int side:{0,1}) {
        const auto& seat=seats[side];
        if(seat.link.lock()!=peer || !state) continue;
        if(req.seq()<=seat.seq) return send(side);
        if(req.version()!=state->version || req.seq()!=seat.seq+1) {
            ++services.stats.rejected;
            return send(side,{},false,"STALE");
        }
        const auto& c=req.command();
        return action(side,{Move(c.kind()),c.source(),c.target(),c.request(),c.instance(),c.position()},"human",req.seq());
    }
    reject(peer,"SESSION");
}

void Room::send(int side,const Events& events,bool welcome,const std::string& error) {
    auto peer=seats[side].link.lock();
    if(!peer) return;
    wire::Reply reply;
    reply.set_room(code); reply.set_ack(seats[side].seq); reply.set_error(error);
    reply.set_content(bundle->hash); reply.set_training(bot);
    if(welcome) {reply.set_token(seats[side].token); catalogue(*bundle,reply);}
    if(state) {
        auto& v=*reply.mutable_view();
        v=project(*state,*bundle,side,events);
        v.set_remaining_ms(std::max(0,int(std::chrono::duration_cast<std::chrono::milliseconds>(deadline-Clock::now()).count())));
        for(int i:{0,1}) v.mutable_players(i)->set_connected((bot && i==1) || !seats[i].link.expired());
    }
    peer->send(reply.SerializeAsString());
}

void Room::schedule() {
    timer.expires_at(std::min({deadline,seats[0].expires,seats[1].expires}));
    timer.async_wait([self=shared_from_this(),generation=++timerGeneration](auto ec){
        if(!ec && !self->closed && generation==self->timerGeneration) self->timeout();
    });
    if(!bot || thinking || !state || state->actor()!=1) return;
    thinking=true;
    services.bots.submit(ai::observe(*state,*bundle,1,entropy()),bundle,strand,
        [self=shared_from_this()](int version,Command cmd,const std::string& error) {
            self->thinking=false;
            if(self->closed || self->settling) return;
            if(version!=self->state->version) return self->schedule();
            if(!error.empty()) return self->fault(error);
            self->action(1,cmd,"beam");
        });
}

void Room::timeout() {
    if(!state) {
        if(auto peer=seats[0].link.lock()) reject(peer,"ROOM_EXPIRED");
        return close();
    }
    for(int i:{0,1}) if(seats[i].expires<=Clock::now()) return action(i,{Move::Concede},"disconnect");
    const int side=state->actor();
    const auto fallback=state->phase==Phase::Mulligan ? Command{Move::Keep} :
        state->prompt() ? legal(*state,*bundle,side).at(0) : Command{Move::End};
    action(side,fallback,"timeout");
}

void Room::action(int side,Command cmd,const std::string& origin,uint64_t seq) {
    const auto start=Clock::now();
    Events events;
    const int turn=state->turn;
    try {
        if(!apply(*state,*bundle,side,cmd,&events)) {
            ++services.stats.rejected;
            return send(side,{},false,"ILLEGAL");
        }
        log.append(*state,side,cmd,origin);
    } catch(const std::exception& e) {return fault(e.what());}
    if(seq) seats[side].seq=seq;
    if(turn!=state->turn) deadline=Clock::now()+(state->fastTurn()?std::min(services.turnTime,std::chrono::seconds(15)):services.turnTime);
    services.stats.recordAction(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count());
    if(state->phase==Phase::Finished && !seats[0].player.empty()) {
        const char* reason=origin=="disconnect"?"disconnect":cmd.kind==Move::Concede?"concede":"normal";
        return settle(std::move(events),reason);
    }
    for(int i:{0,1}) send(i,events);
    if(state->phase==Phase::Finished) close();
    else schedule();
}

void Room::fault(const std::string& what) {
    ++services.stats.faults;
    spdlog::error("room={} content={} failure={}",code,bundle->hash,what);
    for(auto& seat:seats) if(auto peer=seat.link.lock()) reject(peer,"MATCH_FAULT");
    close();
}

void Room::close() {
    closed=true;
    timer.cancel();
    if(state) {
        services.archive.save(code,std::move(log));
        --services.stats.active;
        if(bot) --services.stats.training;
    }
    unregister();
}
}
