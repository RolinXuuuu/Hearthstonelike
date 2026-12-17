#pragma once
#include "battle/model/types.hpp"
#include <variant>
#include <string>
#include <utility>

namespace ember {
struct Skill {
    int side{};
    Id card{}, source{}, target{};
    int step{}, answer{}, carry{};
    bool edge{};
    Id right{};
    Deck picked;
    bool operator==(const Skill&) const = default;
};
struct Prompt {
    int id{};
    Skill resume;
    std::vector<int> options;
    std::vector<std::string> labels;
    bool operator==(const Prompt&) const = default;
};
struct MulliganRequest {
    bool operator==(const MulliganRequest&) const = default;
};
struct ChooseCard : Prompt {};
struct ChooseTarget : Prompt {};
struct ChooseOption : Prompt {};
using Pending = std::variant<std::monostate,MulliganRequest,ChooseCard,ChooseTarget,ChooseOption>;
enum class OnHit { None, DrawOnKill, DrawOnSurvival, CopyOnKill };
struct Damage {
    std::vector<std::pair<Id,int>> hits;
    Id drain{}, counterDrain{-1}; // Only combat has a counterattack (second hit).
    Id harvest{};
    OnHit outcome{};
    int owner{};
    int strikeFlags{},counterFlags{};
    Id attacker{},weapon{};
    bool operator==(const Damage&) const = default;
};
struct Heal { Id target; int n; bool operator==(const Heal&) const = default; };
enum class Pool { Enemies, FoeUnits, Others, Injured, InjuredDamage };
struct Pulse {
    int side; Pool pool; int amount; Id exclude{}, drain{};
    bool operator==(const Pulse&) const = default;
};
struct Draw { int side; int discount{}; bool operator==(const Draw&) const = default; };
enum class PileOp { CopyDeck, Mill, Tutor, Recruit, PullHand, CopyBoard, Generate, Reforge, DestroyMinions };
struct PileChange {
    int side; PileOp op; std::string filter; int count{1};
    bool operator==(const PileChange&) const = default;
};
struct Summon {
    int side; Id card, target; bool enter;
    int position{-1}; bool reborn{};
    bool edge{};
    int attack{}, health{};
    Id right{};
    Id copy{};
    bool rescue{},frozen{};
    int inherited{},extraFlags{};
    bool duplicate{};
    bool operator==(const Summon&) const = default;
};
struct Modify { Id target; int attack, life; bool operator==(const Modify&) const = default; };
struct Status { Id target; int flag; bool operator==(const Status&) const = default; };
struct Aura { Id source; int attack; bool operator==(const Aura&) const = default; };
struct Transform { Id target, card; bool operator==(const Transform&) const = default; };
struct AddCard { int side; Id card; bool operator==(const AddCard&) const = default; };
struct Ask { Pending request; bool operator==(const Ask&) const = default; };
struct Advance { Phase phase; bool operator==(const Advance&) const = default; };
enum class Resource { Armor, Attack, Equip, Mana, Corpses, Growth, SpellDiscount, DemonDiscount, WeaponDiscount,
                      ComboDiscount, SecretFree, SpellsFree, SpellTax };
struct Gain { int side; Resource type; int n; bool operator==(const Gain&) const = default; };
struct Expire { int side; bool operator==(const Expire&) const = default; };
enum class ZoneOp { Bounce, CopyHand, Discard, HandBuff, Steal, Destroy, DestroyRandom, DestroyAll,
                    SetAttack, SetHealth, SwapStats, DestroyUnits, Cull, Brawl, DiscardAll,
                    Temporary, Conceal, Doom, Legacy, Borrow, LastStand, Expose };
struct ZoneChange {
    int side; ZoneOp op; Id target{}; int amount{};
    bool operator==(const ZoneChange&) const = default;
};
struct Mechanic { Skill skill; bool operator==(const Mechanic&) const = default; };
enum class Timing { PlayedUnit, PlayedSpell, Third, Death, Retaliation, TradeIn };
struct Reaction { Timing timing; int side; Id subject; bool operator==(const Reaction&) const = default; };
enum class AttackMode : uint8_t { Normal, Forced, Duel };
struct Combat { int side; Id source,target; AttackMode mode{}; bool operator==(const Combat&) const = default; };
struct FreePlay { int side; Id card; bool operator==(const FreePlay&) const = default; };
using Action = std::variant<Damage,Heal,Draw,Summon,Modify,Status,Aura,Transform,AddCard,Ask,Skill,Advance,Gain,Expire,ZoneChange,Pulse,PileChange,Mechanic,Reaction,Combat,FreePlay>;
// A pending choice may suspend siblings. Their animation context must survive restoration.
struct Cause { Id card{}, origin{}; int id{}, controller{-1}; bool operator==(const Cause&) const = default; };
struct Frame { Action action; int depth; Cause cause{}; bool operator==(const Frame&) const = default; };
}
