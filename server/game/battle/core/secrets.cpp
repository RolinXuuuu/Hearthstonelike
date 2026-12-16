#include "battle/core/game.hpp"
#include <algorithm>

namespace ember {
bool expose(State& s,int side,Id id,Id target,Events& ev) {
    auto& p=s.players[side];
    if(!std::erase(p.secrets,id)) return false;
    ev.push_back({"reveal",leader(side),target,id});
    if(p.weapon==1001662) ++p.durability;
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
            if(card.trigger=="counter" && expose(s,owner,id,leader(side),ev)) return true;
            if(id==1000366 && room && s.find(c.target) && expose(s,owner,id,c.target,ev)) {
                c.target=s.nextId;
                run(Summon{owner,9310,0,false});
            }
            continue;
        }
        const bool face=c.target==leader(owner);
        const bool ally=std::ranges::find(p.board,c.target,&Unit::id)!=p.board.end();
        if(!face && !ally) continue;
        Deck redirect;
        if(id==1001091 && face) {
            if(c.source>2) redirect.push_back(leader(side));
            for(const auto& seat:s.players) for(auto& u:seat.board)
                if(!u.location() && u.id!=c.source) redirect.push_back(u.id);
        }
        if(!(face && card.trigger=="defend") && !(face && id==1000286 && c.source>2) &&
           !(ally && room && (id==1000455 || id==1120392)) && !(id==1000584 && room) &&
           !(id==1069604 && c.source>2) && redirect.empty()) continue;
        if(!expose(s,owner,id,c.source,ev)) continue;
        if(!redirect.empty()) c.target=redirect[s.random(uint32_t(redirect.size()))];
        else if(id==1000286) run(ZoneChange{owner,ZoneOp::Destroy,c.source});
        else if(id==1069604) run(ZoneChange{owner,ZoneOp::Bounce,c.source,-2});
        else if(id==1000584) {c.target=s.nextId; run(Summon{owner,9311,0,false});}
        else if(id==1000455) for(int i=0;i<3;++i) run(Summon{owner,9312,0,false});
        else if(id==1120392) run(Summon{owner,1000395,0,false});
        else run(Skill{owner,id,0,c.source});
        if(s.phase==Phase::Finished || (c.source>2 && !s.find(c.source)) || (c.target>2 && !s.find(c.target))) return true;
    }
    return false;
}

void react(State& s,const Bundle&,Reaction r,Events& ev,std::vector<Action>& out) {
    const int side=r.side;
    if(s.active==side) return;
    auto& p=s.players[side];
    auto& foe=s.players[1-side];
    const bool room=p.board.size()<fieldCap;
    const Id target=r.subject;
    const auto* unit=r.timing==Timing::PlayedUnit || r.timing==Timing::Retaliation?s.find(target):nullptr;
    for(Id id:p.secrets) {
        if(r.timing==Timing::PlayedUnit && unit) {
            if(id==1000195 && room) out.emplace_back(Summon{side,unit->card,0,false,-1,false,false,0,0,0,target});
            else if(id==1000232) out.emplace_back(ZoneChange{side,ZoneOp::SetHealth,target,1});
            else if(id==1000814 || id==1086235) {
                Damage hit{{{target,6}}};
                if(id==1086235 && unit->hp<6 && !(unit->flags&(Shield|Immune)))
                    hit.hits.emplace_back(leader(1-side),6-unit->hp);
                out.emplace_back(std::move(hit));
            } else continue;
        } else if(r.timing==Timing::Death && room && id==1000140) {
            Summon rescue{side,target,0,false};
            rescue.rescue=true;
            out.emplace_back(rescue);
        } else if(r.timing==Timing::Retaliation && unit && id==1104221)
            out.emplace_back(ZoneChange{side,ZoneOp::Destroy,target});
        else if(r.timing==Timing::Third && id==1111363 && room) out.emplace_back(Summon{side,9313,0,false});
        else if(r.timing==Timing::PlayedSpell && id==1126890 && std::ranges::any_of(foe.board,[](auto& u){return !u.location();}))
            out.emplace_back(ZoneChange{side,ZoneOp::DestroyRandom});
        else continue;
        expose(s,side,id,r.timing==Timing::Death?0:target,ev);
        if(!p.secrets.empty()) out.emplace_back(r);
        return;
    }
}
}
