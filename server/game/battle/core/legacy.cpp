#include "battle/core/board.hpp"
#include "battle/core/skills.hpp"
#include <algorithm>

namespace ember {
Id randomUnit(State& s,const Bundle& b,int cost,const std::string& filter) {
    Deck pool;
    for(auto& [id,rule]:b.roster.cards) {
        const auto& c=b.cards.at(id);
        if(c.kind!="unit" || (cost>=0 && c.cost!=cost)) continue;
        if(filter=="legend"?c.rarity!="LEGENDARY":!filter.empty() && !c.isRace(filter)) continue;
        pool.push_back(id);
    }
    return pool.empty()?0:pool[s.random(uint32_t(pool.size()))];
}

void resolveLegacy(State& s,const Bundle& b,Skill k,Events& ev,std::vector<Action>& out,Native e) {
    const auto& c=b.cards.at(k.card);
    const int side=k.side;
    auto& p=s.players[side];
    auto& foe=s.players[1-side];
    auto self=unit(s,k.source);
    auto pick=[&](const Deck& ids) {return ids[s.random(uint32_t(ids.size()))];};
    auto summon=[&](Id id) {if(id) out.emplace_back(Summon{side,id,0,false,-1,false,false,0,0,k.right});};
    auto spend=[&](int n){p.corpses-=n; p.corpsesSpent+=n; ev.push_back({EventKind::Corpses,0,leader(side),-n});};
    if(e==Native::legacy_whitemane) {for(Id id:p.grave.current()) summon(id);}
    else if(e==Native::legacy_resurrect) {
        int best=-1; Deck high;
        for(Id id:p.grave.entries) {
            int cost=b.cards.at(id).cost;
            if(cost>best) {best=cost; high.clear();}
            if(cost==best) high.push_back(id);
        }
        if(!high.empty()) summon(pick(high));
    } else if(e==Native::legacy_ashes) p.mods.add(PlayerMod::EndDamage,origin(k),{},{3});
    else if(e==Native::legacy_inheritance) p.mods.add(PlayerMod::NextDrawPower,origin(k));
    else if(e==Native::legacy_pursuit) {
        p.mods.add(PlayerMod::SummonBuff,origin(k),{},{.card=b.recruit});
        for(auto& u:p.board) if(u.card==b.recruit) ++u.attack;
    }
    else if(e==Native::legacy_blood_return) {
        if(p.hand.size()<handCap) {auto slot=p.fresh(k.card); slot.blood=true; p.hand.push_back(slot);}
    } else if(e==Native::legacy_carriers || e==Native::legacy_copy_end) {
        if(!self || p.board.size()>=fieldCap) return;
        if(e==Native::legacy_copy_end) {if(p.corpses<4) return; spend(4);}
        for(int i=0;i<(e==Native::legacy_copy_end?1:2);++i) out.emplace_back(Summon{side,k.card,0,false,-1,false,false,0,0,k.right,k.source});
    } else if(e==Native::legacy_marrow) {
        const int count=std::min(p.corpses,fieldCap-int(p.board.size()));
        if(count<=0) return;
        std::vector<int> stats(count);
        for(int i=count;i<p.corpses;++i) stats[s.random(count)]+=2;
        spend(p.corpses);
        for(int boost:stats) out.emplace_back(Summon{side,c.summons.at(0),0,false,-1,false,false,boost,boost});
    } else if(e==Native::legacy_farm) {
        int n=std::min(8,p.corpses); spend(n); summon(randomUnit(s,b,n));
    } else if(e==Native::legacy_acorns || e==Native::legacy_grain) {
        for(int i=0;i<4;++i) p.insert(s.random(uint32_t(p.deck.size()+1)),c.offers.at(0));
    } else if(e==Native::legacy_steam) {
        for(auto& seat:s.players) while(!seat.inserted.empty()) seat.remove(seat.inserted.back());
    } else if(e==Native::legacy_vendor) {
        Deck spells;
        for(auto& [id,rule]:b.roster.cards) {
            const auto& item=b.cards.at(id);
            if(item.isSpell()) spells.push_back(id);
        }
        if(!spells.empty()) foe.insert(int(foe.deck.size()),pick(spells));
    } else if(e==Native::legacy_frost_tutor || e==Native::legacy_corpse_tutor) {
        int frost=0;
        for(int t=0;t<(e==Native::legacy_frost_tutor?2:1);++t) {
            Deck candidates;
            for(int j=0;j<int(p.deck.size());++j) {
                const auto& def=b.cards.at(p.deck[j]);
                if(e==Native::legacy_frost_tutor?(def.isSpell()):def.spendsCorpses)
                    candidates.push_back(j);
            }
            if(candidates.empty()) break;
            const int i=pick(candidates); const Id id=p.deck[i];
            const bool extra=p.remove(i); p.insert(int(p.deck.size()),id,extra);
            if(b.cards.at(id).school=="FROST") ++frost;
            out.emplace_back(Draw{side});
            if(t==0 && e==Native::legacy_frost_tutor) {
                auto next=k; next.step=1; next.carry=frost;
                if(!k.step) {out.emplace_back(Mechanic{next}); return;}
                frost+=k.carry; break;
            }
        }
        if(frost==2) {
            Damage hit{{{leader(1-side),2}}};
            for(auto& u:foe.board) if(!u.absent()) hit.hits.emplace_back(u.id,2);
            out.emplace_back(std::move(hit));
        }
    } else if(e==Native::legacy_discard_prison) {
        if(!self) {
            if(k.carry) out.emplace_back(AddCard{k.target?k.target-1:1-side,k.carry});
            return;
        }
        Deck pool;
        for(int i=0;i<int(foe.hand.size());++i) if(b.cards.at(foe.hand[i].card).kind=="unit") pool.push_back(i);
        if(!pool.empty()) {
            const int i=pick(pool);
            const Id discarded=foe.hand[i].card;
            self->mods.add(UnitMod::ReturnOnDeath,origin(k),{},{.card=discarded});
            ev.push_back({EventKind::Discard,leader(1-side),0,discarded}); foe.hand.erase(foe.hand.begin()+i);
        }
    } else if(e==Native::legacy_free_demon) p.mods.add(PlayerMod::FreeDemon,origin(k),ownerEnds());
    else if(e==Native::legacy_grant_legacy) {
        for(auto& u:p.board) if(u.id!=k.source && !u.absent()) u.mods.add(UnitMod::SameCostOnDeath,origin(k));
    } else if(e==Native::legacy_inherit_attack || e==Native::legacy_quills) {
        if(e==Native::legacy_quills) for(int i=0;i<k.carry;++i) out.emplace_back(Pulse{side,Pool::Enemies,1});
        else {
            Deck ids; for(auto& u:p.board) if(!u.absent()) ids.push_back(u.id);
            if(!ids.empty()) out.emplace_back(Modify{pick(ids),k.carry,0});
        }
    } else if(e==Native::legacy_healed) {
        if(p.healed) out.emplace_back(Modify{k.source,3,3});
    } else if(e==Native::legacy_mana_gift) out.emplace_back(Gain{1-side,Resource::Growth,1});
    else if(e==Native::legacy_mana_break) {
        p.crystals=std::max(0,p.crystals-1); p.mana=std::min(p.mana,p.crystals); p.locked=std::min(p.locked,p.crystals);
    } else if(e==Native::legacy_fisher) {if(s.random(2)) out.emplace_back(Draw{side});}
    else if(e==Native::legacy_portal || e==Native::legacy_silver_portal) summon(randomUnit(s,b,c.value));
    else if(e==Native::legacy_hand_size) summon(randomUnit(s,b,int(p.hand.size())));
    else if(e==Native::legacy_random_beast) summon(randomUnit(s,b,-1,"BEAST"));
    else if(e==Native::legacy_random_demon) summon(randomUnit(s,b,-1,"DEMON"));
    else if(e==Native::legacy_random_legend) summon(randomUnit(s,b,-1,"legend"));
    else throw std::logic_error("invalid legacy handler");
}
}
