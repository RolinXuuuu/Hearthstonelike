#include "battle/core/commands.hpp"
#include "battle/core/resolution.hpp"
#include "battle/core/triggers.hpp"
#include <algorithm>

namespace ember {
Id reveal(State& s,const Bundle& b,int owner,const std::string& trigger,Id target,Events& ev) {
    auto& secrets=s.players[owner].secrets;
    const auto it=std::ranges::find_if(secrets,[&](Id id){return b.cards.at(id).trigger==trigger;});
    if(it==secrets.end()) return 0;
    const Id card=*it;
    if(!expose(s,b,owner,card,target,ev)) return 0;
    ev.back().cause={card,leader(owner),s.steps+1,owner};
    return card;
}

bool expose(State& s,const Bundle& b,int side,Id id,Id target,Events& ev) {
    auto& p=s.players[side];
    if(!std::erase(p.secrets,id)) return false;
    ev.push_back({EventKind::Reveal,leader(side),target,id});
    if(b.effect(p.weapon)=="secret_bow") ++p.durability;
    return true;
}

// Interruptions change the command itself. Each trap observes the previous trap's result.
bool intercept(State& s,const Bundle& b,int side,Command& c,Events& ev) {
    const int owner=1-side;
    auto& p=s.players[owner];
    const Deck order=p.secrets;
    auto run=[&](Action a){s.queue.push_back({std::move(a),0}); resolve(s,b,ev);};
    for(Id id:order) {
        const bool room=p.board.size()<fieldCap;
        const auto& card=b.cards.at(id);
        if(c.kind==Move::Play) {
            if(card.trigger=="counter" && expose(s,b,owner,id,leader(side),ev)) return true;
            if(card.effect=="redirect_spell" && room && s.find(c.target) && expose(s,b,owner,id,c.target,ev)) {
                c.target=s.nextId;
                run(Summon{owner,card.summons.at(0),0,false});
            }
            continue;
        }
        const bool face=c.target==leader(owner);
        const bool ally=std::ranges::find(p.board,c.target,&Unit::id)!=p.board.end();
        if(!face && !ally) continue;
        Deck redirect;
        if(card.effect=="misdirect" && face) {
            if(c.source>2) redirect.push_back(leader(side));
            for(const auto& seat:s.players) for(auto& u:seat.board)
                if(!u.absent() && u.id!=c.source) redirect.push_back(u.id);
        }
        if(!(face && card.trigger=="defend") && !(face && card.effect=="vaporize" && c.source>2) &&
           !(ally && room && (card.effect=="snake_trap" || card.effect=="oasis")) && !(card.effect=="defender" && room) &&
           !(card.effect=="return_attacker" && c.source>2) && redirect.empty()) continue;
        if(!expose(s,b,owner,id,c.source,ev)) continue;
        if(!redirect.empty()) c.target=redirect[s.random(uint32_t(redirect.size()))];
        else if(card.effect=="vaporize") run(ZoneChange{owner,ZoneOp::Destroy,c.source});
        else if(card.effect=="return_attacker") run(ZoneChange{owner,ZoneOp::Bounce,c.source,-2});
        else if(card.effect=="defender") {c.target=s.nextId; run(Summon{owner,card.summons.at(0),0,false});}
        else if(card.effect=="snake_trap") for(int i=0;i<3;++i) run(Summon{owner,card.summons.at(0),0,false});
        else if(card.effect=="oasis") run(Summon{owner,card.summons.at(0),0,false});
        else run(Skill{owner,id,0,c.source});
        if(s.phase==Phase::Finished || (c.source>2 && !s.find(c.source)) || (c.target>2 && !s.find(c.target))) return true;
    }
    return false;
}

void react(State& s,const Bundle& b,Reaction r,Events& ev,std::vector<Action>& out) {
    const int side=r.side;
    if(s.active==side) return;
    auto& p=s.players[side];
    auto& foe=s.players[1-side];
    const bool room=p.board.size()<fieldCap;
    const Id target=r.subject;
    const auto* unit=r.timing==Timing::PlayedUnit || r.timing==Timing::Retaliation?s.find(target):nullptr;
    for(Id id:p.secrets) {
        const auto& card=b.cards.at(id);
        if(r.timing==Timing::PlayedUnit && unit) {
            if(card.effect=="mirror" && room) out.emplace_back(Summon{side,unit->card,0,false,-1,false,false,0,0,0,target});
            else if(card.effect=="repentance") out.emplace_back(ZoneChange{side,ZoneOp::SetHealth,target,1});
            else if(card.effect=="snipe" || card.effect=="runes") {
                Damage hit{{{target,6}}};
                if(card.effect=="runes" && unit->hp<6 && !(unit->flags&(Shield|Immune)))
                    hit.hits.emplace_back(leader(1-side),6-unit->hp);
                out.emplace_back(std::move(hit));
            } else continue;
        } else if(r.timing==Timing::Death && room && card.effect=="redemption") {
            Summon rescue{side,target,0,false};
            rescue.rescue=true;
            out.emplace_back(rescue);
        } else if(r.timing==Timing::Retaliation && unit && card.effect=="reckoning")
            out.emplace_back(ZoneChange{side,ZoneOp::Destroy,target});
        else if(r.timing==Timing::Third && card.effect=="third_card" && room) out.emplace_back(Summon{side,card.summons.at(0),0,false});
        else if(r.timing==Timing::PlayedSpell && card.effect=="pressure" && std::ranges::any_of(foe.board,[](auto& u){return !u.absent();}))
            out.emplace_back(ZoneChange{side,ZoneOp::DestroyRandom});
        else continue;
        expose(s,b,side,id,r.timing==Timing::Death?0:target,ev);
        if(!p.secrets.empty()) out.emplace_back(r);
        return;
    }
}

void ActionResolver::operator()(const Reaction& op) {
    if(op.timing==Timing::TradeIn) {
        auto& deck=s.players[op.side].deck;
        s.players[op.side].insert(s.random(uint32_t(deck.size()+1)),op.subject,false);
    } else react(s,b,op,ev,children);
}
}
