#include "versions.hpp"
#include "battle/content/paths.hpp"
#include <fstream>
#include <spdlog/spdlog.h>

namespace ember {
Versions::Versions(boost::asio::io_context& io, const std::filesystem::path& file)
    :current(Bundle::load(contentRoot())), timer(io), pointer(file), loaded(".") {
    spdlog::info("default content {} ({})", snapshot()->hash, loaded.string());
    refresh();
}

void Versions::refresh() {
    std::string line;
    std::getline(std::ifstream(pointer), line);
    const auto path = std::filesystem::path(line.empty()?".":line);
    if (path!=loaded) try {
        auto next=Bundle::load(contentRoot(path));
        spdlog::info("new rooms use {} ({})",next->hash,path.string());
        current.store(std::move(next));
        loaded=path;
    } catch(const std::exception& e) { spdlog::error("content rejected: {}",e.what()); }
    timer.expires_after(std::chrono::seconds(2));
    timer.async_wait([this](auto ec){if(!ec) refresh();});
}
}
