#include "battle/core/game.hpp"
#include <sol/sol.hpp>
#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace ember {
namespace {
// One VM per worker. Compiled factories have an empty environment; skill locals
// and the context are rebuilt per cast. No Lua references escape to State.
struct Memory {
    size_t live=0, limit=16<<20;
    static void* alloc(void* ud,void* ptr,size_t old,size_t count) {
        auto& m=*static_cast<Memory*>(ud);
        if(!ptr) old=0;
        if(!count) { std::free(ptr); m.live-=old; return nullptr; }
        if(count>old && count-old>m.limit-std::min(m.live,m.limit)) return nullptr;
        void* res=std::realloc(ptr,count);
        if(res) m.live=m.live-old+count;
        return res;
    }
};
struct Invocation {
    State& state;
    const Bundle& b;
    Skill skill;
    std::vector<Action>& result;
    int query(const std::string& key) const {
        const auto& p=state.players[skill.side];
        if(key=="beast") return std::ranges::any_of(p.board,[&](const Unit& u){return b.cards.at(u.card).isRace("BEAST");});
        if(key=="hero_attack") return state.power(leader(skill.side));
        if(key=="weapon_attack") return state.weaponPower(skill.side);
        if(key=="armor") return p.armor;
        if(key=="hp") return p.hp;
        if(key=="foe_hand") return int(state.players[1-skill.side].hand.size());
        if(key=="slots") return fieldCap-int(p.board.size());
        if(key=="mana") return p.mana;
        if(key=="secrets") return int(p.secrets.size());
        if(key=="hand_dragon" || key=="hand_shadow") return std::ranges::any_of(p.hand,[&](const HandCard& slot){
            const auto& c=b.cards.at(slot.card);
            return key=="hand_dragon"?c.isRace("DRAGON"):c.school=="SHADOW";
        });
        if(key=="hand") return int(p.hand.size());
        if(key=="at_cap") return p.crystals>=manaCap;
        if(key=="combo") return p.played>1;
        if(key=="played") return p.played;
        if(key=="edge") return skill.edge;
        if(key=="corpses") return p.corpses;
        throw std::runtime_error("unknown skill query");
    }
    int inspect(Id id,const std::string& key) const {
        const auto& own=state.players[skill.side];
        if(key=="friendly") return id==leader(skill.side) || std::ranges::find(own.board,id,&Unit::id)!=own.board.end();
        if(key=="power") return state.power(id);
        const auto* u=state.find(id);
        const auto* hero=(id==1 || id==2)?&state.players[id-1]:nullptr;
        if(key=="frozen") return hero?hero->frozen:u && (u->flags&Frozen);
        if(key=="life") return hero?hero->hp:u?u->hp:0;
        if(key=="missing") return hero?hpCap-hero->hp:u?u->maxHp-u->hp:0;
        if(key.starts_with("race:")) return u && b.cards.at(u->card).isRace(key.substr(5));
        throw std::runtime_error("unknown entity query");
    }
    std::vector<int> units(const std::string& scope,Id anchor=0) const {
        std::vector<int> ids;
        for(int seat:{skill.side,1-skill.side}) {
            if((scope=="own" && seat!=skill.side) || (scope=="foe" && seat==skill.side)) continue;
            const auto& board=state.players[seat].board;
            for(int i=0;i<int(board.size());++i) {
                if(board[i].absent()) continue;
                if(scope=="adjacent" && !(i>0 && board[i-1].id==anchor) &&
                   !(i+1<int(board.size()) && board[i+1].id==anchor)) continue;
                ids.push_back(board[i].id);
            }
        }
        return ids;
    }
    template<class T> void ask(int step,int carry,std::vector<int> options,std::vector<std::string> labels={}) {
        if(options.empty() || step<=skill.step || step>12) throw std::runtime_error("invalid continuation");
        Skill next=skill;
        next.step=step; next.carry=carry; next.answer=0;
        result.emplace_back(Ask{T{Prompt{state.nextRequest++,next,std::move(options),std::move(labels)}}});
    }
    void emit(const std::string& op,int id,int n) {
        const bool reference=op=="summon" || op=="summon_foe" || op=="transform" || op=="equip" || op=="add";
        if(result.size()>=128 || n<0 || (!reference && n>1000000) || id<0) throw std::runtime_error("invalid action");
        int side=skill.side;
        const auto& card=b.cards.at(skill.card);
        auto damage=[&] {
            if(card.kind!="spell") return n;
            return n+state.spellPower(side);
        };
        if(op=="mechanic") result.emplace_back(Mechanic{skill});
        else if(op=="damage") result.emplace_back(Damage{{{id,damage()}},card.flags&LifeSteal?leader(side):0});
        else if(op=="kill_draw" || op=="survive_draw" || op=="kill_copy") {
            if(result.empty() || !std::holds_alternative<Damage>(result.back())) throw std::runtime_error("missing damage group");
            auto& batch=std::get<Damage>(result.back());
            batch.owner=side;
            batch.outcome=op=="kill_draw"?OnHit::DrawOnKill:op=="survive_draw"?OnHit::DrawOnSurvival:OnHit::CopyOnKill;
        } else if(op=="resume") {
            if(n<=skill.step || n>12) throw std::runtime_error("invalid resume step");
            Skill next=skill; next.step=n; result.emplace_back(next);
        }
        else if(op=="batch_hit") {
            if(result.empty() || !std::holds_alternative<Damage>(result.back()))
                result.emplace_back(Damage{{},card.flags&LifeSteal?leader(side):0});
            auto& batch=std::get<Damage>(result.back());
            if(batch.hits.size()>=2*fieldCap+2) throw std::runtime_error("target budget");
            batch.hits.emplace_back(id,damage());
        } else if(op=="missiles" || op=="unit_missiles" || op=="bombs" || op=="rain" || op=="random_foe" || op=="random_unit") {
            const bool single=op=="random_foe" || op=="random_unit";
            const Pool pool=op=="bombs"?Pool::Others:op=="rain"?Pool::Injured:
                (op=="unit_missiles" || op=="random_unit")?Pool::FoeUnits:Pool::Enemies;
            const int count=single?1:op=="rain"?n:damage();
            if(count>64 || result.size()+count>128) throw std::runtime_error("pulse budget");
            for(int i=0;i<count;++i) result.emplace_back(Pulse{side,pool,single?damage():1,
                pool==Pool::Others?skill.source:0,card.flags&LifeSteal?leader(side):0});
        }
        else if(op=="harvest") result.emplace_back(Damage{{{id,damage()}},0,-1,leader(side)});
        else if(op=="spend") result.emplace_back(Gain{side,Resource::Corpses,-n});
        else if(op=="bounce") result.emplace_back(ZoneChange{side,ZoneOp::Bounce,id,n});
        else if(op=="copy_hand") result.emplace_back(ZoneChange{side,ZoneOp::CopyHand});
        else if(op=="discard") result.emplace_back(ZoneChange{side,ZoneOp::Discard});
        else if(op=="hand_buff") result.emplace_back(ZoneChange{side,ZoneOp::HandBuff,0,n});
        else if(op=="guard_buff") result.emplace_back(ZoneChange{side,ZoneOp::HandBuff,Guard,n});
        else if(op=="steal") result.emplace_back(ZoneChange{side,ZoneOp::Steal,id});
        else if(op=="borrow") result.emplace_back(ZoneChange{side,ZoneOp::Borrow,id});
        else if(op=="temporary") result.emplace_back(ZoneChange{side,ZoneOp::Temporary,id,n});
        else if(op=="conceal") result.emplace_back(ZoneChange{side,ZoneOp::Conceal,id});
        else if(op=="doom") result.emplace_back(ZoneChange{side,ZoneOp::Doom,id});
        else if(op=="last_stand") result.emplace_back(ZoneChange{side,ZoneOp::LastStand});
        else if(op=="expose") result.emplace_back(ZoneChange{side,ZoneOp::Expose});
        else if(op=="legacy") {
            if(!n && !state.find(id)) return;
            Id token=n?n:state.find(id)->card;
            if(b.cards.at(token).kind!="unit" || b.cards.at(token).script=="pending") throw std::runtime_error("invalid legacy");
            result.emplace_back(ZoneChange{side,ZoneOp::Legacy,id,token});
        }
        else if(op=="destroy") result.emplace_back(ZoneChange{side,ZoneOp::Destroy,id});
        else if(op=="set_attack") result.emplace_back(ZoneChange{side,ZoneOp::SetAttack,id,n});
        else if(op=="set_health") result.emplace_back(ZoneChange{side,ZoneOp::SetHealth,id,n});
        else if(op=="swap") result.emplace_back(ZoneChange{side,ZoneOp::SwapStats,id});
        else if(op=="destroy_random") result.emplace_back(ZoneChange{side,ZoneOp::DestroyRandom});
        else if(op=="destroy_all") result.emplace_back(ZoneChange{side,ZoneOp::DestroyAll});
        else if(op=="destroy_units") result.emplace_back(ZoneChange{side,ZoneOp::DestroyUnits,id});
        else if(op=="cull") result.emplace_back(ZoneChange{side,ZoneOp::Cull,0,n});
        else if(op=="brawl") result.emplace_back(ZoneChange{side,ZoneOp::Brawl});
        else if(op=="discard_all") result.emplace_back(ZoneChange{side,ZoneOp::DiscardAll});
        else if(op=="heal") result.emplace_back(Heal{leader(side),n});
        else if(op=="restore") result.emplace_back(Heal{id,n});
        else if(op=="armor") result.emplace_back(Gain{side,Resource::Armor,n});
        else if(op=="hero_attack") result.emplace_back(Gain{side,Resource::Attack,n});
        else if(op=="mana") result.emplace_back(Gain{side,Resource::Mana,n});
        else if(op=="growth") result.emplace_back(Gain{side,Resource::Growth,n});
        else if(op=="corpse") result.emplace_back(Gain{side,Resource::Corpses,n});
        else if(op=="next_spell") result.emplace_back(Gain{side,Resource::SpellDiscount,n});
        else if(op=="next_demon") result.emplace_back(Gain{side,Resource::DemonDiscount,n});
        else if(op=="next_weapon") result.emplace_back(Gain{side,Resource::WeaponDiscount,n});
        else if(op=="next_combo") result.emplace_back(Gain{side,Resource::ComboDiscount,n});
        else if(op=="free_secret") result.emplace_back(Gain{side,Resource::SecretFree,0});
        else if(op=="free_spells") result.emplace_back(Gain{1-side,Resource::SpellsFree,0});
        else if(op=="spell_tax") result.emplace_back(Gain{1-side,Resource::SpellTax,n});
        else if(op=="equip") {
            if(b.cards.at(n).kind!="weapon") throw std::runtime_error("invalid weapon");
            result.emplace_back(Gain{side,Resource::Equip,n});
        } else if(op=="totem") {
            auto free=availableTotems(state.players[side]);
            if(!free.empty()) result.emplace_back(Summon{side,free[state.random(uint32_t(free.size()))],0,false});
        }
        else if(op.starts_with("pile:")) {
            static const std::map<std::string,PileOp> ops{{"copy",PileOp::CopyDeck},{"mill",PileOp::Mill},
                {"tutor",PileOp::Tutor},{"recruit",PileOp::Recruit},{"pull",PileOp::PullHand},
                {"clone",PileOp::CopyBoard},{"generate",PileOp::Generate},{"reforge",PileOp::Reforge},
                {"remove",PileOp::DestroyMinions}};
            auto sep=op.find(':',5);
            if(sep==std::string::npos || op.size()>64 || n<1 || n>handCap) throw std::runtime_error("invalid pile command");
            result.emplace_back(PileChange{side,ops.at(op.substr(5,sep-5)),op.substr(sep+1),n});
        } else if(op=="draw_discount") result.emplace_back(Draw{side,n});
        else if(op=="draw" || op=="foe_draw") {
            if(n>32) throw std::runtime_error("draw budget");
            for(int i=0;i<n;i++) result.emplace_back(Draw{op=="draw"?side:1-side});
        } else if(op=="wave" || op=="enemies" || op=="all_units" || op=="everyone") {
            Damage batch;
            const int amount=damage();
            for(int owner:{1-side,side}) {
                if(owner==side && op!="all_units" && op!="everyone") continue;
                if(op=="everyone" || op=="enemies") batch.hits.emplace_back(leader(owner),amount);
                for(auto& u:state.players[owner].board) if(!u.absent()) batch.hits.emplace_back(u.id,amount);
            }
            if(card.flags&LifeSteal) batch.drain=leader(side);
            result.emplace_back(std::move(batch));
        } else if(op=="attack") result.emplace_back(Modify{id,n,0});
        else if(op=="life") result.emplace_back(Modify{id,0,n});
        else if(op=="aura") result.emplace_back(Aura{skill.source,n});
        else if(op=="summon" || op=="summon_foe" || op=="transform") {
            if(b.cards.at(n).kind!="unit" || b.cards.at(n).script=="pending") throw std::runtime_error("invalid summon");
            if(op=="transform") result.emplace_back(Transform{id,n});
            else if(op=="summon_foe") result.emplace_back(Summon{1-side,n,0,false});
            else result.emplace_back(Summon{side,n,0,false,-1,false,false,0,0,skill.right});
        } else if(op=="add") {
            if(!b.cards.contains(n) || b.cards.at(n).kind=="power" || b.cards.at(n).script=="pending")
                throw std::runtime_error("invalid generated card");
            result.emplace_back(AddCard{side,n});
        } else if(op=="target") ask<ChooseTarget>(n,id,units("own"));
        else if(op=="discover") {
            Deck pool;
            for(auto& [cid,rule]:b.roster.cards) if(rule.allows(state.players[side].faction) && b.cards.at(cid).script!="pending") pool.push_back(cid);
            Deck options;
            while(options.size()<3 && !pool.empty()) {
                int k=state.random(uint32_t(pool.size()));
                options.push_back(pool[k]); pool.erase(pool.begin()+k);
            }
            ask<ChooseCard>(n,0,std::move(options));
        } else {
            static const std::map<std::string,int> flags{{"guard",Guard},{"shield",Shield},{"hidden",Hidden},{"freeze",Frozen},{"mute",Muted},
                {"windfury",Windfury},{"charge",Charge},{"immune",Immune},{"ephemeral",Ephemeral},
                {"poison",Poison},{"elusive",Elusive},{"spell_power",SpellPower}};
            result.emplace_back(Status{id,flags.at(op)});
        }
    }
};

// All capabilities cross this boundary as primitives. The script cannot access
// libraries, global tables, the engine object or the RNG implementation.
constexpr auto prelude=R"lua(
return function(emit, random, units, prototype, source, target, foe, step, answer, carry, value, count, ipairs, choose, effect, query, inspect)
    local _ENV <const> = nil
    local ctx = {source=source,target=target,foe=foe,self=3-foe,step=step,answer=answer,carry=carry}
    function ctx:restore(id,n) emit('restore',id,n) end
    function ctx:mechanic() emit('mechanic',0,0) end
    function ctx:armor(n) emit('armor',0,n) end
    function ctx:hero_attack(n) emit('hero_attack',0,n) end
    function ctx:mana(n) emit('mana',0,n) end
    function ctx:growth(n) emit('growth',0,n) end
    function ctx:corpse(n) emit('corpse',0,n) end
    function ctx:equip(id) emit('equip',0,id) end
    function ctx:totem() emit('totem',0,0) end
    function ctx:friendly_units() return units('own',0) end
    function ctx:enemy_units() return units('foe',0) end
    function ctx:all_units() return units('all',0) end
    function ctx:adjacent(id) return units('adjacent',id) end
    function ctx:hit(id,n) emit('batch_hit',id,n) end
    function ctx:after_hit(kind) emit(kind,0,0) end
    function ctx:resume(step) emit('resume',0,step) end
    function ctx:prototype(id) return prototype(id) end
    function ctx:sample(list, n)
        local out = {}
        for i=1,n do
            if #list == 0 then break end
            local k = random(#list) + 1
            out[i] = list[k]
            list[k] = list[#list]
            list[#list] = nil
        end
        return out
    end
    function ctx:damage(id,n) emit('damage',id,n) end
    function ctx:wave(n) emit('wave',0,n) end
    function ctx:area(scope,n) emit(scope,0,n) end
    function ctx:price(kind,n) emit(kind,0,n) end
    function ctx:has_beast() return query('beast') ~= 0 end
    function ctx:hand_size() return query('hand') end
    function ctx:resource(key) return query(key) end
    function ctx:stat(id,key) return inspect(id,key) end
    function ctx:has(id,key) return inspect(id,key) ~= 0 end
    function ctx:set_attack(id,n) emit('set_attack',id,n) end
    function ctx:set_health(id,n) emit('set_health',id,n) end
    function ctx:swap(id) emit('swap',id,0) end
    function ctx:at_cap() return query('at_cap') ~= 0 end
    function ctx:combo() return query('combo') ~= 0 end
    function ctx:outcast() return query('edge') ~= 0 end
    function ctx:harvest(id,n) emit('harvest',id,n) end
    function ctx:bounce(id,n) emit('bounce',id,n) end
    function ctx:copy_hand() emit('copy_hand',0,0) end
    function ctx:discard() emit('discard',0,0) end
    function ctx:hand_buff(n) emit('hand_buff',0,n) end
    function ctx:steal(id) emit('steal',id,0) end
    function ctx:temporary(id,n) emit('temporary',id,n) end
    function ctx:legacy(id,card) emit('legacy',id,card) end
    function ctx:destroy(id) emit('destroy',id,0) end
    function ctx:destroy_random() emit('destroy_random',0,0) end
    function ctx:destroy_all() emit('destroy_all',0,0) end
    function ctx:destroy_units(except) emit('destroy_units',except,0) end
    function ctx:cull(n) emit('cull',0,n) end
    function ctx:brawl() emit('brawl',0,0) end
    function ctx:discard_all() emit('discard_all',0,0) end
    function ctx:spend(n)
        if query('corpses') < n then return false end
        emit('spend',0,n)
        return true
    end
    function ctx:draw(n) emit('draw',0,n) end
    function ctx:foe_draw(n) emit('foe_draw',0,n) end
    function ctx:draw_discount(n) emit('draw_discount',0,n) end
    function ctx:guard_buff(n) emit('guard_buff',0,n) end
    function ctx:pile(op,filter,count) emit('pile:'..op..':'..filter,0,count or 1) end
    function ctx:heal(n) emit('heal',0,n) end
    function ctx:status(id,flag) emit(flag,id,0) end
    function ctx:modify_attack(id,n) emit('attack',id,n) end
    function ctx:modify_life(id,n) emit('life',id,n) end
    function ctx:aura(n) emit('aura',0,n) end
    function ctx:summon(card) emit('summon',0,card) end
    function ctx:summon_foe(card) emit('summon_foe',0,card) end
    function ctx:transform(id,card) emit('transform',id,card) end
    function ctx:add_card(card) emit('add',0,card) end
    function ctx:choose_card(next) emit('discover',0,next) end
    function ctx:choose_target(next,arg) emit('target',arg,next) end
    function ctx:choose_option(next,a,b) choose(next,a,b) end
    local module = (function()
)lua";

struct VM {
    Memory mem;
    std::unique_ptr<lua_State,decltype(&lua_close)> raw{lua_newstate(Memory::alloc,&mem),lua_close};
    sol::state_view lua{raw.get()};
    std::map<std::string,sol::protected_function> cache;
    std::string hash;
    static void stop(lua_State* L,lua_Debug*) { luaL_error(L,"skill instruction limit"); }
    explicit VM(const Bundle& b):hash(b.hash) {
        lua.open_libraries(sol::lib::base);
        for(auto& [name,src]:b.scripts) {
            if(src.size()>32768) throw std::runtime_error("skill too large: "+name);
            auto chunk=lua.load(std::string(prelude)+src+"\n end)()\n module.resolve(ctx,{value=value,count=count,effect=effect})\n end", "@"+name+".lua", sol::load_mode::text);
            if(!chunk.valid()) throw chunk.get<sol::error>();
            sol::protected_function make=chunk;
            sol::environment empty(lua,sol::create);
            sol::set_environment(empty,make);
            lua_sethook(raw.get(),stop,LUA_MASKCOUNT,30000);
            auto f=make();
            lua_sethook(raw.get(),nullptr,0,0);
            if(!f.valid() || f.get_type()!=sol::type::function) throw std::runtime_error("invalid skill: "+name);
            cache.emplace(name,f.get<sol::protected_function>());
        }
    }
    void run(Invocation& call) {
        const auto sk=call.skill;
        const auto& c=call.b.cards.at(sk.card);
        if(mem.live>(8<<20)) lua.collect_garbage();
        struct GuardScope {
            VM& vm;
            ~GuardScope() { lua_sethook(vm.raw.get(),nullptr,0,0); vm.mem.limit=16<<20; }
        } guard{*this};
        mem.limit=mem.live+(512<<10);
        lua_sethook(raw.get(),stop,LUA_MASKCOUNT,30000);
        auto res=cache.at(c.script)([&call](std::string op,int id,int n){call.emit(op,id,n);},
            [&call](uint32_t n){return call.state.random(n);},
            [&call](std::string scope,int anchor){return sol::as_table(call.units(scope,anchor));},
            [&call](int id){auto u=call.state.find(id); return u?u->card:0;},
            sk.source,sk.target,leader(1-sk.side),sk.step,sk.answer,sk.carry,c.value,c.count,lua["ipairs"],
            [&call](int step,std::string a,std::string b){
                if(a.size()>80 || b.size()>80 || call.result.size()>128) throw std::runtime_error("choice limit");
                call.ask<ChooseOption>(step,0,{1,2},{std::move(a),std::move(b)});
            },c.effect,[&call](std::string key){return call.query(key);},
            [&call](int id,std::string key){return call.inspect(id,key);});
        if(!res.valid()) {
            sol::error e=res;
            throw std::runtime_error("card="+std::to_string(c.id)+" bundle="+hash+" "+e.what());
        }
    }
};
}
void validate_scripts(const Bundle& b) {
    VM vm(b);
    for(const auto& [id,c]:b.cards) {
        if(c.script=="pending") continue;
        State s;
        s.players[0].board.push_back({3,9001,1,1,1});
        s.players[1].board.push_back({4,9001,1,1,1});
        std::vector<Action> effects;
        Invocation call{s,b,Skill{0,id,3,3},effects};
        vm.run(call);
    }
}
void cast(State& s,const Bundle& b,Skill skill,std::vector<Action>& out) {
    const auto& card=b.cards.at(skill.card);
    const auto& window=card.trigger;
    if(!skill.step && (card.script=="branches" || card.effect=="choice") && s.players[skill.side].has(1076287)) {
        skill.step=1;
        for(int answer:{1,2}) {skill.answer=answer; out.emplace_back(skill);}
        return;
    }
    if(window=="afterSpell" || window=="played" || window=="eachEnd" || window=="eachStart" || window=="heroAttack" ||
       window=="powerUsed" || window=="summoned" || window=="start" || window=="end" || window=="drew") {
        auto u=s.find(skill.source);
        if(skill.source>2 && (!u || u->card!=skill.card || (u->flags&Muted))) return;
    }
    thread_local std::array<std::unique_ptr<VM>,2> workers;
    if(!workers[0] || workers[0]->hash!=b.hash) {
        std::swap(workers[0],workers[1]);
        if(!workers[0] || workers[0]->hash!=b.hash) workers[0]=std::make_unique<VM>(b);
    }
    const auto start=out.size();
    Invocation call{s,b,skill,out};
    workers[0]->run(call);
    const auto& caster=s.players[skill.side];
    int multiplier=1;
    if(card.kind=="spell" || card.kind=="power")
        for(auto& u:caster.board) if(u.card==1000009 && !(u.flags&Muted)) multiplier*=2;
    for(auto i=start;i<out.size();++i) {
        auto& a=out[i];
        if(auto d=std::get_if<Damage>(&a)) for(auto& hit:d->hits) hit.second*=multiplier;
        if(auto pulse=std::get_if<Pulse>(&a)) pulse->amount*=multiplier;
        if(auto h=std::get_if<Heal>(&a)) {
            h->n*=multiplier;
            if(caster.has(1000237)) a=Damage{{{h->target,h->n}}};
        }
    }
}
}
