#include "archive.hpp"
#include <boost/asio/post.hpp>
#include <spdlog/spdlog.h>

namespace ember {
Archive::Archive(const std::filesystem::path& path,Metrics& metrics):folder(path),stats(metrics) {
    std::filesystem::create_directories(folder);
}
void Archive::save(const std::string& code, Record log) {
    auto file=folder/(code+"-"+log.matchId+".json");
    boost::asio::post(storage,[this,log=std::move(log),file] {
        try { log.save(file); }
        catch(const std::exception& e) {++stats.archiveFailures; spdlog::error("replay {}: {}",log.matchId,e.what());}
    });
}
}
