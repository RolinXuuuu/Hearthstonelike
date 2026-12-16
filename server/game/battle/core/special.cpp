#include "battle/core/game.hpp"
#include <algorithm>
#include <set>

namespace ember {
void special(State& s,const Bundle& b,Skill k,Events& ev,std::vector<Action>& out) {
    const auto& e=b.cards.at(k.card).effect;
    auto& p=s.players[k.side];
    auto& foe=s.players[1-k.side];
    auto self=std::ranges::find(p.board,k.source,&Unit::id);
    auto pick=[&](const auto& pool){return pool[s.random(uint32_t(pool.size()))];};
    if(e=="holy_wrath") {
        if(p.lastDraw) out.emplace_back(Damage{{{k.target,b.cards.at(p.lastDraw).cost+s.spellPower(k.side)}}});
    } else if(e=="faceless") {
        auto u=s.find(k.target);
        if(self==p.board.end() || !u || u->absent()) return;
        *self=*u; self->id=k.source; self->fresh=true; self->attacks=self->returnTo=0;
        self->ready=bool(self->flags&(Charge|Rush));
        ev.push_back({"transform",0,k.source,self->card});
    } else if(e=="devour") {
        if(self==p.board.end()) return;
        int attack=0,life=0;
        for(auto& u:p.board) if(!u.absent() && std::abs(&u-&*self)==1) {
            attack+=s.power(u.id); life+=u.hp;
        }
        self->attack+=attack; self->maxHp+=life; self->hp+=life;
        for(auto& u:p.board) if(!u.absent() && std::abs(&u-&*self)==1) u.hp=0;
    } else if(e=="swap_bot" || e=="demon_pair") {
        const bool swap=e=="swap_bot";
        if(swap && self==p.board.end()) return;
        Deck pool;
        for(int i=0;i<int(p.hand.size());++i) {
            const auto& c=b.cards.at(p.hand[i].card);
            if(c.kind=="unit" && (swap || c.isRace("DEMON"))) pool.push_back(i);
        }
        if(!pool.empty() && (swap || p.board.size()<fieldCap)) {
            int i=pick(pool); auto slot=p.hand[i];
            Summon unit{k.side,slot.card,0,false,-1,false,false,slot.attack,slot.health};
            unit.extraFlags=slot.flags; unit.inherited=slot.inherited;
            if(swap) {
                unit.position=int(self-p.board.begin()); p.hand[i]=p.fresh(k.card);
                ev.push_back({"return",leader(k.side),k.source,k.card}); p.board.erase(self);
            } else p.hand.erase(p.hand.begin()+i);
            out.emplace_back(unit);
        }
        if(!swap) out.emplace_back(PileChange{k.side,PileOp::Recruit,"race:DEMON"});
    } else if(e=="signature") {
        if(p.signature) return;
        p.signature=true; p.hand.clear();
        static const std::array<Deck,4> hands{{
            {1111365,1111365,1069501,1069501,1069500,1000192},
            {1069521,1069521,1069522,1000306,1000391,1102745},
            {1001093,1076297,1076297,1069691,1130721},
            {1001171,1069625,1069625,1069551,1069629,1000352}}};
        for(Id id:pick(hands)) p.hand.push_back(p.fresh(id));
    } else if(e=="pack") {
        Deck pool,rare;
        for(auto& [id,rule]:b.roster.cards) {
            const auto& c=b.cards.at(id);
            if(id==k.card || c.script=="pending" || !b.core.contains(id)) continue;
            pool.push_back(id);
            if(c.rarity=="RARE" || c.rarity=="EPIC" || c.rarity=="LEGENDARY") rare.push_back(id);
        }
        for(int i=0;i<5 && !pool.empty();++i) out.emplace_back(FreePlay{k.side,pick(!i && !rare.empty()?rare:pool)});
    } else if(e=="tea") {
        std::set<std::string> used;
        Deck chosen;
        for(int n=0;n<3;++n) {
            std::vector<std::pair<Id,std::string>> pool;
            for(auto& u:p.board) if(!u.absent() && u.id!=k.source && std::ranges::find(chosen,u.id)==chosen.end())
                for(auto& race:b.cards.at(u.card).races) if(!used.contains(race)) pool.emplace_back(u.id,race);
            if(pool.empty()) break;
            auto [id,race]=pick(pool); used.insert(race); chosen.push_back(id);
            out.emplace_back(Modify{id,1,1});
        }
    } else if(e=="grizzly") {
        if(self!=p.board.end()) {self->maxHp-=int(foe.hand.size()); self->hp-=int(foe.hand.size());}
    } else throw std::logic_error("unknown special: "+e);
}
}
