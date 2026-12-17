#pragma once
#include "battle/model/actions.hpp"
#include "battle/model/player.hpp"

namespace ember {
struct CardPrice {
    int amount{};
    bool life{};
    bool affordable(const Player& p) const {return life?amount<p.hp:amount<=p.mana;}
    bool operator==(const CardPrice&) const = default;
};
struct State {
    std::string content;
    Phase phase{Phase::Initializing};
    int active{}, turn{}, version{}, winner{-1}; // -1 ongoing, 2 draw
    std::array<Player,2> players;
    std::vector<Frame> queue;
    Pending pending;
    uint64_t seed{}, cursor{};
    int nextId{3}, nextRequest{1}, steps{}, births{};
    bool fastMatch{};
    bool fastTurn(const Bundle& b) const {return fastMatch || players[0].has(b,"short_turn") || players[1].has(b,"short_turn");}
    bool operator==(const State&) const = default;
    uint32_t random(uint32_t bound);
    const Prompt* prompt() const;
    int actor() const;
    const Unit* find(Id id) const;
    int power(const Bundle&,Id id) const;
    int flags(int side,const Unit&) const;
    bool canAct(int side,const Unit&) const;
    int weaponPower(const Bundle&,int side) const;
    int spellPower(int side) const;
    [[nodiscard]] CardPrice price(const Bundle&,int side,int slot) const;
    bool healable(int side) const;
};
}
