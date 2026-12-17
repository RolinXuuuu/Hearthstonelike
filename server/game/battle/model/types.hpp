#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace ember {
using Id = int32_t;
using Deck = std::vector<Id>;
constexpr Id leader(int side) { return side + 1; }
constexpr int hpCap = 30, fieldCap = 7, handCap = 10, manaCap = 10;
constexpr int secretCap=5;
enum class Phase : uint8_t { Initializing, Mulligan, TurnStart, Main, TurnEnd, Finished };
enum Flag : int { Guard=1, Shield=2, Hidden=4, Frozen=8, Muted=16, Charge=32, Ephemeral=64,
                  Windfury=128, Reborn=256, LifeSteal=512, SpellPower=1024, Beast=2048,
                  Adjacent=4096, Enraged=8192, Location=16384, Rush=32768, Immune=65536,
                  Poison=131072, Elusive=262144, Chill=524288, Pacifist=1048576, IgnoreGuard=2097152 };
enum class Trait : uint8_t { None, WoundedOne, WoundedFive, WoundedSix, HealthPower, EnemyTurn,
    WeaponTwo, WeaponCharge, AdjacentTwo, TribeWolf, TribeDemon, TribeMurloc, TribeMurlocTwo,
    TribeCharge, AllMurlocs, Team, SpellFive, Cleave, Blacksmith, NoHeal };
enum Tribe : int { Animal=1, Demon=2, Murloc=4 };
}
