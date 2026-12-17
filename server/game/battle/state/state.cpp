#include "battle/engine.hpp"
#include <algorithm>
#include <bit>
#include <set>
#include <stdexcept>
#include <type_traits>

namespace ember {
uint32_t State::random(uint32_t bound) {
    if (!bound) throw std::invalid_argument("empty sample");

    // PCG-XSH-RR 64/32, stream 17. Seek to the saved draw index by
    // squaring the affine step x -> a*x+b in unsigned arithmetic mod 2^64.
    constexpr uint64_t multiplier = 6364136223846793005ULL;
    constexpr uint64_t increment = 2 * 17 + 1;
    uint64_t x = (seed + increment) * multiplier + increment;
    uint64_t a = multiplier, b = increment;
    for (auto offset = cursor; offset; offset >>= 1) {
        if (offset & 1) x = a * x + b;
        b *= a + 1;
        a *= a;
    }
    // Reject the incomplete residue range. Every draw consumes a position.
    const auto threshold = uint32_t(-bound) % bound;
    for (;;) {
        const auto bits = uint32_t(((x >> 18) ^ x) >> 27);
        const auto value = std::rotr(bits, int(x >> 59));
        ++cursor;
        if (value >= threshold) return value % bound;
        x = x * multiplier + increment;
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
int State::weaponPower(const Bundle& b,int side) const {
    const auto& p=players[side];
    if(!p.weapon) return 0;
    int attack=p.weaponAttack+(b.effect(p.weapon)=="armor_blade"?p.armor:0);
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
int State::power(const Bundle& b,Id id) const {
    if(id==1 || id==2) {
        const auto& p=players[id-1];
        return p.bonusAttack + (id==leader(active) ? weaponPower(b,active) : 0);
    }
    for (auto& p:players) {
        auto self=std::ranges::find(p.board,id,&Unit::id);
        if(self==p.board.end()) continue;
        if(self->location()) return 0;
        if(self->trait==Trait::HealthPower) return std::max(0,self->hp);
        int value=self->attack+self->mods.sum(UnitMod::Attack)+self->auraLife;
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
            value+=it->attackAura();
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
Deck Player::availableTotems(const Card& power) const {
    Deck free;
    for(auto id:power.summons)
        if(std::ranges::find(board,id,&Unit::card)==board.end()) free.push_back(id);
    return free;
}
void check(const State& s,const Bundle& b) {
    std::set<Id> ids;
    if (s.content!=b.hash || s.active<0 || s.active>1 || (!s.queue.empty() && !s.prompt()))
        throw std::logic_error("invalid match state");
    for(auto& p:s.players) {
        if (p.board.size()>fieldCap || p.hand.size()>handCap || p.mana<0 || p.mana>manaCap || p.hp>hpCap ||
            p.crystals<0 || p.crystals>manaCap || p.armor<0 || p.corpses<0 || p.durability<0 ||
            p.locked<0 || p.locked>p.crystals || p.overload<0 || !p.plays.valid() || !p.grave.valid() ||
            (p.weapon!=0)!=(p.durability>0) || (p.weapon && b.cards.at(p.weapon).kind!="weapon"))
            throw std::logic_error("player invariant");
        for(auto& u:p.board) if (!ids.insert(u.id).second || u.id<3 || u.id>=s.nextId || u.hp<=0 || !b.cards.contains(u.card) ||
            u.location()!=(b.cards.at(u.card).kind=="location") || u.cooldown<0 || u.cooldown>2 || (u.cooldown && u.ready))
            throw std::logic_error("entity invariant step="+std::to_string(s.version)+" turn="+std::to_string(s.turn)+
                " card="+std::to_string(u.card)+" id="+std::to_string(u.id)+" hp="+std::to_string(u.hp)+
                " max="+std::to_string(u.maxHp)+" flags="+std::to_string(u.flags)+" cooldown="+std::to_string(u.cooldown));
        const auto valid=[&](const auto& m){
            return m.valid() && (!m.by.card || b.cards.contains(m.by.card)) &&
                (!m.value.card || b.cards.contains(m.value.card));
        };
        if(!std::ranges::all_of(p.mods.entries,valid)) throw std::logic_error("invalid player modifier");
        for(const auto& u:p.board) if(!std::ranges::all_of(u.mods.entries,valid))
            throw std::logic_error("invalid unit modifier");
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
