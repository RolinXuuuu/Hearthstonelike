#include "battle/core/board.hpp"
#include "battle/core/combat.hpp"
#include "battle/core/resolution.hpp"
#include "battle/core/triggers.hpp"
#include <algorithm>
#include <utility>

namespace ember {
void finish(State& s,int winner) {
    s.winner=winner;
    s.phase=Phase::Finished;
    s.pending={};
    s.queue.clear();
}
void deaths(State& s,const Bundle& b,Events& events,std::vector<Action>& out) {
    // Remove the entire lethal cohort before any queued death skill reads the board.
    struct Fallen { int side; Id id,card; };
    std::vector<Fallen> fallen;
    for(int side:{s.active,1-s.active}) {
        auto& board=s.players[side].board;
        for(auto it=board.begin();it!=board.end();++it) {
            auto& u=*it;
            if(u.hp>0) continue;
            if(u.location()) { events.push_back({EventKind::Collapse,u.id,0,u.card}); continue; }
            if(s.players[side].faction==11) s.players[side].gainCorpses(b,1);
            if(u.attackAura()) events.push_back({EventKind::Aura,u.id,u.id,0});
            events.push_back({EventKind::Death,u.id,0,u.card});
            fallen.push_back({side,u.id,u.card});
            s.players[side].grave.entries.push_back(u.card);
            const auto& trigger=b.cards.at(u.card).trigger;
            // The next surviving entity is a stable insertion anchor even when several
            // adjacent deaths each create a different number of units.
            const auto next=std::find_if(it+1,board.end(),[](auto& v){return v.hp>0;});
            const Id right=next==board.end()?0:next->id;
            if (!(u.flags&Muted) && (trigger=="death" || trigger=="enterDeath")) {
                Skill death{side,u.card,u.id,0,0,0,0,false,right};
                if(b.effect(u.card)=="quills" || b.effect(u.card)=="inherit_attack") death.carry=s.power(b,u.id);
                for(const auto& m:u.mods.entries) if(m.rule==UnitMod::ReturnOnDeath) {
                    death.carry=m.value.card;
                    // Changing control must not redirect the discarded card.
                    if(side!=m.by.side) death.target=leader(1-m.by.side);
                }
                out.emplace_back(death);
            }
            if(int stacks=u.mods.sum(UnitMod::PassOnDeath))
                s.players[side].mods.add(PlayerMod::NextDrawPower,{side,u.card,u.id},{},{stacks});
            for(const auto& m:u.mods.entries) {
                if(m.rule==UnitMod::SameCostOnDeath) {
                    if(auto result=randomUnit(s,b,b.cards.at(u.card).cost))
                        out.emplace_back(Summon{side,result,0,false,-1,false,false,0,0,right});
                } else if(m.rule==UnitMod::SummonOnDeath) {
                    out.emplace_back(Summon{side,m.value.card,0,false,-1,false,false,0,0,right});
                }
            }
            if(u.flags&Reborn) out.emplace_back(Summon{side,u.card,0,false,-1,true,false,0,0,right});
        }
        std::erase_if(board,[](const Unit& u){return u.hp<=0;});
    }
    for(auto loss:fallen) {
        notify(s,b,out,"fallen",loss.side,loss.id,loss.card);
        if(loss.side!=s.active && !s.players[loss.side].secrets.empty())
            out.emplace_back(Reaction{Timing::Death,loss.side,loss.card});
    }
    const bool a=s.players[0].hp<=0, z=s.players[1].hp<=0;
    if (a||z) finish(s,a&&z?2:a?1:0);
}

void dealDamage(State& s,const Bundle& b,const Damage& op,Events& ev,std::vector<Action>& children) {
    const auto trigger=[&](Id hero,std::string_view effect) {
        const auto& secrets=s.players[hero-1].secrets;
        const auto it=std::ranges::find_if(secrets,[&](Id card){return b.effect(card)==effect;});
        return it!=secrets.end() && expose(s,b,hero-1,*it,hero,ev);
    };
    std::array<int,2> healing{};
    for(size_t hit=0;hit<op.hits.size();++hit) {
        auto [id,n]=op.hits[hit];
        const int properties=hit==1 && op.counterDrain>=0?op.counterFlags:op.strikeFlags;
        if(n<=0) continue;
        if(id==1 || id==2) {
            auto& victim=s.players[id-1];
            if(victim.invulnerable(b)) continue;
            if(b.effect(victim.weapon)=="bulwark") {
                if(!--victim.durability) breakWeapon(s,b,id-1,ev,children);
                ev.push_back({EventKind::Block,0,id}); continue;
            }
            if(id!=leader(s.active) && n>=victim.hp+victim.armor && trigger(id,"prevent_lethal")) {
                victim.immune=true;
                ev.push_back({EventKind::StatusAdd,0,id,Immune}); continue;
            }
            if(id!=leader(s.active) && trigger(id,"reflect"))
                children.emplace_back(Damage{{{leader(s.active),n}}});
            const int absorb=std::min(n,victim.armor);
            victim.armor-=absorb;
            victim.hp-=n-absorb;
            if(absorb) ev.push_back({EventKind::Armor,0,id,-absorb});
        }
        else if(auto u=unit(s,id)) {
            if(u->sleep || u->flags&Immune) continue;
            if(u->flags&Shield) shieldLost(s,b,id);
            if(u->flags&Shield) {
                u->flags&=~Shield;
                ev.push_back({EventKind::Block,0,id});ev.push_back({EventKind::StatusRemove,0,id,Shield});
                continue;
            }
            const int owner=std::ranges::find(s.players[0].board,id,&Unit::id)==s.players[0].board.end()?1:0;
            if(s.players[owner].mods.has(PlayerMod::DamageFloor)) n=std::min(n,u->hp-1);
            if(n<=0) continue;
            u->hp-=n;
            if(properties&Poison) u->hp=0;
            notify(s,b,children,"hurt",owner,id,u->card);
            if(op.harvest && u->hp<=0) s.players.at(op.harvest-1).gainCorpses(b,1);
        } else continue;
        ev.push_back({EventKind::Damage,0,id,n});
        if(op.attacker>2 && op.owner==s.active && n>=3 && hit!=1 && !s.players[1-s.active].secrets.empty())
            children.emplace_back(Reaction{Timing::Retaliation,1-s.active,op.attacker});
        if(properties&Chill) children.emplace_back(Status{id,Frozen});
        const Id drain=hit==1 && op.counterDrain>=0 ? op.counterDrain : op.drain;
        if(drain) healing.at(drain-1)+=n;
    }
    for(int i:{0,1}) if(healing[i] && s.healable(i)) {
        auto& hp=s.players[i].hp;
        const auto n=std::min(hpCap-hp,healing[i]);
        hp+=n;
        if(n) {
            ev.push_back({EventKind::Heal,0,leader(i),n});
            s.players[i].healed=s.players[i].heroHealed=true;
            notify(s,b,children,"restored",i,leader(i));
        }
    }
    // Inspect the original instances before removing the lethal cohort. A reborn
    // replacement cannot turn a kill into a surviving hit.
    std::vector<Action> rewards;
    if(op.attacker) afterStrike(s,b,op,rewards);
    if(op.outcome!=OnHit::None) for(const auto& [id,n]:op.hits) if(auto u=s.find(id)) {
        if(op.outcome==OnHit::CopyOnKill && u->hp<=0)
            rewards.emplace_back(Summon{op.owner,u->card,0,false});
        if((op.outcome==OnHit::DrawOnKill && u->hp<=0) || (op.outcome==OnHit::DrawOnSurvival && u->hp>0))
            rewards.emplace_back(Draw{op.owner});
    }
    if(op.weapon && s.players[op.owner].weapon==op.weapon) {
        auto& wielder=s.players[op.owner];
        const Id victim=op.hits.front().first;
        if(b.effect(op.weapon)=="soulbound") if(auto u=s.find(victim); u && u->hp<=0)
            wielder.mods.add(PlayerMod::SummonOnUnequip,{op.owner,op.weapon,leader(op.owner)},{},{.card=u->card});
        if(b.effect(op.weapon)=="frost_discount") {
            Deck eligible;
            for(int j=0;j<int(wielder.hand.size());++j) {
                const auto& c=b.cards.at(wielder.hand[j].card);
                if(c.isSpell()) eligible.push_back(j);
            }
            if(!eligible.empty()) ++wielder.hand[eligible[s.random(uint32_t(eligible.size()))]].discount;
        }
        if(b.effect(op.weapon)=="gore" && victim>2) --wielder.weaponAttack;
        else --wielder.durability;
        if(!wielder.durability || (b.effect(op.weapon)=="gore" && wielder.weaponAttack<=0)) breakWeapon(s,b,op.owner,ev,rewards);
    }
    deaths(s,b,ev,children);
    for(auto& reward:rewards) children.push_back(std::move(reward));
}

void ActionResolver::operator()(const Damage& op) {
    dealDamage(s,b,op,ev,children);
}

void ActionResolver::operator()(const Pulse& op) {
    // Rebuild after each hit: shields, deaths and rebirth can change the next roll.
    Deck ids;
    for(int seat:{1-op.side,op.side}) {
        const auto& p=s.players[seat];
        const bool heal=op.pool==Pool::Injured || op.pool==Pool::InjuredDamage;
        if(heal ? seat!=op.side : seat==op.side && op.pool!=Pool::Others) continue;
        if(op.pool!=Pool::FoeUnits && (!heal || p.hp<hpCap)) ids.push_back(leader(seat));
        for(const auto& u:p.board)
            if(!u.absent() && u.id!=op.exclude && (!heal || u.hp<u.maxHp)) ids.push_back(u.id);
    }
    if(ids.empty()) return;
    const Id id=ids[s.random(uint32_t(ids.size()))];
    if(op.pool==Pool::Injured) children.emplace_back(Heal{id,op.amount});
    else children.emplace_back(Damage{{{id,op.amount}},op.drain});
}

void ActionResolver::operator()(const Heal& op) {
    const int owner=op.target<=2?op.target-1:
        std::ranges::find(s.players[0].board,op.target,&Unit::id)==s.players[0].board.end()?1:0;
    if(owner<0 || !s.healable(owner)) return;
    auto heal=[&](int& hp,int cap){
        int n=std::min(cap-hp,op.n);
        hp+=n;
        if(n>0) {
            ev.push_back({EventKind::Heal,0,op.target,n});
            s.players[owner].healed=true;
            if(op.target<=2) s.players[owner].heroHealed=true;
            notify(s,b,children,"restored",owner,op.target);
        }
        if(op.n>n) notify(s,b,children,"overheal",owner,op.target);
    };
    if(op.target==1 || op.target==2) heal(s.players[op.target-1].hp,hpCap);
    else if(auto u=unit(s,op.target)) heal(u->hp,u->maxHp);
}
}
