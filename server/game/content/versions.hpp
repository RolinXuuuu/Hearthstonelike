#pragma once
#include "content/load.hpp"
#include <filesystem>
#include <memory>
#include <utility>
#include <boost/asio.hpp>
#include <mutex>

namespace ember {
// New rooms take one snapshot. Existing rooms keep their immutable bundle.
class Versions {
    mutable std::mutex gate;
    std::shared_ptr<const PublishedBundle> current;
    boost::asio::steady_timer timer;
    std::filesystem::path pointer, loaded;
    void refresh();
public:
    Versions(boost::asio::io_context&, const std::filesystem::path&);
    std::shared_ptr<const PublishedBundle> snapshot() const {
        std::lock_guard lock(gate);
        return current;
    }
};
}
