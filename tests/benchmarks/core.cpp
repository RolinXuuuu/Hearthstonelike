#include <benchmark/benchmark.h>
#include "../server/driver.hpp"
#include "content/load.hpp"
#include "content/paths.hpp"
#include "ai/search.hpp"
using namespace ember;
namespace {
const auto b=loadBundle(contentRoot());
State field(int scenario) {
    auto s=create(*b,84,{1,2},b->presets(1,2));
    for(int side:{0,1}) apply(s,*b,side,{Move::Keep});
    s.active=0;
    s.players[0].mana=10;
    auto& owner=s.players[0];
    owner.hand.clear();
    for(Id id:{1076302,1076304,1000401,1000045}) owner.hand.push_back(owner.fresh(id));
    for(int i=0;i<(scenario==0?2:6);i++) for(auto& p:s.players) {
        int card=scenario==2?1069668:scenario==3?1069665:1000090;
        p.board.push_back({s.nextId++,card,2,scenario==3?1:3,3,0,true});
        if(scenario==2) p.board.back().mods.add(UnitMod::FriendlyAttackAura,{int(&p!=&owner),card,p.board.back().id});
    }
    return s;
}
void copyState(benchmark::State& timer) {
    auto s=field(int(timer.range(0)));
    for(auto _:timer) {auto copy=s; benchmark::DoNotOptimize(copy);}
}
void atomicDamage(benchmark::State& timer) {
    auto s=field(0); Events events;
    for(auto _:timer) {
        s.players[0].hp=hpCap; s.steps=0; events.clear();
        s.queue.push_back({Damage{{{1,2}}},0});resolve(s,*b,events);
        benchmark::DoNotOptimize(s);
    }
}
void luaSkill(benchmark::State& timer) {
    auto s=field(0);std::vector<Action> out;
    for(auto _:timer) { out.clear();cast(s,*b,{0,b->power(1).id,1},out);benchmark::DoNotOptimize(out); }
}
void simulation(benchmark::State& timer) {
    auto s=field(int(timer.range(0)));
    Command c{Move::Play,0,0,0,s.players[0].hand.front().instance};
    for(auto _:timer) {
        auto child=s;
        if(!apply(child,*b,0,c)) {timer.SkipWithError("unplayable benchmark card");break;}
        benchmark::DoNotOptimize(child);
    }
}
void planTurn(benchmark::State& timer) {
    auto obs=ai::observe(field(0),*b,0,9);
    for(auto _:timer) {auto d=ai::search(obs,*b); benchmark::DoNotOptimize(d);}
}
BENCHMARK(copyState)->DenseRange(0,3);
BENCHMARK(atomicDamage);
BENCHMARK(luaSkill);
BENCHMARK(simulation)->DenseRange(0,3);
BENCHMARK(planTurn)->Unit(benchmark::kMicrosecond)->UseRealTime();
}
BENCHMARK_MAIN();
