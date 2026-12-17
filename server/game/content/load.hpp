#pragma once
#include "battle/model/rules.hpp"
#include <filesystem>
#include <memory>

namespace ember {
Roster parseRoster(const std::string& text);
Roster loadRoster(const std::filesystem::path& file);
// Deployment metadata belongs to the content adapter. The engine reads only Bundle.
struct PublishedBundle final: Bundle {
    std::string catalogueVersion, fixedFields;
};
std::shared_ptr<const PublishedBundle> loadBundle(const std::filesystem::path& root);
}
