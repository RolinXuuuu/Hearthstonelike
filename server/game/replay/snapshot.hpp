#pragma once
#include "battle/state/state.hpp"
#include "battle/model/events.hpp"

namespace ember {
inline constexpr uint32_t snapshotFormat=4;
std::string snapshot(const State&);
State restore(const std::string& bytes);
std::string hash(const State&);
std::string eventHash(const Events&);
}
