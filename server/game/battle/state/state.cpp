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
int State::power(Id id) const {
    if(id==1 || id==2) {
        const auto& p=players[id-1];
        return p.bonusAttack + (id==leader(active) ? p.weaponAttack : 0);
    }
    for (auto& p:players) {
        auto self=std::ranges::find(p.board,id,&Unit::id);
        if(self==p.board.end()) continue;
        if(self->location()) return 0;
        int value=self->attack+self->temporary;
        if((self->flags&Enraged) && self->hp<self->maxHp) value+=3;
        for(auto it=p.board.begin();it!=p.board.end();++it) if(it!=self) {
            value+=it->aura;
            if((it->flags&Adjacent) && (it+1==self || self+1==it)) ++value;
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
            throw std::logic_error("entity invariant");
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
