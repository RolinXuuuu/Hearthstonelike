#include "battle/core/game.hpp"
#include <algorithm>
#include <utility>

namespace ember {
namespace {
void shuffle(State& s, Deck& d) {
    for (auto n=d.size();n>1;--n) std::swap(d[n-1],d[s.random(uint32_t(n))]);
}
void take(Player& p) {
    if(p.hand.size()<handCap) p.hand.push_back(p.fresh(p.deck.back()));
    p.remove(int(p.deck.size())-1);
}
Unit* unit(State& s, Id id) { return const_cast<Unit*>(s.find(id)); }
void push(State& s,Action a,Cause cause={}) { s.queue.push_back({std::move(a),0,cause}); }
void finish(State& s,int winner) {
    s.winner=winner;
    s.phase=Phase::Finished;
    s.pending={};
    s.queue.clear();
}
// Apply modifiers when an effect actually emits its actions. A resumed choice
// can pass through Lua and a native mechanic before producing any damage.
void adjustMagic(const State& s,const Bundle& b,const Skill& skill,std::vector<Action>& actions) {
    if(actions.empty()) return;
    const auto& caster=s.players[skill.side];
    const auto& card=b.cards.at(skill.card);
    int multiplier=1;
    if(card.kind=="spell" || card.kind=="power")
        for(const auto& u:caster.board) if(u.card==1000009 && !(u.flags&Muted)) multiplier*=2;
    const bool invert=caster.has(1000237);
    if(!invert && multiplier==1) return;
    for(auto& a:actions) {
        if(auto d=std::get_if<Damage>(&a)) for(auto& hit:d->hits) hit.second*=multiplier;
        if(auto pulse=std::get_if<Pulse>(&a)) {
            pulse->amount*=multiplier;
            if(invert && pulse->pool==Pool::Injured) pulse->pool=Pool::InjuredDamage;
        }
        if(auto h=std::get_if<Heal>(&a)) {
            h->n*=multiplier;
            if(invert) a=Damage{{{h->target,h->n}}};
        }
    }
}
void triggers(const State& s,const Bundle& b,int side,const std::string& type,std::vector<Action>& out) {
    const auto& p=s.players[side];
    for (auto& u:p.board) if (!(u.flags&Muted) && b.cards.at(u.card).trigger==type)
        out.emplace_back(Skill{side,u.card,u.id});
    if(p.relic && b.cards.at(p.relic).trigger==type) out.emplace_back(Skill{side,p.relic});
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
            if(u.location()) { events.push_back({"collapse",u.id,0,u.card}); continue; }
            if(s.players[side].faction==11) s.players[side].gainCorpses(1);
            if(u.aura) events.push_back({"aura",u.id,u.id,0});
            events.push_back({"death",u.id,0,u.card});
            fallen.push_back({side,u.id,u.card});
            s.players[side].grave.push_back(u.card);
            s.players[side].fallen.push_back(u.card);
            if(b.cards.at(u.card).isRace("UNDEAD")) s.players[side].undeadTurn=s.turn;
            const auto& trigger=b.cards.at(u.card).trigger;
            // The next surviving entity is a stable insertion anchor even when several
            // adjacent deaths each create a different number of units.
            const auto next=std::find_if(it+1,board.end(),[](auto& v){return v.hp>0;});
            const Id right=next==board.end()?0:next->id;
            if (!(u.flags&Muted) && (trigger=="death" || trigger=="enterDeath")) {
                Skill death{side,u.card,u.id,0,0,0,0,false,right};
                if(u.card==1130286 || u.card==1117061) death.carry=s.power(u.id);
                if(u.card==1103102) death.carry=u.captive;
                out.emplace_back(death);
            }
            s.players[side].inheritance+=u.inherited;
            for(int i=0;i<u.equalCost;++i) if(auto result=randomUnit(s,b,b.cards.at(u.card).cost))
                out.emplace_back(Summon{side,result,0,false,-1,false,false,0,0,right});
            for(Id card:u.legacies) out.emplace_back(Summon{side,card,0,false,-1,false,false,0,0,right});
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
void keep(State& s,int side,int mask) {
    auto& p=s.players[side];
    Deck returned;
    for(int i=0;i<int(p.hand.size());++i) if(mask&(1<<i)) {
        returned.push_back(p.hand[i].card);
        p.hand[i]=p.fresh(p.deck.back());
        p.deck.pop_back();
    }
    p.deck.insert(p.deck.end(),returned.begin(),returned.end());
    if (!returned.empty()) shuffle(s,p.deck);
    p.kept=true;
    if(s.players[0].kept && s.players[1].kept) {
        auto& last=s.players[1-s.active];
        last.hand.push_back(last.fresh(bonusMana));
        s.pending={};
        push(s,Advance{Phase::TurnStart});
    }
}
Id reveal(State& s,const Bundle& b,int owner,const std::string& trigger,Id target,Events& ev) {
    auto& secrets=s.players[owner].secrets;
    const auto it=std::ranges::find_if(secrets,[&](Id id){return b.cards.at(id).trigger==trigger;});
    if(it==secrets.end()) return 0;
    const Id card=*it;
    secrets.erase(it);
    if(s.players[owner].weapon==1001662) ++s.players[owner].durability;
    ev.push_back({"reveal",leader(owner),target,card,{card,leader(owner),s.steps+1}});
    return card;
}
void execute(State& s,const Bundle& b,int side,Command c,Events& ev,Id freeCard=0) {
    auto& p=s.players[side];
    auto schedule=[&](const std::string& window,Id subject,Id card=0) {
        std::vector<Action> reactions;
        notify(s,b,reactions,window,side,subject,card);
        for(auto it=reactions.rbegin();it!=reactions.rend();++it) push(s,std::move(*it));
    };
    if(!freeCard && !s.prompt()) { s.steps=0; s.births=0; }
    if(!freeCard && c.target && (c.kind==Move::Play || c.kind==Move::Attack || c.kind==Move::Power) &&
        (p.has(1130320) || s.players[1-side].has(1130320))) {
        Deck ids;
        if(c.kind==Move::Attack) {
            if(!s.players[1-side].invulnerable()) ids.push_back(leader(1-side));
            for(auto& u:s.players[1-side].board) if(!u.absent() && !(u.flags&Immune)) ids.push_back(u.id);
        } else for(auto option:legal(s,b,side))
            if(option.kind==c.kind && option.source==c.source && option.position==c.position) ids.push_back(option.target);
        if(!ids.empty()) c.target=ids[s.random(uint32_t(ids.size()))];
    }
    switch(c.kind) {
    case Move::Keep: keep(s,side,c.source); break;
    case Move::Concede: finish(s,1-side); break;
    case Move::End: push(s,Advance{Phase::TurnEnd}); break;
    case Move::Trade: {
        const Id card=p.hand.at(c.source).card;
        p.hand.erase(p.hand.begin()+c.source);
        --p.mana;
        ev.push_back({"trade",leader(side),0,card});
        push(s,Reaction{Timing::TradeIn,side,card});
        push(s,Draw{side});
        break;
    }
    case Move::Play: {
        const auto slot=freeCard?HandCard{freeCard}:p.hand.at(c.source);
        const Card& card=b.cards.at(slot.card);
        const bool edge=!freeCard && (c.source==0 || c.source==int(p.hand.size())-1);
        const int price=freeCard?0:s.cost(b,side,c.source);
        if(p.paysLife(slot)) {p.hp-=price; ev.push_back({"life_cost",leader(side),0,price});}
        else p.mana-=price;
        ++p.played;
        p.lastPlayed=card.id;
        if(card.isRace("BEAST")) p.beastTurn=true;
        if(!freeCard) p.hand.erase(p.hand.begin()+c.source);
        const bool spell=card.kind=="spell" || card.kind=="secret";
        if(spell) p.prices.spell=0;
        if(card.kind=="secret") p.prices.secretFree=false;
        if(card.kind=="unit") ++p.prices.units;
        if(card.kind=="weapon") p.prices.weapon=0;
        if(card.isRace("DEMON")) {p.prices.demon=0; p.freeDemon=false;}
        if(card.combo) p.prices.combo=0;
        if(card.outcast) p.prices.outcast=0;
        const bool stopped=spell && intercept(s,b,side,c,ev);
        if(p.played==3 && !s.players[1-side].secrets.empty()) push(s,Reaction{Timing::Third,1-side,0});
        schedule("played",leader(side),card.id);
        if(card.outcast) for(const auto& u:p.board) if(u.card==1103103 && !(u.flags&Muted))
            push(s,ZoneChange{side,ZoneOp::Bounce,u.id});
        if(stopped) {
            ev.push_back({"counter",leader(side),c.target,card.id});
            break;
        }
        p.overload+=card.overload;
        if(spell) {
            p.spells.push_back(card.id);
            for(auto& held:p.hand) if(held.card==1126088 || held.shadow) {
                held.shadow=true; held.card=card.id;
            }
            for(const auto& player:s.players) for(auto& u:player.board)
                if(u.card==1120883 && !(u.flags&Muted)) push(s,AddCard{1-side,card.id});
            if(!s.players[1-side].secrets.empty()) push(s,Reaction{Timing::PlayedSpell,1-side,0});
            schedule("afterSpell",leader(side),card.id);
        }
        if(card.kind=="secret") { p.secrets.push_back(card.id); ev.push_back({"secret",leader(side)}); }
        else {
            Cause cause{card.id,leader(side),1};
            ev.push_back({"play",leader(side),c.target,card.id,cause,1});
            if(card.kind=="unit" || card.kind=="location") {
                Summon unit{side,card.id,c.target,true,c.position,false,edge,slot.attack,slot.health};
                unit.inherited=slot.inherited; unit.extraFlags=slot.flags;
                push(s,unit,cause);
            }
            else if(card.kind=="weapon") {
                if(card.trigger=="battlecry") push(s,Skill{side,card.id,0,c.target});
                push(s,Gain{side,Resource::Equip,card.id});
            }
            else if(card.kind=="relic") p.relic=card.id;
            else push(s,Skill{side,card.id,0,c.target,0,0,0,edge});
        }
        if(spell) schedule("castSpell",leader(side),card.id);
        if(card.kind=="secret") schedule("secretPlayed",leader(side),card.id);
        break;
    }
    case Move::Attack: {
        if(intercept(s,b,side,c,ev)) break;
        auto* attacker=unit(s,c.source);
        Cause cause{attacker?attacker->card:p.weapon,c.source,1};
        if(attacker) {
            ++attacker->attacks;
            attacker->ready=(attacker->flags&Windfury) && attacker->attacks<2;
            if(attacker->flags&Hidden) ev.push_back({"status_remove",c.source,c.source,Hidden,cause,1});
            attacker->flags &= ~Hidden;
            attacker->concealUntil=0;
        } else {p.attacked=true; ++p.swings;}
        ev.push_back({"attack",c.source,c.target,0,cause,1});
        if(!attacker) schedule("heroAttack",c.source);
        if(attacker) {push(s,Combat{side,c.source,c.target}); break;}
        Damage batch{{{c.target,s.power(c.source)}}};
        batch.attacker=c.source;
        batch.owner=side;
        if(!attacker) batch.weapon=p.weapon;
        if(attacker) batch.strikeFlags=attacker->flags;
        if((attacker && (attacker->flags&LifeSteal)) || (!attacker && p.weapon && (b.cards.at(p.weapon).flags&LifeSteal)))
            batch.drain=leader(side);
        if(auto defender=unit(s,c.target)) {
            batch.hits.emplace_back(c.source,batch.weapon==1000311?0:s.power(c.target));
            const int defending=std::ranges::find(p.board,c.target,&Unit::id)!=p.board.end()?side:1-side;
            batch.counterDrain=defender->flags&LifeSteal?leader(defending):0;
            batch.counterFlags=defender->flags;
        }
        push(s,std::move(batch),cause);
        if(c.source<=2 && p.weapon==1000847) push(s,Heal{leader(side),3});
        break;
    }
    case Move::Activate: {
        auto* site=unit(s,c.source);
        push(s,Skill{side,site->card,site->id,c.target});
        site->cooldown=2;
        site->ready=false;
        ev.push_back({"activate",site->id,c.target,site->card});
        if(--site->hp==0) {
            ev.push_back({"collapse",site->id,0,site->card});
            std::erase_if(p.board,[&](const Unit& u){return u.id==c.source;});
        }
        break;
    }
    case Move::Power:
        p.mana-=p.powerCost(b);
        p.powerTax=0;
        p.usedPower=true;
        schedule("powerUsed",leader(side));
        push(s,Skill{side,p.power(b).id,leader(side),c.target});
        break;
    case Move::Choose: {
        auto resume=s.prompt()->resume;
        resume.answer=c.target;
        s.pending={};
        push(s,resume);
        break;
    }
    }
    if(freeCard) return;
    resolve(s,b,ev);
    ++s.version;
}
}

State create(const Bundle& b,uint64_t seed,const std::array<int,2>& factions,const std::array<Deck,2>& decks) {
    State s;
    s.content=b.hash;
    s.seed=seed;
    s.fastMatch=std::ranges::all_of(decks,[](auto& d){return std::ranges::find(d,1066870)!=d.end();});
    s.active=int(s.random(2));
    for(int side:{0,1}) {
        if(!b.valid(factions[side],decks[side])) throw std::invalid_argument("invalid deck");
        auto& p=s.players[side];
        p.faction=factions[side];
        p.deck=decks[side];
        shuffle(s,p.deck);
        for(int i=0;i<(side==s.active?3:4);++i) take(p);
    }
    s.phase=Phase::Mulligan;
    s.pending=MulliganRequest{};
    return s;
}

std::vector<Command> legal(const State& s,const Bundle& b,int side) {
    std::vector<Command> out;
    if(side<0 || side>1 || s.phase==Phase::Finished) return out;
    const auto& p=s.players[side];
    const auto& enemy=s.players[1-side];
    if(s.phase==Phase::Mulligan) {
        if(!p.kept) for (int mask=0;mask<(1<<p.hand.size());++mask) out.push_back({Move::Keep,mask});
        return out;
    }
    if (s.actor()!=side) return out;
    if(auto* q=s.prompt()) {
        for(auto answer:q->options) out.push_back({Move::Choose,0,answer,q->id});
        return out;
    }
    if(s.phase!=Phase::Main) return out;
    auto targets=[&](Move m,int from,const std::string& rule) {
        if(rule=="none" || (rule=="requiresAlly" && std::ranges::any_of(p.board,[](const Unit& u){return !u.absent();})))
            out.push_back({m,from});
        if(rule=="none" || rule=="requiresAlly") return;
        if(!enemy.invulnerable() && (rule=="enemy" || rule=="character" || rule=="hero")) out.push_back({m,from,leader(1-side)});
        if(rule=="friendly" || rule=="character" || rule=="hero") out.push_back({m,from,leader(side)});
        auto accepts=[&](const Unit& u,bool own) {
            if(rule=="foeSite") return !own && u.location();
            if(u.absent() || (!own && (u.flags&(Hidden|Immune)))) return false;
            if(rule=="bigUnit") return s.power(u.id)>=7;
            if(rule=="foeGuard") return !own && bool(u.flags&Guard);
            if(u.flags&Elusive) {
                if(m==Move::Power) return false;
                if(m==Move::Play && b.cards.at(p.hand[from].card).kind=="spell") return false;
            }
            if(rule=="borrow") return !own && s.power(u.id)<=3 && p.board.size()<fieldCap;
            if(rule=="unit" || rule=="character") return true;
            if(rule=="ally" || rule=="friendly") return own;
            if(rule=="enemy" || rule=="foeUnit") return !own;
            if(rule=="woundedFoe") return !own && u.hp<u.maxHp;
            if(rule=="woundedUnit") return u.hp<u.maxHp;
            if(rule=="unhurtUnit") return u.hp==u.maxHp;
            if(rule=="smallFoe") return !own && s.power(u.id)<=2 && p.board.size()+1<fieldCap;
            if(rule=="weakUnit") return s.power(u.id)<=3;
            if(rule=="strongUnit") return s.power(u.id)>=5;
            const auto& card=b.cards.at(u.card);
            if(rule=="murloc") return card.isRace("MURLOC");
            if(rule=="ownUndead") return own && card.isRace("UNDEAD");
            if(rule=="ownDemon") return own && card.isRace("DEMON");
            if(rule=="ownBeast") return own && card.isRace("BEAST");
            return false;
        };
        for(auto& u:p.board) if(accepts(u,true)) out.push_back({m,from,u.id});
        for(auto& u:enemy.board) if(accepts(u,false)) out.push_back({m,from,u.id});
    };
    for(int i=0;i<int(p.hand.size());++i) {
        const auto& slot=p.hand[i];
        const auto& card=b.cards.at(slot.card);
        const bool permanent=card.kind=="unit" || card.kind=="location";
        if(card.tradeable && !p.deck.empty() && p.mana>0) out.push_back({Move::Trade,i,0,0,slot.instance});
        if((!p.weapon && (card.effect=="poison_blade" || card.effect=="flurry")) ||
            card.script=="pending" || (p.paysLife(slot)?s.cost(b,side,i)>=p.hp:s.cost(b,side,i)>p.mana) ||
            (permanent && p.board.size()>=fieldCap) ||
            (card.kind=="secret" && (p.secrets.size()>=secretCap || std::ranges::find(p.secrets,card.id)!=p.secrets.end())) ||
            ((card.script=="copy" || card.effect=="steal") && p.board.size()>=fieldCap)) continue;
        const auto start=out.size();
        const bool inactive=(card.effect=="if_equipped" && !p.weapon) || (card.effect=="if_attacked" && !p.attacked) ||
            (card.kind=="unit" && card.combo && !p.played);
        targets(Move::Play,i,card.kind=="location" || inactive?"none":card.target);
        if(out.size()==start && card.trigger=="battlecry" && card.kind=="unit")
            out.push_back({Move::Play,i});
        const auto stop=out.size();
        for(auto j=start;j<stop;++j) {
            out[j].instance=slot.instance;
            if(!permanent) continue;
            for(int pos=1;pos<=int(p.board.size());++pos) {
                auto move=out[j]; move.position=pos;
                out.push_back(move);
            }
        }
    }
    const auto& power=p.power(b);
    const bool summons=power.effect=="ghoul" || power.effect=="totem" || power.effect=="recruit" || power.effect=="infernal";
    if(!p.usedPower && p.mana>=p.powerCost(b) && (!summons || p.board.size()<fieldCap) &&
        (power.effect!="totem" || !availableTotems(p).empty())) targets(Move::Power,0,power.target);
    const bool blocked=std::ranges::none_of(p.board,[](auto& u){return !u.absent() && (u.flags&IgnoreGuard);}) &&
        std::ranges::any_of(enemy.board,[](auto& u){return !u.absent() && (u.flags&Guard) && !(u.flags&(Hidden|Immune));});
    auto attack=[&](Id id,bool unitsOnly=false) {
        if(s.power(id)<=0) return;
        if(!blocked && !unitsOnly && !enemy.invulnerable()) out.push_back({Move::Attack,id,leader(1-side)});
        for(auto& v:enemy.board) if(!v.absent() && !(v.flags&(Hidden|Immune)) && (!blocked || (v.flags&Guard))) out.push_back({Move::Attack,id,v.id});
    };
    for(auto& u:p.board) if(s.canAct(side,u) && !(u.flags&Frozen)) {
        if(u.location()) targets(Move::Activate,u.id,b.cards.at(u.card).target);
        else attack(u.id,u.fresh && !(s.flags(side,u)&Charge));
    }
    if(!p.frozen && (!p.attacked || (p.weapon && (b.cards.at(p.weapon).flags&Windfury) && p.swings<2)))
        attack(leader(side),p.weapon==1129222);
    out.push_back({Move::End});
    return out;
}

bool apply(State& s,const Bundle& b,int side,Command c,Events* events) {
    if(side<0 || side>1 || s.content!=b.hash || s.phase==Phase::Finished) return false;
    if(c.kind!=Move::Concede) {
        auto options=legal(s,b,side);
        if(std::ranges::find(options,c)==options.end()) return false;
    }
    State next=s;
    Events output;
    execute(next,b,side,c,output);
    s=std::move(next);
    if(events) *events=std::move(output);
    return true;
}

void resolve(State& s,const Bundle& b,Events& ev) {
    while(!s.queue.empty() && !s.prompt() && s.phase!=Phase::Finished) {
        auto [a,depth,cause]=std::move(s.queue.back());
        s.queue.pop_back();
        if(++s.steps>512 || depth>64) throw std::runtime_error("resolution budget exceeded");
        const auto first=ev.size();
        std::vector<Action> children;
        std::visit([&]<class T>(const T& op) {
            if constexpr(std::is_same_v<T,FreePlay>) {
                State view=s;
                auto& owner=view.players[op.side];
                owner.hand={{op.card,1,1000}};
                auto moves=legal(view,b,op.side);
                std::erase_if(moves,[](auto& cmd){return cmd.kind!=Move::Play;});
                if(moves.empty()) return;
                auto deferred=std::move(s.queue); s.queue.clear();
                execute(s,b,op.side,moves[s.random(uint32_t(moves.size()))],ev,op.card);
                if(s.phase==Phase::Finished) return;
                // Keep each generated play's own event origin, including across a choice.
                for(auto& frame:s.queue) {
                    frame.depth=depth+1;
                    deferred.push_back(std::move(frame));
                }
                s.queue=std::move(deferred);
            } else if constexpr(std::is_same_v<T,Combat>) {
                strike(s,b,op,ev,children);
                // A duel repeats at the same depth, after all consequences of the
                // previous exchange. Global action limits still apply.
                if(op.mode==AttackMode::Duel && !children.empty()) s.queue.push_back({op,depth,cause});
            } else if constexpr(std::is_same_v<T,Damage>) {
                std::array<int,2> healing{};
                for(size_t hit=0;hit<op.hits.size();++hit) {
                    auto [id,n]=op.hits[hit];
                    const int properties=hit==1 && op.counterDrain>=0?op.counterFlags:op.strikeFlags;
                    if(n<=0) continue;
                    if(id==1 || id==2) {
                        auto& victim=s.players[id-1];
                        if(victim.invulnerable()) continue;
                        if(victim.weapon==1116718) {
                            if(!--victim.durability) breakWeapon(s,id-1,ev,children);
                            ev.push_back({"block",0,id}); continue;
                        }
                        if(id!=leader(s.active) && n>=victim.hp+victim.armor && expose(s,id-1,1000192,id,ev)) {
                            victim.immune=true;
                            ev.push_back({"status_add",0,id,Immune}); continue;
                        }
                        if(id!=leader(s.active) && expose(s,id-1,1000462,id,ev))
                            children.emplace_back(Damage{{{leader(s.active),n}}});
                        const int absorb=std::min(n,victim.armor);
                        victim.armor-=absorb;
                        victim.hp-=n-absorb;
                        if(absorb) ev.push_back({"armor",0,id,-absorb});
                    }
                    else if(auto u=unit(s,id)) {
                        if(u->sleep || u->flags&Immune) continue;
                        if(u->flags&Shield) shieldLost(s,b,id);
                        if(u->flags&Shield) {
                            u->flags&=~Shield;
                            ev.push_back({"block",0,id});ev.push_back({"status_remove",0,id,Shield});
                            continue;
                        }
                        const int owner=std::ranges::find(s.players[0].board,id,&Unit::id)==s.players[0].board.end()?1:0;
                        if(s.players[owner].lastStand) n=std::min(n,u->hp-1);
                        if(n<=0) continue;
                        u->hp-=n;
                        if(properties&Poison) u->hp=0;
                        notify(s,b,children,"hurt",owner,id,u->card);
                        if(op.harvest && u->hp<=0) s.players.at(op.harvest-1).gainCorpses(1);
                    } else continue;
                    ev.push_back({"damage",0,id,n});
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
                        ev.push_back({"heal",0,leader(i),n});
                        s.players[i].healed=s.players[i].heroHealed=true;
                        notify(s,b,children,"restored",i,leader(i));
                    }
                }
                // Inspect the original instances before removing the lethal cohort. A reborn
                // replacement cannot turn a kill into a surviving hit.
                std::vector<Action> rewards;
                if(op.attacker) afterStrike(s,op,rewards);
                if(op.outcome!=OnHit::None) for(const auto& [id,n]:op.hits) if(auto u=s.find(id)) {
                    if(op.outcome==OnHit::CopyOnKill && u->hp<=0)
                        rewards.emplace_back(Summon{op.owner,u->card,0,false});
                    if((op.outcome==OnHit::DrawOnKill && u->hp<=0) || (op.outcome==OnHit::DrawOnSurvival && u->hp>0))
                        rewards.emplace_back(Draw{op.owner});
                }
                if(op.weapon && s.players[op.owner].weapon==op.weapon) {
                    auto& wielder=s.players[op.owner];
                    const Id victim=op.hits.front().first;
                    if(op.weapon==1111316) if(auto u=s.find(victim); u && u->hp<=0) wielder.soulbound.push_back(u->card);
                    if(op.weapon==1113193) {
                        Deck eligible;
                        for(int j=0;j<int(wielder.hand.size());++j) {
                            const auto& c=b.cards.at(wielder.hand[j].card);
                            if(c.kind=="spell" || c.kind=="secret") eligible.push_back(j);
                        }
                        if(!eligible.empty()) ++wielder.hand[eligible[s.random(uint32_t(eligible.size()))]].discount;
                    }
                    if(op.weapon==1000810 && victim>2) --wielder.weaponAttack;
                    else --wielder.durability;
                    if(!wielder.durability || (op.weapon==1000810 && wielder.weaponAttack<=0)) breakWeapon(s,op.owner,ev,rewards);
                }
                deaths(s,b,ev,children);
                for(auto& reward:rewards) children.push_back(std::move(reward));
            } else if constexpr(std::is_same_v<T,Pulse>) {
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
            } else if constexpr(std::is_same_v<T,Heal>) {
                const int owner=op.target<=2?op.target-1:
                    std::ranges::find(s.players[0].board,op.target,&Unit::id)==s.players[0].board.end()?1:0;
                if(owner<0 || !s.healable(owner)) return;
                auto heal=[&](int& hp,int cap){
                    int n=std::min(cap-hp,op.n);
                    hp+=n;
                    if(n>0) {
                        ev.push_back({"heal",0,op.target,n});
                        s.players[owner].healed=true;
                        if(op.target<=2) s.players[owner].heroHealed=true;
                        notify(s,b,children,"restored",owner,op.target);
                    }
                    if(op.n>n) notify(s,b,children,"overheal",owner,op.target);
                };
                if(op.target==1 || op.target==2) heal(s.players[op.target-1].hp,hpCap);
                else if(auto u=unit(s,op.target)) heal(u->hp,u->maxHp);
            } else if constexpr(std::is_same_v<T,Gain>) {
                auto& p=s.players.at(op.side);
                const auto hero=leader(op.side);
                switch(op.type) {
                case Resource::Armor: p.armor+=op.n; ev.push_back({"armor",0,hero,op.n}); break;
                case Resource::Attack: p.bonusAttack+=op.n; ev.push_back({"power_delta",0,hero,op.n}); break;
                case Resource::Equip: {
                    const auto& item=b.cards.at(op.n);
                    if(item.kind!="weapon" || item.health<1) throw std::logic_error("invalid equipment");
                    breakWeapon(s,op.side,ev,children);
                    p.weapon=item.id; p.durability=item.health; p.weaponAttack=item.attack;
                    ev.push_back({"equip",hero,0,item.id});
                    break;
                }
                case Resource::Mana: p.mana=std::min(manaCap,p.mana+op.n); break;
                case Resource::Growth: p.crystals=std::min(manaCap,p.crystals+op.n); break;
                case Resource::SpellDiscount: p.prices.spell+=op.n; break;
                case Resource::DemonDiscount: p.prices.demon+=op.n; break;
                case Resource::WeaponDiscount: p.prices.weapon+=op.n; break;
                case Resource::ComboDiscount: p.prices.combo+=op.n; break;
                case Resource::SecretFree: p.prices.secretFree=true; break;
                case Resource::SpellsFree: p.prices.spellsFree=true; break;
                case Resource::SpellTax:
                    ++p.prices.taxNow;
                    if(op.n>1) ++p.prices.taxNext;
                    break;
                case Resource::Corpses:
                    if(p.corpses+op.n<0) throw std::logic_error("insufficient corpses");
                    if(op.n<0) p.prices.spent-=op.n;
                    {int before=p.corpses; p.gainCorpses(op.n); ev.push_back({"corpses",0,hero,p.corpses-before});} break;
                }
            } else if constexpr(std::is_same_v<T,Expire>) {
                auto& p=s.players.at(op.side);
                p.bonusAttack=0;
                p.freeDemon=false;
                for(auto& remaining:p.crusades) --remaining;
                std::erase(p.crusades,0);
                for(auto& seat:s.players) seat.healed=seat.heroHealed=false;
                std::erase_if(p.hand,[](const auto& slot){return slot.temporary;});
                for(int i:{0,1}) if(std::exchange(s.players[i].immune,false)) ev.push_back({"status_remove",0,leader(i),Immune});
                p.prices.units=p.prices.spell=p.prices.combo=0;
                p.prices.secretFree=p.prices.spellsFree=false;
                p.prices.taxNow=std::exchange(p.prices.taxNext,0);
                if(p.frozen && !p.attacked) {
                    p.frozen=false;
                    ev.push_back({"status_remove",0,leader(op.side),Frozen});
                }
                for(auto& u:p.board) if(u.flags&Ephemeral) u.hp=0;
                expireEffects(s,ev,false);
                deaths(s,b,ev,children);
            } else if constexpr(std::is_same_v<T,Draw>) {
                auto& p=s.players.at(op.side);
                p.lastDraw=p.deck.empty()?0:p.deck.back();
                if(p.deck.empty()) children.emplace_back(Damage{{{leader(op.side),++p.fatigue}}});
                else if(p.deck.back()==9341 || p.deck.back()==9343) {
                    const auto id=p.deck.back(); p.remove(int(p.deck.size())-1);
                    ev.push_back({"cast",leader(op.side),0,id});
                    children.emplace_back(Summon{op.side,id+1,0,false});
                    children.emplace_back(op);
                } else {
                    const bool burn=p.hand.size()==handCap;
                    ev.push_back({burn?"burn":"draw",leader(op.side)});
                    take(p);
                    if(!burn) {
                        p.hand.back().discount=op.discount;
                        onDraw(s,b,op.side,children);
                    }
                }
            } else if constexpr(std::is_same_v<T,PileChange>) {
                changePile(s,b,op,ev,children);
                deaths(s,b,ev,children);
            } else if constexpr(std::is_same_v<T,Summon>) {
                auto& p=s.players.at(op.side);
                if(p.board.size()>=fieldCap) return;
                if(++s.births>64) throw std::runtime_error("summon budget exceeded");
                auto& card=b.cards.at(op.card);
                const Id id=s.nextId++;
                const auto at=op.right?size_t(std::ranges::find(p.board,op.right,&Unit::id)-p.board.begin()):
                    op.position<0?p.board.size():std::min(size_t(op.position),p.board.size());
                const int flags=(op.reborn?card.flags&~Reborn:card.flags)|(op.frozen?Frozen:0)|op.extraFlags;
                const int health=card.health+op.health;
                p.board.insert(p.board.begin()+at,Unit{id,op.card,card.attack+op.attack,(op.reborn || op.rescue)?1:health,
                    health,flags,0,bool(flags&(Charge|Rush)),0,0,true});
                p.board[at].trait=card.trait; p.board[at].tribes=card.tribes;
                if(card.id==1127593) p.board[at].sleep=2;
                p.board[at].inherited=op.inherited;
                p.board[at].spellBonus=2*op.inherited+(card.id==1113180);
                if(card.id==9001) p.board[at].attack+=p.recruits;
                if(op.copy) if(auto original=s.find(op.copy)) {
                    auto& clone=p.board[at];
                    clone=*original; clone.id=id; clone.attacks=0; clone.fresh=true; clone.returnTo=0;
                    clone.ready=bool(clone.flags&(Charge|Rush));
                }
                if(flags&Location) {
                    p.board[at].ready=true;
                    ev.push_back({"build",leader(op.side),id,op.card});
                    return;
                }
                ev.push_back({"summon",leader(op.side),id,op.card});
                if(!op.enter && !op.reborn && !op.duplicate) {
                    int copies=1;
                    for(auto& u:p.board) if(u.id!=id && u.card==1126975 && !(u.flags&Muted)) copies*=2;
                    auto extra=op; extra.duplicate=true;
                    for(int n=1;n<copies && p.board.size()+n<=fieldCap;++n) children.emplace_back(extra);
                }
                const bool battlecry=card.trigger=="battlecry" || card.trigger=="enterDeath";
                if(card.script!="none" && ((op.enter && battlecry) ||
                   (card.trigger=="enter" && (op.enter || card.target=="none"))))
                    children.emplace_back(Skill{op.side,op.card,id,op.target,0,0,0,op.edge,
                        at+1<p.board.size()?p.board[at+1].id:0});
                if(p.board[at].sleep) return;
                if(p.weapon==1000643) {
                    children.emplace_back(Modify{id,1,1});
                    if(!--p.durability) breakWeapon(s,op.side,ev,children);
                }
                notify(s,b,children,"summoned",op.side,id,op.card);
                if(op.enter && !s.players[1-op.side].secrets.empty()) children.emplace_back(Reaction{Timing::PlayedUnit,1-op.side,id});
                if(auto revealed=reveal(s,b,1-op.side,"ambush",id,ev)) {
                    children.emplace_back(Skill{1-op.side,revealed,0,id});
                }
            } else if constexpr(std::is_same_v<T,Modify>) {
                if(auto u=unit(s,op.target)) {
                    u->attack+=op.attack; u->hp+=op.life; u->maxHp+=op.life;
                    if(op.attack) ev.push_back({"power_delta",0,u->id,op.attack});
                    if(op.life) ev.push_back({"life_delta",0,u->id,op.life});
                }
            } else if constexpr(std::is_same_v<T,Status>) {
                if(op.flag==Frozen && (op.target==1 || op.target==2)) {
                    s.players[op.target-1].frozen=true;
                    ev.push_back({"status_add",0,op.target,Frozen});
                    return;
                }
                if(auto u=unit(s,op.target)) {
                    const int old=u->flags;
                    if(op.flag==Muted) {
                        auto& c=b.cards.at(u->card);
                        if(u->aura) ev.push_back({"aura",u->id,u->id,0});
                        u->flags=Muted; u->aura=0; u->attack=c.attack; u->maxHp=c.health; u->hp=std::min(u->hp,c.health);
                        u->temporary=u->concealUntil=u->doomedAt=0; u->legacies.clear();
                        u->trait=Trait::None; u->spellBonus=0;
                        u->inherited=u->equalCost=u->captive=0;
                        u->auraLife=u->weaken=u->weakenUntil=0; u->wisdom={};
                    } else if(op.flag==SpellPower) {
                        ++u->spellBonus;
                    } else u->flags|=op.flag;
                    if(op.flag==Charge && !u->attacks) u->ready=true;
                    if(op.flag==Muted && u->fresh) u->ready=false;
                    if(u->attacks==1) u->ready=bool(u->flags&Windfury);
                    if(old&~u->flags) ev.push_back({"status_remove",0,u->id,old&~u->flags});
                    if(u->flags&~old) ev.push_back({"status_add",0,u->id,u->flags&~old});
                }
            } else if constexpr(std::is_same_v<T,Aura>) {
                if(auto u=unit(s,op.source)) { u->aura=op.attack; ev.push_back({"aura",op.source,u->id,u->aura}); }
            } else if constexpr(std::is_same_v<T,Transform>) {
                if(auto u=unit(s,op.target)) {
                    const auto& c=b.cards.at(op.card);
                    if(u->flags) ev.push_back({"status_remove",0,u->id,u->flags});
                    if(u->aura) ev.push_back({"aura",u->id,u->id,0});
                    const bool ready=(!u->fresh || (c.flags&(Charge|Rush))) && u->attacks<((c.flags&Windfury)?2:1);
                    *u=Unit{u->id,c.id,c.attack,c.health,c.health,c.flags,0,ready,u->attacks,0,u->fresh};
                    u->trait=c.trait; u->tribes=c.tribes;
                    ev.push_back({"transform",0,u->id,c.id});
                }
            } else if constexpr(std::is_same_v<T,Reaction>) {
                if(op.timing==Timing::TradeIn) {
                    auto& deck=s.players[op.side].deck;
                    s.players[op.side].insert(s.random(uint32_t(deck.size()+1)),op.subject,false);
                } else react(s,b,op,ev,children);
            } else if constexpr(std::is_same_v<T,Mechanic>) {
                useMechanic(s,b,op.skill,ev,children);
                deaths(s,b,ev,children);
            } else if constexpr(std::is_same_v<T,ZoneChange>) {
                changeZone(s,b,op,ev);
                deaths(s,b,ev,children);
            } else if constexpr(std::is_same_v<T,AddCard>) {
                auto& p=s.players.at(op.side);
                if(p.hand.size()<handCap) p.hand.push_back(p.fresh(op.card));
            } else if constexpr(std::is_same_v<T,Ask>) s.pending=op.request;
            else if constexpr(std::is_same_v<T,Skill>) {
                cause={op.card,op.source?op.source:leader(op.side),s.steps};
                if(b.cards.at(op.card).script!="none") ev.push_back({"cast",cause.origin,op.target,op.card});
                cast(s,b,op,children);
            }
            else if constexpr(std::is_same_v<T,Advance>) {
                s.phase=op.phase;
                if(op.phase==Phase::TurnEnd) {
                    triggers(s,b,s.active,"end",children);
                    for(int i=0;i<s.players[s.active].endBurn;++i) children.emplace_back(Damage{{{leader(1-s.active),3}}});
                    notify(s,b,children,"eachEnd",s.active,leader(s.active));
                    for(auto& u:s.players[s.active].board) if((u.flags&Frozen) && u.ready) {
                        u.flags&=~Frozen; ev.push_back({"status_remove",0,u.id,Frozen});
                    }
                    children.emplace_back(Expire{s.active});
                    children.emplace_back(Advance{Phase::TurnStart});
                } else if(op.phase==Phase::TurnStart) {
                    if(s.turn++) s.active=1-s.active;
                    auto& p=s.players[s.active];
                    p.crystals=std::min(p.crystals+1,manaCap);
                    p.locked=std::min(p.crystals,std::exchange(p.overload,0));
                    p.mana=p.crystals-p.locked;
                    p.played=0;
                    p.beastLast=std::exchange(p.beastTurn,false);
                    for(auto& seat:s.players) seat.fallen.clear();
                    p.previousSpells=std::move(p.spells); p.spells.clear();
                    for(auto card:p.returns) children.emplace_back(AddCard{s.active,card});
                    p.returns.clear();
                    p.attacked=false;
                    p.swings=0;
                    p.usedPower=false;
                    for(auto& u:p.board) {
                        if(u.cooldown>0) --u.cooldown;
                        u.ready=!u.cooldown; u.attacks=0; u.fresh=false;
                        if(u.sleep && !--u.sleep) {u.fresh=true; ev.push_back({"awaken",u.id,0,u.card});}
                    }
                    for(auto& seat:s.players) for(auto& u:seat.board) if(u.weakenUntil && u.weakenUntil<=s.turn) u.weaken=u.weakenUntil=0;
                    ev.push_back({"turn",leader(s.active),0,s.turn});
                    expireEffects(s,ev,true);
                    deaths(s,b,ev,children);
                    children.emplace_back(Draw{s.active});
                    triggers(s,b,s.active,"start",children);
                    notify(s,b,children,"eachStart",s.active,leader(s.active));
                    children.emplace_back(Advance{Phase::Main});
                }
            }
        },a);
        if(auto skill=std::get_if<Skill>(&a)) adjustMagic(s,b,*skill,children);
        if(auto mechanic=std::get_if<Mechanic>(&a)) adjustMagic(s,b,mechanic->skill,children);
        refreshAuras(s,b);
        for(auto i=first;i<ev.size();++i) {
            auto& e=ev[i];
            e.batch=s.steps;
            if(!e.cause.id) e.cause=cause;
        }
        if(s.phase!=Phase::Finished)
            for(auto it=children.rbegin();it!=children.rend();++it) s.queue.push_back({std::move(*it),depth+1,cause});
    }
}
}
