#pragma once
#include "network/service.hpp"
#include "content/load.hpp"
#include "ai/worker.hpp"
#include "exchange/match_gateway.hpp"
#include "replay/archive.hpp"
#include <chrono>
#include <functional>
#include <optional>

namespace ember {
struct RoomServices {
    std::chrono::seconds turnTime, grace, retain;
    Metrics& stats;
    ai::Worker& bots;
    Archive& archive;
    MatchGateway& exchange;
    std::chrono::milliseconds ticketWait{5000};
};

class Room : public std::enable_shared_from_this<Room> {
public:
    const std::string code;
    Room(net::io_context&,std::string,std::shared_ptr<const PublishedBundle>,RoomServices,std::function<void()>);
    void receive(Link,wire::Request);
    void lost(Link);

private:
    using Clock=std::chrono::steady_clock;
    struct Seat {
        std::weak_ptr<Peer> link;
        std::string token;
        std::string player,deckName;
        uint64_t seq=0;
        Clock::time_point expires=Clock::time_point::max();
    };
    net::strand<net::io_context::executor_type> strand;
    net::steady_timer timer, admissionTimer;
    struct Reservation {
        std::weak_ptr<Peer> link;
        wire::Op op;
        uint64_t generation;
    };
    std::optional<Reservation> pendingSeat;
    uint64_t nextAdmission=0;
    const std::shared_ptr<const PublishedBundle> bundle;
    const RoomServices services;
    std::function<void()> unregister;
    std::array<Seat,2> seats;
    std::unique_ptr<const State> state;
    Record log{};
    Clock::time_point deadline=Clock::now()+std::chrono::minutes(5);
    uint64_t timerGeneration=0;
    enum class Lifecycle { Waiting, Playing, Settling, Finished, Closed };
    Lifecycle phase=Lifecycle::Waiting;
    std::string matchId;
    bool bot=false,thinking=false;

    bool live() const {return phase==Lifecycle::Waiting || phase==Lifecycle::Playing;}
    void archive();

    void settle(Events events,const std::string& reason);
    static std::string token();
    void enter(const Link&,const wire::Request&);
    void deny(const Link&,wire::Op,const char*);
    void redeemed(uint64_t,std::optional<EntryTicket>,bool timeout=false);
    void admit(const Link&,wire::Op,EntryTicket);
    void resume(const Link&,const std::string&);
    void submit(const Link&,const wire::Request&);
    void send(int side,const Events& events={},bool welcome=false,const std::string& error="");
    void schedule();
    void timeout();
    void action(int side,Command,const std::string& origin,uint64_t seq=0);
    void fault(const std::string&);
    void close();
};
}
