#pragma once
#include "replay/record.hpp"
#include <utility>
#include <boost/asio/thread_pool.hpp>

namespace ember {
class Archive {
    std::filesystem::path folder;
    boost::asio::thread_pool storage{1};
public:
    explicit Archive(const std::filesystem::path& path);
    void save(const std::string& code, Record log);
    void shutdown() { storage.join(); }
};
}
