#pragma once
#include "network/service.hpp"
#include "ai/worker.hpp"
#include "replay/archive.hpp"
#include <chrono>
#include <functional>
#include <optional>

namespace ember {
class Room : public std::enable_shared_from_this<Room> {
public:
    const std::string code;
    Room(net::io_context&,std::string,std::shared_ptr<const Bundle>,const Options&,
         Metrics&,ai::Worker&,Archive&,std::function<void()>);
    void receive(Link,wire::Request);
    void lost(Link);

private:
    using Clock=std::chrono::steady_clock;
    struct Seat {
        std::weak_ptr<Peer> link;
        std::string token;
        uint64_t seq=0;
        Clock::time_point expires=Clock::time_point::max();
    };
    net::strand<net::io_context::executor_type> strand;
    net::steady_timer timer;
    const std::shared_ptr<const Bundle> bundle;
    const std::chrono::seconds turnTime,grace;
    Metrics& stats;
    ai::Worker& bots;
    Archive& archive;
    std::function<void()> unregister;
    std::array<Seat,2> seats;
    std::optional<State> state;
    Record log{};
    Clock::time_point deadline=Clock::now()+std::chrono::minutes(5);
    uint64_t timerGeneration=0;
    bool bot=false,closed=false,thinking=false;

    void enter(const Link&,const wire::Request&);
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
