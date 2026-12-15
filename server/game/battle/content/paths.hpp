#pragma once
#include <filesystem>

namespace ember {
// A release or a versioned bundle is already a content root. Only a source
// checkout needs the extra directory; never mix files from two roots.
inline std::filesystem::path contentRoot(const std::filesystem::path& base=".") {
    namespace fs = std::filesystem;
    if (!fs::exists(base/"config") && fs::exists(base/"content/config")) return base/"content";
    return base;
}
}
