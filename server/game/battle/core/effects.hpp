#pragma once
#include "battle/state/state.hpp"
#include "battle/program.hpp"

namespace ember {
class Expansion final:public EffectContext {
    State& state;
    std::vector<Action>& result;
    template<class T> void ask(int step,int carry,Deck options,std::vector<std::string> labels={});
public:
    Expansion(State& s,const Bundle& b,Skill k,std::vector<Action>& out)
        :EffectContext(b,std::move(k)),state(s),result(out) {}
    uint32_t random(uint32_t bound) override { return state.random(bound); }
    Id prototype(Id id) const override {
        const auto* unit=state.find(id);
        return unit?unit->card:0;
    }
    int query(const std::string& key) const override;
    int inspect(Id id,const std::string& key) const override;
    Deck units(const std::string& scope,Id anchor=0) const override;
    void choose(int step,std::string first,std::string second) override;
    void emit(const std::string& op,Id id=0,int n=0) override;
};
}
