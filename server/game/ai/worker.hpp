#pragma once
#include "ai/search.hpp"
#include "metrics/metrics.hpp"
#include <utility>
#include <boost/asio.hpp>
#include <functional>

namespace ember::ai {
class Worker {
    boost::asio::thread_pool pool;
    const Weights weights;
    Metrics& metrics;
public:
    Worker(int threads, Metrics&);
    using Completion=std::function<void(int,Command,std::string)>;
    void submit(Observation, std::shared_ptr<const Bundle>, boost::asio::any_io_executor, Completion);
    void shutdown() { pool.stop(); pool.join(); }
};
}
