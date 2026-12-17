#pragma once
#include "battle/model/types.hpp"
#include <span>

namespace ember {
struct Play {
    Id card{};
    bool countered{};
    bool operator==(const Play&) const = default;
};

// Keep each fact once. Plays advance on the owner's turn. Deaths advance on
// either turn, including turns with no new entries. Offsets survive a snapshot.
template<class T> struct History {
    std::vector<T> entries;
    uint32_t previousStart{},currentStart{};

    void advance() {
        previousStart=currentStart;
        currentStart=uint32_t(entries.size());
    }
    bool valid() const {return previousStart<=currentStart && currentStart<=entries.size();}
    std::span<const T> current() const {return std::span<const T>(entries).subspan(currentStart);}
    std::span<const T> previous() const {
        return std::span<const T>(entries).subspan(previousStart,currentStart-previousStart);
    }
    std::span<const T> recent() const {return std::span<const T>(entries).subspan(previousStart);}
    bool operator==(const History&) const = default;
};
}
