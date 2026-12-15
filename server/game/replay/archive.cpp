#include "archive.hpp"
#include "app/entropy.hpp"
#include <boost/asio/post.hpp>
#include <spdlog/spdlog.h>

namespace ember {
Archive::Archive(const std::filesystem::path& path):folder(path) {
    std::filesystem::create_directories(folder);
}
void Archive::save(const std::string& code, Record log) {
    auto file=folder/(code+"-"+std::to_string(entropy())+".json");
    boost::asio::post(storage,[log=std::move(log),file] {
        try { log.save(file); }
        catch(const std::exception& e) {spdlog::error("replay: {}",e.what());}
    });
}
}
