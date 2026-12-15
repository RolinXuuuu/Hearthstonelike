#pragma once
#include "battle/core/game.hpp"
#include <utility>
#include <boost/asio.hpp>
#include <atomic>

namespace ember {
// New rooms take one snapshot. Existing rooms keep their immutable bundle.
class Versions {
    std::atomic<std::shared_ptr<const Bundle>> current;
    boost::asio::steady_timer timer;
    std::filesystem::path pointer, loaded;
    void refresh();
public:
    Versions(boost::asio::io_context&, const std::filesystem::path&);
    std::shared_ptr<const Bundle> snapshot() const { return current.load(); }
};
}
