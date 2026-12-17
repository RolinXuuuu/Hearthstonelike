#include "scripting/runtime.hpp"
#include <memory>
#include <sol/sol.hpp>
#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace ember {
namespace {
// Only bytecode built from the verified source is retained. Each call gets a fresh arena.
struct Memory {
    // Small allocations are reclaimed together at the end of one invocation.
    // Oversized or heavily reallocating calls fall back to the bounded heap.
    alignas(std::max_align_t) std::byte arena[64<<10];
    size_t used=0, live=0, limit=16<<20;
    bool owns(const void* ptr) const {
        return reinterpret_cast<uintptr_t>(ptr)-reinterpret_cast<uintptr_t>(arena)<sizeof(arena);
    }
    static void* alloc(void* ud,void* ptr,size_t old,size_t count) {
        auto& m=*static_cast<Memory*>(ud);
        if(!ptr) old=0; // Lua uses osize as a type tag for new objects.
        if(!count) {
            if(ptr && !m.owns(ptr))std::free(ptr);
            m.live-=old;
            return nullptr;
        }
        if(count>old && count-old>m.limit-std::min(m.live,m.limit)) return nullptr;
        void* next=nullptr;
        if(ptr && !m.owns(ptr)) next=std::realloc(ptr,count);
        else if(count<=old) next=ptr;
        else {
            constexpr size_t alignment=alignof(std::max_align_t);
            const size_t offset=(m.used+alignment-1)&~(alignment-1);
            if(count<=sizeof(m.arena)-offset) {
                next=m.arena+offset;
                m.used=offset+count;
            } else next=std::malloc(count);
            if(next && ptr)std::memcpy(next,ptr,old);
        }
        if(next) m.live=m.live-old+count;
        return next;
    }
};
// All capabilities cross this boundary as primitives. The script cannot access
// libraries, global tables, the engine object or the RNG implementation.
constexpr auto prelude=R"lua(
return function(emit, random, units, prototype, source, target, foe, step, answer, carry, value, count, choose, effect, query, inspect, outputs, ability)
    local _ENV <const> = nil
    local function item(t, i)
        i = i + 1
        if t[i] ~= nil then return i, t[i] end
    end
    local function ipairs(t) return item, t, 0 end
    local ctx = {source=source,target=target,foe=foe,self=3-foe,step=step,answer=answer,carry=carry}
    function ctx:restore(id,n) emit('restore',id,n) end
    function ctx:mechanic() emit('mechanic',0,0) end
    function ctx:armor(n) emit('armor',0,n) end
    function ctx:hero_attack(n) emit('hero_attack',0,n) end
    function ctx:mana(n) emit('mana',0,n) end
    function ctx:growth(n) emit('growth',0,n) end
    function ctx:corpse(n) emit('corpse',0,n) end
    function ctx:equip(id) emit('equip',0,id) end
    function ctx:outputs(kind) return outputs(kind) end
    function ctx:ability(id) return ability(id) end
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
    static void stop(lua_State* L,lua_Debug*) { luaL_error(L,"skill instruction limit"); }
};
struct Program final: SkillProgram {
    const std::string code;
    explicit Program(std::string compiled):code(std::move(compiled)) {}
    void expand(EffectContext& call) const override {
        VM vm;
        auto& lua=vm.lua;
        auto chunk=lua.load(code, "skill", sol::load_mode::binary);
        if(!chunk.valid()) throw chunk.get<sol::error>();
        sol::protected_function fn=chunk;
        const auto& sk=call.skill;
        const auto& c=call.card();
        if(!lua_checkstack(vm.raw.get(),32)) throw std::runtime_error("skill argument stack");
        vm.mem.limit=vm.mem.live+(512<<10);
        lua_sethook(vm.raw.get(),VM::stop,LUA_MASKCOUNT,30000);
        // Bind functions explicitly. GCC can give two lambdas with the same parameters
        // identical sol2 userdata names, mixing up query/outputs and prototype/ability.
        auto res=fn(
            sol::as_function([&call](std::string op,int id,int n){call.emit(op,id,n);}),
            sol::as_function([&call](uint32_t n){return call.random(n);}),
            sol::as_function([&call](std::string scope,int anchor){return sol::as_table(call.units(scope,anchor));}),
            sol::as_function([&call](int id){return call.prototype(id);}),
            sk.source,sk.target,leader(1-sk.side),sk.step,sk.answer,sk.carry,c.value,c.count,
            sol::as_function([&call](int step,std::string a,std::string b){
                call.choose(step,std::move(a),std::move(b));
            }),c.effect,
            sol::as_function([&call](std::string key){return call.query(key);}),
            sol::as_function([&call](int id,std::string key){return call.inspect(id,key);}),
            sol::as_function([&c](std::string kind){
                const Deck* values=kind=="summon"?&c.summons:kind=="enemy"?&c.enemySummons:
                    kind=="transform"?&c.transforms:
                    kind=="gain"?&c.offers:kind=="equip"?&c.equipment:kind=="legacy"?&c.legacy:nullptr;
                if(!values || values->empty()) throw std::invalid_argument("missing fixed output: "+kind);
                return sol::as_table(Deck(*values));
            }),
            sol::as_function([&call](int id){return std::string(call.rules.effect(call.prototype(id)));}));
        if(!res.valid()) {
            sol::error e=res;
            throw std::runtime_error("card="+std::to_string(c.id)+" bundle="+call.rules.hash+" "+e.what());
        }
    }
};
}
std::shared_ptr<const SkillProgram> compileScript(const std::string& name,const std::string& source) {
    if(source.size()>32768) throw std::runtime_error("skill too large: "+name);
    VM vm;
    auto chunk=vm.lua.load(std::string(prelude)+source+"\n end)()\n module.resolve(ctx,{value=value,count=count,effect=effect})\n end",
                           "@"+name+".lua",sol::load_mode::text);
    if(!chunk.valid()) throw chunk.get<sol::error>();
    sol::protected_function make=chunk;
    sol::environment empty(vm.lua,sol::create);
    sol::set_environment(empty,make);
    auto f=make();
    if(!f.valid() || f.get_type()!=sol::type::function) throw std::runtime_error("invalid skill: "+name);
    sol::protected_function fn=f.get<sol::protected_function>();
    const auto bytes=fn.dump();
    return std::make_shared<const Program>(std::string(reinterpret_cast<const char*>(bytes.data()),bytes.size()));
}

}
