#pragma once
#include "battle/state/state.hpp"
#include "battle/model/events.hpp"

namespace ember {
// One visitor per action, discarded after its children and event cause are
// committed to the working copy. No catch-all overload for new action types.
struct ActionResolver {
    State& s;
    const Bundle& b;
    Events& ev;
    int depth;
    Cause cause;
    std::vector<Action> children;

    void operator()(const FreePlay&);
    void operator()(const Combat&);
    void operator()(const Damage&);
    void operator()(const Pulse&);
    void operator()(const Heal&);
    void operator()(const Advance&);
    void operator()(const Expire&);
    void operator()(const Gain&);
    void operator()(const Draw&);
    void operator()(const PileChange&);
    void operator()(const AddCard&);
    void operator()(const Summon&);
    void operator()(const Modify&);
    void operator()(const Status&);
    void operator()(const Aura&);
    void operator()(const Transform&);
    void operator()(const Reaction&);
    void operator()(const ZoneChange&);
    void operator()(const Ask&);
    void operator()(const Skill&);
    void operator()(const Mechanic&);
};
}
