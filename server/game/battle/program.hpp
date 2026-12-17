#pragma once
#include "battle/model/actions.hpp"
#include "battle/model/rules.hpp"
#include <utility>

namespace ember {
struct State;

// Program adapters see only explicit inputs and a bounded set of operations.
// The engine alone owns the transition, random stream and resulting actions.
class EffectContext {
protected:
    EffectContext(const Bundle& b,Skill k):rules(b),skill(std::move(k)) {}
public:
    virtual ~EffectContext()=default;
    const Bundle& rules;
    const Skill skill;
    const Card& card() const {return rules.cards.at(skill.card);}
    virtual uint32_t random(uint32_t bound)=0;
    virtual Id prototype(Id id) const=0;
    virtual int query(const std::string& key) const=0;
    virtual int inspect(Id id,const std::string& key) const=0;
    virtual Deck units(const std::string& scope,Id anchor=0) const=0;
    virtual void choose(int step,std::string first,std::string second)=0;
    virtual void emit(const std::string& op,Id id=0,int n=0)=0;
};

// Validate a compiled program against a sample without publishing any effects.
void probe(const State&,const Bundle&,Skill);
}
