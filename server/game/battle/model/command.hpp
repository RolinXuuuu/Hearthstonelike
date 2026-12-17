#pragma once
#include "battle/model/types.hpp"

namespace ember {
enum class Move : int { Keep=1, Play, Attack, Power, End, Choose, Concede, Activate, Trade };
struct Command {
    Move kind{};
    Id source{}, target{}; // hand slot or entity; Keep uses a bit mask
    int request{};
    Id instance{};
    int position{};
    bool operator==(const Command&) const = default;
};
}
