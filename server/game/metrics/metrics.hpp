#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <string>

namespace ember {
struct Metrics {
    std::atomic<uint64_t> rejected{}, ai_nodes{}, ai_us{}, ai_pending{}, faults{}, active{}, training{};
    std::atomic<uint64_t> pendingResults{}, oldestResultSeconds{}, deliveryFailures{}, recoveredSeats{}, quarantinedResults{}, archiveFailures{};
    void recordAction(uint64_t microseconds);
    std::string render() const;
private:
    static constexpr std::array<uint64_t,8> bounds{100,250,500,1000,2000,5000,10000,20000};
    std::array<std::atomic<uint64_t>,bounds.size()+1> latency{};
    std::atomic<uint64_t> accepted{}, action_us{};
};
}
