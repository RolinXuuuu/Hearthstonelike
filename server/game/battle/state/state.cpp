#include "battle/core/game.hpp"
#include <algorithm>
#include <sstream>
#include <set>
#include <cereal/archives/portable_binary.hpp>
#include <cereal/types/array.hpp>
#include <cereal/types/string.hpp>
#include <cereal/types/utility.hpp>
#include <cereal/types/variant.hpp>
#include <cereal/types/vector.hpp>
#include <openssl/sha.h>

namespace ember {
std::string snapshot(const State& s) {
    std::ostringstream out(std::ios::binary);
    cereal::PortableBinaryOutputArchive ar(out, cereal::PortableBinaryOutputArchive::Options::LittleEndian());
    ar(s);
    return std::move(out).str();
}
State restore(const std::string& bytes) {
    std::istringstream in(bytes, std::ios::binary);
    cereal::PortableBinaryInputArchive ar(in);
    State s;
    ar(s);
    if (in.peek() != EOF) throw std::runtime_error("trailing snapshot data");
    return s;
}
std::string digest(const std::string& data) {
    unsigned char buf[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(data.data()),data.size(),buf);
    static constexpr char digits[] = "0123456789abcdef";
    std::string result;
    for(auto b:buf) { result += digits[b>>4]; result += digits[b&15]; }
    return result;
}
std::string hash(const State& s) { return digest(snapshot(s)); }
uint32_t State::random(uint32_t bound) {
    if (!bound) throw std::invalid_argument("empty sample");
    pcg32 rng(seed, 17u);
    rng.advance(cursor);
    const auto threshold = uint32_t(-bound) % bound;
    for (;;) {
        const auto value = rng();
        ++cursor;
        if (value >= threshold) return value % bound;
    }
}
const Prompt* State::prompt() const {
    return std::visit([](const auto& p)->const Prompt* {
        if constexpr (std::is_base_of_v<Prompt,std::decay_t<decltype(p)>>) return &p;
        return nullptr;
    },pending);
}
int State::actor() const {
    if (phase==Phase::Mulligan) return players[0].kept ? 1 : 0;
    if (auto p=prompt()) return p->resume.side;
    return active;
}
const Unit* State::find(Id id) const {
    for (auto& p:players) for (auto& u:p.board) if (u.id==id) return &u;
    return nullptr;
}
int State::cost(const Bundle& b,int side,int index) const {
    const auto& p=players.at(side);
    const auto& slot=p.hand.at(index);
    const auto& card=b.cards.at(slot.card);
    const auto& price=p.prices;
    const bool spell=card.kind=="spell" || card.kind=="secret";
    if((spell && price.spellsFree) || (card.kind=="secret" && price.secretFree) || (p.freeDemon && card.isRace("DEMON"))) return 0;
    int n=card.cost;
    if(card.effect=="outcast_price" && (!index || index+1==int(p.hand.size()))) n=1;
    if(card.effect=="hand_price") n-=int(p.hand.size())-1;
    if(card.effect=="health_price") n-=hpCap-p.hp;
    if(card.effect=="corpse_price") n-=price.spent;
    if(card.effect=="weapon_price") n-=weaponPower(side);
    if(card.effect=="board_price") for(const auto& seat:players)
        n-=int(std::ranges::count_if(seat.board,[](auto& u){return !u.absent();}));
    n-=slot.discount;
    int floorDiscount=0;
    if(spell) n+=price.taxNow;
    if(card.kind=="unit" || spell) for(int seat:{side,1-side}) for(const auto& u:players[seat].board) {
        if(u.flags&Muted) continue;
        const auto& aura=b.cards.at(u.card).effect;
        if(card.kind=="unit" && aura=="units_tax") ++n;
        if(seat!=side) continue;
        if(spell && aura=="spell_floor") ++floorDiscount;
        if(card.kind=="unit") {
            if(aura=="units_floor") floorDiscount+=2;
            if(aura=="own_tax") n+=3;
            if(aura=="first_unit" && !price.units) --n;
        }
    }
    // A minimum-cost aura cannot raise a card that was already free.
    if(n>0) n=std::max(1,n-floorDiscount);
    if(spell) n-=price.spell;
    if(card.kind=="weapon") n-=price.weapon;
    if(card.isRace("DEMON")) n-=price.demon;
    if(card.combo) n-=price.combo;
    if(card.outcast) n-=price.outcast;
    return std::max(0,n);
}
int State::flags(int side,const Unit& u) const {
    const auto& p=players[side];
    int f=u.flags;
    if(u.trait==Trait::WoundedOne && u.hp<u.maxHp) f|=Windfury;
    if(u.trait==Trait::WeaponCharge && p.weapon) f|=Charge;
    if((u.tribes&Animal) && std::ranges::any_of(p.board,[](const Unit& a){return a.trait==Trait::TribeCharge;})) f|=Charge;
    if(u.spellBonus) f|=SpellPower;
    return f;
}
bool State::canAct(int side,const Unit& u) const {
    if(u.sleep) return false;
    const int f=flags(side,u);
    if(u.location()) return u.ready;
    if(f&Pacifist) return false;
    if(u.attacks) return u.attacks<2 && (f&Windfury);
    return u.fresh?bool(f&(Charge|Rush)):u.ready;
}
int State::weaponPower(int side) const {
    const auto& p=players[side];
    if(!p.weapon) return 0;
    int attack=p.weaponAttack+(p.weapon==1129222?p.armor:0);
    for(const auto& u:p.board) if(u.trait==Trait::Blacksmith && u.hp<u.maxHp) attack+=2;
    return attack;
}
int State::spellPower(int side) const {
    int n=0;
    for(auto& u:players[side].board) if(!u.absent()) n+=u.spellBonus+(u.trait==Trait::SpellFive?5:int(bool(u.flags&SpellPower)));
    return n;
}
bool State::healable(int side) const {
    return std::ranges::none_of(players.at(1-side).board,[](auto& u){return u.trait==Trait::NoHeal;});
}
int State::power(Id id) const {
    if(id==1 || id==2) {
        const auto& p=players[id-1];
        return p.bonusAttack + (id==leader(active) ? weaponPower(active) : 0);
    }
    for (auto& p:players) {
        auto self=std::ranges::find(p.board,id,&Unit::id);
        if(self==p.board.end()) continue;
        if(self->location()) return 0;
        if(self->trait==Trait::HealthPower) return std::max(0,self->hp);
        int value=self->attack+self->temporary+self->auraLife-self->weaken;
        if(self->hp<self->maxHp) {
            if(self->flags&Enraged) value+=3;
            if(self->trait==Trait::WoundedOne) ++value;
            if(self->trait==Trait::WoundedFive) value+=5;
            if(self->trait==Trait::WoundedSix) value+=6;
        }
        if(self->trait==Trait::EnemyTurn && &players[active]!=&p) value+=2;
        if(self->trait==Trait::WeaponTwo && p.weapon) value+=2;
        if(self->trait==Trait::AllMurlocs)
            for(const auto& seat:players) for(const auto& u:seat.board) if(u.id!=id && (u.tribes&Murloc)) ++value;
        for(auto it=p.board.begin();it!=p.board.end();++it) if(it!=self) {
            value+=it->aura;
            if(it->trait==Trait::Team) ++value;
            if(it->trait==Trait::TribeWolf && (self->tribes&Animal)) ++value;
            if(it->trait==Trait::TribeDemon && (self->tribes&Demon)) ++value;
            if(it->trait==Trait::TribeMurloc && (self->tribes&Murloc)) ++value;
            if(it->trait==Trait::TribeMurlocTwo && (self->tribes&Murloc)) value+=2;
            if(it+1==self || self+1==it) {
                if(it->flags&Adjacent) ++value;
                if(it->trait==Trait::AdjacentTwo) value+=2;
            }
        }
        return std::max(0,value);
    }
    return 0;
}
Deck availableTotems(const Player& p) {
    Deck free;
    for(auto id:basicTotems)
        if(std::ranges::find(p.board,id,&Unit::card)==p.board.end()) free.push_back(id);
    return free;
}
void check(const State& s,const Bundle& b) {
    std::set<Id> ids;
    if (s.content!=b.hash || s.active<0 || s.active>1 || (!s.queue.empty() && !s.prompt()))
        throw std::logic_error("invalid match state");
    for(auto& p:s.players) {
        if (p.board.size()>fieldCap || p.hand.size()>handCap || p.mana<0 || p.mana>manaCap || p.hp>hpCap ||
            p.crystals<0 || p.crystals>manaCap || p.armor<0 || p.corpses<0 || p.durability<0 ||
            p.locked<0 || p.locked>p.crystals || p.overload<0 || p.played<0 ||
            (p.weapon!=0)!=(p.durability>0) || (p.weapon && b.cards.at(p.weapon).kind!="weapon"))
            throw std::logic_error("player invariant");
        for(auto& u:p.board) if (!ids.insert(u.id).second || u.id<3 || u.id>=s.nextId || u.hp<=0 || !b.cards.contains(u.card) ||
            u.location()!=(b.cards.at(u.card).kind=="location") || u.cooldown<0 || u.cooldown>2 || (u.cooldown && u.ready))
            throw std::logic_error("entity invariant step="+std::to_string(s.version)+" turn="+std::to_string(s.turn)+
                " card="+std::to_string(u.card)+" id="+std::to_string(u.id)+" hp="+std::to_string(u.hp)+
                " max="+std::to_string(u.maxHp)+" flags="+std::to_string(u.flags)+" cooldown="+std::to_string(u.cooldown));
        std::set<Id> instances;
        std::set<Id> secrets;
        for(Id id:p.secrets) if(b.cards.at(id).kind!="secret" || !secrets.insert(id).second || secrets.size()>secretCap)
            throw std::logic_error("invalid secret sequence");
        for(const auto& slot:p.hand) if (!b.cards.contains(slot.card) || slot.instance<=0 ||
            slot.instance>=p.nextInstance || !instances.insert(slot.instance).second)
            throw std::logic_error("invalid hand instance");
    }
}
}
