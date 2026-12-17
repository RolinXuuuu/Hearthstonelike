#include "versions.hpp"
#include "content/load.hpp"
#include "content/paths.hpp"
#include <fstream>
#include <spdlog/spdlog.h>

namespace ember {
Versions::Versions(boost::asio::io_context& io, const std::filesystem::path& file)
    :current(loadBundle(contentRoot())), timer(io), pointer(file), loaded(".") {
    spdlog::info("default content {} ({})", snapshot()->hash, loaded.string());
    refresh();
}

void Versions::refresh() {
    std::string line;
    // A missing or partly replaced pointer is not an instruction to roll back.
    std::ifstream input(pointer);
    if(!std::getline(input,line) || line.empty()) line=loaded.string();
    const auto path = std::filesystem::path(line);
    if (path!=loaded) try {
        auto next=loadBundle(contentRoot(path));
        const auto previous=snapshot();
        if(next->roster.version!=previous->roster.version)
            throw std::invalid_argument("ROSTER_MISMATCH: deploy construction changes with the player service and client");
        if(next->catalogueVersion!=previous->catalogueVersion || next->fixedFields!=previous->fixedFields)
            throw std::invalid_argument("CATALOGUE_MISMATCH: deploy edition changes with the desktop");
        spdlog::info("new rooms use {} ({})",next->hash,path.string());
        {
            std::lock_guard lock(gate);
            current.swap(next);
        }
        loaded=path;
    } catch(const std::exception& e) { spdlog::error("content rejected: {}",e.what()); }
    timer.expires_after(std::chrono::seconds(2));
    timer.async_wait([this](auto ec){if(!ec) refresh();});
}
}
