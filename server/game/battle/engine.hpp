#pragma once
#include "battle/state/state.hpp"
#include "battle/model/command.hpp"
#include "battle/model/events.hpp"
#include <optional>

namespace ember {
// Stateless boundary. Only the caller owns a match and commits a successful result.
struct Transition {
    State state;
    Events events;
    bool operator==(const Transition&) const = default;
};

void check(const State&, const Bundle&);
[[nodiscard]] State create(const Bundle&, uint64_t seed, const std::array<int,2>& factions, const std::array<Deck,2>& decks);
[[nodiscard]] std::vector<Command> legal(const State&, const Bundle&, int side);
// Only the current command contributes events. Illegal commands return nullopt.
// Rule failures throw without modifying the input or publishing partial results.
[[nodiscard]] std::optional<Transition> step(const State&, const Bundle&, int side, Command);
}
