#pragma once
#include "battle/model/actions.hpp"

namespace ember {
// Domain vocabulary. Transport numbers and visibility policy live in projection.
enum class EventKind : uint8_t {
    Play, Cast, Attack, Counter, Secret, Reveal,
    Activate, Trade, Summon, Build, Awaken, Transform,
    Control, Return, Collapse, Death, Equip, Unequip,
    Hero, NewPower, Block, Damage, Heal, Armor,
    Aura, StatusAdd, StatusRemove, PowerDelta, LifeDelta, LifeCost,
    HandBuff, Corpses, Draw, Burn, Discard, Copy,
    Generate, Turn,
    Count
};
struct Event {
    EventKind type;
    Id source{}, target{};
    int value{};
    Cause cause{};
    int batch{};
    bool operator==(const Event&) const = default;
};
using Events = std::vector<Event>;
}
