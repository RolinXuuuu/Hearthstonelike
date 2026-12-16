#pragma once
#include "battle/content/roster.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>
#include <pcg_random.hpp>

namespace ember {
using Id = int32_t;
using Deck = std::vector<Id>;
constexpr Id leader(int side) { return side + 1; }
constexpr int hpCap = 30, fieldCap = 7, handCap = 10, manaCap = 10;
constexpr Id bonusMana = 9008;
constexpr int secretCap=5;
constexpr std::array<Id,4> basicTotems{9003,9004,9005,9006};
enum class Phase : uint8_t { Initializing, Mulligan, TurnStart, Main, TurnEnd, Finished };
enum class Move : int { Keep=1, Play, Attack, Power, End, Choose, Concede, Activate, Trade };
enum Flag : int { Guard=1, Shield=2, Hidden=4, Frozen=8, Muted=16, Charge=32, Ephemeral=64,
                  Windfury=128, Reborn=256, LifeSteal=512, SpellPower=1024, Beast=2048,
                  Adjacent=4096, Enraged=8192, Location=16384, Rush=32768, Immune=65536,
                  Poison=131072, Elusive=262144, Chill=524288, Pacifist=1048576, IgnoreGuard=2097152 };
enum class Trait : uint8_t { None, WoundedOne, WoundedFive, WoundedSix, HealthPower, EnemyTurn,
    WeaponTwo, WeaponCharge, AdjacentTwo, TribeWolf, TribeDemon, TribeMurloc, TribeMurlocTwo,
    TribeCharge, AllMurlocs, Team, SpellFive, Cleave, Blacksmith, NoHeal };
enum Tribe : int { Animal=1, Demon=2, Murloc=4 };
struct Command {
    Move kind{};
    Id source{}, target{}; // hand slot or entity; Keep uses a bit mask
    int request{};
    Id instance{};
    int position{};
    bool operator==(const Command&) const = default;
};
struct Card {
    Id id{};
    std::string name, kind, text, trigger, script, target, art;
    int faction{}, cost{}, attack{}, health{}, value{}, count{};
    std::string effect;
    int flags{}, overload{};
    std::vector<std::string> races;
    std::string school, rarity;
    bool combo{};
    bool outcast{},tradeable{},battlecry{},spendsCorpses{};
    Deck offers;
    Trait trait{};
    int tribes{};
    bool isRace(const std::string& name) const {
        for(const auto& race:races) if(race==name || race=="ALL") return true;
        return false;
    }
};
struct Bundle {
    std::map<Id,Card> cards;
    std::map<std::string,std::string> scripts;
    std::string hash;
    Roster roster;
    std::set<Id> core;
    const Card& power(int hero) const {return cards.at(roster.heroes.at(hero).power);}
    std::array<Deck,2> presets(int left,int right) const {
        return {roster.heroes.at(left).deck,roster.heroes.at(right).deck};
    }
    static std::shared_ptr<const Bundle> load(const std::filesystem::path& root);
    bool valid(int faction, const Deck& deck) const;
};
// All persistent fields are archived in definition order, never by object layout.
#define FIELDS(...) template<class Archive> void serialize(Archive& ar) { ar(__VA_ARGS__); }
struct Unit {
    Id id{}, card{};
    int attack{}, hp{}, maxHp{}, flags{}, aura{};
    bool ready{};
    int attacks{}, cooldown{};
    bool fresh{};
    int temporary{}, concealUntil{}, doomedAt{}, returnTo{};
    Deck legacies;
    Trait trait{};
    int tribes{},spellBonus{};
    int inherited{},equalCost{};
    Id captive{};
    int auraLife{},sleep{},weaken{},weakenUntil{};
    std::array<int,2> wisdom{};
    bool absent() const {return location() || sleep;}
    bool location() const { return flags&Location; }
    FIELDS(id,card,attack,hp,maxHp,flags,aura,ready,attacks,cooldown,fresh,temporary,concealUntil,doomedAt,returnTo,legacies,trait,tribes,spellBonus,inherited,equalCost,captive,auraLife,sleep,weaken,weakenUntil,wisdom)
};
struct HandCard {
    Id card{}, instance{};
    int discount{}, attack{}, health{};
    int cost(const Card& base) const { return base.cost>discount ? base.cost-discount : 0; }
    bool temporary{},shadow{};
    int inherited{},flags{};
    bool blood{};
    FIELDS(card,instance,discount,attack,health,temporary,shadow,inherited,flags,blood)
};
struct Prices {
    int units{},spell{},demon{},weapon{},combo{},spent{},taxNow{},taxNext{};
    bool secretFree{},spellsFree{};
    int outcast{};
    FIELDS(units,spell,demon,weapon,combo,spent,taxNow,taxNext,secretFree,spellsFree,outcast)
};
struct Player {
    int faction{}, hp{hpCap}, mana{}, crystals{}, fatigue{};
    bool kept{}, usedPower{};
    Deck deck;
    std::vector<HandCard> hand;
    Id nextInstance{1};
    HandCard fresh(Id id) {return {id,nextInstance++};}
    std::vector<Unit> board;
    Id relic{};
    Deck secrets;
    int armor{}, bonusAttack{}, durability{}, weaponAttack{}, corpses{};
    Id weapon{};
    bool attacked{}, frozen{};
    int played{}, overload{}, locked{};
    bool lastStand{};
    Prices prices;
    int swings{},powerTax{};
    Id heroCard{},powerOverride{};
    Deck soulbound;
    bool immune{};
    int undeadTurn{-10};
    Id lastPlayed{};
    Deck previousSpells,spells,returns,grave,fallen;
    int inheritance{},endBurn{},recruits{};
    bool healed{},heroHealed{},freeDemon{};
    Deck inserted;
    Deck crusades;
    bool signature{},beastTurn{},beastLast{};
    Id lastDraw{};
    bool invulnerable() const {return immune || has(1126887);}
    bool paysLife(const HandCard& h) const {return h.blood || (h.card==1117395 && heroHealed);}
    void insert(int index,Id id,bool generated=true);
    bool remove(int index);
    void gainCorpses(int n);
    bool has(Id card) const {
        for(auto& u:board) if(u.card==card && !(u.flags&Muted) && u.hp>0) return true;
        return false;
    }
    const Card& power(const Bundle& b) const {return powerOverride?b.cards.at(powerOverride):b.power(faction);}
    int powerCost(const Bundle& b) const {return power(b).cost+powerTax;}
    FIELDS(faction,hp,mana,crystals,fatigue,kept,usedPower,deck,hand,nextInstance,board,relic,secrets,
           armor,bonusAttack,durability,weaponAttack,corpses,weapon,attacked,frozen,played,overload,locked,lastStand,prices,
           swings,powerTax,heroCard,powerOverride,soulbound,immune,undeadTurn,lastPlayed,previousSpells,spells,returns,grave,fallen,
           inheritance,endBurn,recruits,healed,heroHealed,freeDemon,inserted,crusades,signature,beastTurn,beastLast,lastDraw)
};
struct Skill {
    int side{};
    Id card{}, source{}, target{};
    int step{}, answer{}, carry{};
    bool edge{};
    Id right{};
    Deck picked;
    FIELDS(side,card,source,target,step,answer,carry,edge,right,picked)
};
struct Prompt {
    int id{};
    Skill resume;
    std::vector<int> options;
    std::vector<std::string> labels;
    FIELDS(id,resume,options,labels)
};
struct MulliganRequest { template<class A> void serialize(A&) {} };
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
    FIELDS(hits,drain,counterDrain,harvest,outcome,owner,strikeFlags,counterFlags,attacker,weapon)
};
struct Heal { Id target; int n; FIELDS(target,n) };
enum class Pool { Enemies, FoeUnits, Others, Injured, InjuredDamage };
struct Pulse {
    int side; Pool pool; int amount; Id exclude{}, drain{};
    FIELDS(side,pool,amount,exclude,drain)
};
struct Draw { int side; int discount{}; FIELDS(side,discount) };
enum class PileOp { CopyDeck, Mill, Tutor, Recruit, PullHand, CopyBoard, Generate, Reforge, DestroyMinions };
struct PileChange {
    int side; PileOp op; std::string filter; int count{1};
    FIELDS(side,op,filter,count)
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
    FIELDS(side,card,target,enter,position,reborn,edge,attack,health,right,copy,rescue,frozen,inherited,extraFlags,duplicate)
};
struct Modify { Id target; int attack, life; FIELDS(target,attack,life) };
struct Status { Id target; int flag; FIELDS(target,flag) };
struct Aura { Id source; int attack; FIELDS(source,attack) };
struct Transform { Id target, card; FIELDS(target,card) };
struct AddCard { int side; Id card; FIELDS(side,card) };
struct Ask { Pending request; FIELDS(request) };
struct Advance { Phase phase; FIELDS(phase) };
enum class Resource { Armor, Attack, Equip, Mana, Corpses, Growth, SpellDiscount, DemonDiscount, WeaponDiscount,
                      ComboDiscount, SecretFree, SpellsFree, SpellTax };
struct Gain { int side; Resource type; int n; FIELDS(side,type,n) };
struct Expire { int side; FIELDS(side) };
enum class ZoneOp { Bounce, CopyHand, Discard, HandBuff, Steal, Destroy, DestroyRandom, DestroyAll,
                    SetAttack, SetHealth, SwapStats, DestroyUnits, Cull, Brawl, DiscardAll,
                    Temporary, Conceal, Doom, Legacy, Borrow, LastStand, Expose };
struct ZoneChange {
    int side; ZoneOp op; Id target{}; int amount{};
    FIELDS(side,op,target,amount)
};
struct Mechanic { Skill skill; FIELDS(skill) };
enum class Timing { PlayedUnit, PlayedSpell, Third, Death, Retaliation, TradeIn };
struct Reaction { Timing timing; int side; Id subject; FIELDS(timing,side,subject) };
enum class AttackMode : uint8_t { Normal, Forced, Duel };
struct Combat { int side; Id source,target; AttackMode mode{}; FIELDS(side,source,target,mode) };
struct FreePlay { int side; Id card; FIELDS(side,card) };
using Action = std::variant<Damage,Heal,Draw,Summon,Modify,Status,Aura,Transform,AddCard,Ask,Skill,Advance,Gain,Expire,ZoneChange,Pulse,PileChange,Mechanic,Reaction,Combat,FreePlay>;
// Presentation context travels with children, never in snapshots or rule hashes.
struct Cause { Id card{}, origin{}; int id{}; };
struct Frame { Action action; int depth; Cause cause{}; FIELDS(action,depth) };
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
    bool fastTurn() const {return fastMatch || players[0].has(1000411) || players[1].has(1000411);}
    FIELDS(content,phase,active,turn,version,winner,players,queue,pending,seed,cursor,nextId,nextRequest,steps,births,fastMatch)
    uint32_t random(uint32_t bound);
    const Prompt* prompt() const;
    int actor() const;
    const Unit* find(Id id) const;
    int power(Id id) const;
    int flags(int side,const Unit&) const;
    bool canAct(int side,const Unit&) const;
    int weaponPower(int side) const;
    int spellPower(int side) const;
    int cost(const Bundle&,int side,int slot) const;
    bool healable(int side) const;
};
#undef FIELDS
struct Event { std::string type; Id source{}, target{}; int value{}; Cause cause{}; int batch{}; };
using Events = std::vector<Event>;
std::string snapshot(const State&);
State restore(const std::string& bytes);
std::string digest(const std::string& data);
std::string hash(const State&);
void check(const State&, const Bundle&);
Deck availableTotems(const Player&);
State create(const Bundle&, uint64_t seed, const std::array<int,2>& factions, const std::array<Deck,2>& decks);
std::vector<Command> legal(const State&, const Bundle&, int side);
// Invalid input has no effect. A script failure discards the working copy and throws.
bool apply(State&, const Bundle&, int side, Command, Events* events = nullptr);
void resolve(State&, const Bundle&, Events&);
void changeZone(State&,const Bundle&,const ZoneChange&,Events&);
void changePile(State&,const Bundle&,const PileChange&,Events&,std::vector<Action>&);
void notify(const State&,const Bundle&,std::vector<Action>&,const std::string& window,int owner,Id subject,Id card=0);
void expireEffects(State&,Events&,bool start);
void cast(State&, const Bundle&, Skill, std::vector<Action>&);
void validate_scripts(const Bundle&);
void breakWeapon(State&,int,Events&,std::vector<Action>&);
bool expose(State&,int,Id,Id,Events&);
bool intercept(State&,const Bundle&,int,Command&,Events&);
void react(State&,const Bundle&,Reaction,Events&,std::vector<Action>&);
void useMechanic(State&,const Bundle&,Skill,Events&,std::vector<Action>&);
void discover(State&,const Bundle&,Skill,std::vector<Action>&);
void chooseEffect(State&,const Bundle&,Skill,std::vector<Action>&);
void resolveLegacy(State&,const Bundle&,Skill,Events&,std::vector<Action>&);
Id randomUnit(State&,const Bundle&,int cost,const std::string& filter={});
void onDraw(State&,const Bundle&,int,std::vector<Action>&);
void refreshAuras(State&,const Bundle&);
void shieldLost(State&,const Bundle&,Id);
void strike(State&,const Bundle&,Combat,Events&,std::vector<Action>&);
void afterStrike(State&,const Damage&,std::vector<Action>&);
void special(State&,const Bundle&,Skill,Events&,std::vector<Action>&);
}
