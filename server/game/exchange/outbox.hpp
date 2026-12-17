#pragma once
#include "metrics/metrics.hpp"
#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <boost/asio/steady_timer.hpp>
#include <boost/asio/thread_pool.hpp>

namespace ember {
// Owned by one writer executor. Until local publication a room waits; afterwards
// the payload survives the room, process restarts and player-service downtime.
class Outbox final {
    struct Delivery {
        std::string bytes;
        int64_t finished;
        std::function<void()> onStored;
        bool sending=false;
        int failures=0;
        std::chrono::steady_clock::time_point retry{};
    };
    const std::filesystem::path local, exchange;
    Metrics& stats;
    std::map<std::string,Delivery> pending;
    boost::asio::thread_pool writer{1}, sender{1};
    boost::asio::steady_timer timer{writer};
    bool stopping=false, recovered=false, joined=false;
    void recover();
    enum class Status {Pending,Confirmed,Rejected,Retry};
    void advance(const std::string&,Delivery&);
    Status deliver(const std::string&,const std::string&) const;
    void tick();
public:
    Outbox(std::filesystem::path spool,std::filesystem::path shared,Metrics&);
    ~Outbox();
    void enqueue(std::string id,std::string data,int64_t finished,std::function<void()> onStored);
    void shutdown();
};
}
