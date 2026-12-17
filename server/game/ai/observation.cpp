#include "ai/observation.hpp"
#include <algorithm>
#include <stdexcept>

namespace ember::ai {
Observation observe(const State& s,const Bundle& b,int side,uint64_t seed) {
    if(side<0 || side>1 || side!=s.actor() || s.phase==Phase::Finished || s.content!=b.hash)
        throw std::invalid_argument("cannot observe this position");
    State sim=s;
    sim.seed=seed;
    sim.cursor=0;
    auto shuffle=[&](auto& cards) {
        for(size_t i=cards.size();i>1;--i) std::swap(cards[i-1],cards[sim.random(uint32_t(i))]);
    };

    auto& opp=sim.players[1-side];
    Deck pool,secrets;
    for(const auto& [id,rule]:b.roster.cards) if(rule.allows(opp.faction)) {
        pool.insert(pool.end(),rule.limit,id);
        if(b.cards.at(id).kind=="secret") secrets.push_back(id);
    }
    if(pool.empty()) throw std::logic_error("empty simulation pool");
    // Generated cards can take the hidden zones beyond the original deck pool.
    size_t next=pool.size();
    auto sample=[&] {
        if(next==pool.size()) {shuffle(pool); next=0;}
        return pool[next++];
    };
    opp.nextInstance=1;
    for(auto& card:opp.hand) card=opp.fresh(sample());
    for(auto& card:opp.deck) card=sample();
    opp.inserted.clear();
    opp.lastDraw=0;
    if(!opp.secrets.empty()) {
        if(secrets.size()<opp.secrets.size()) for(const auto& [id,card]:b.cards)
            if(card.kind=="secret" && std::ranges::find(secrets,id)==secrets.end()) secrets.push_back(id);
        if(secrets.size()<opp.secrets.size()) throw std::logic_error("invalid secret count");
        shuffle(secrets);
        std::copy_n(secrets.begin(),opp.secrets.size(),opp.secrets.begin());
    }
    // The same hidden spell can also appear in the copy/recast histories.
    // Retain the public spell category, never the original secret identity.
    auto maskSecret=[&](Id& id) {
        if(id && b.cards.at(id).kind=="secret") id=secrets.empty()?0:secrets.front();
    };
    for(auto& play:opp.plays.entries) maskSecret(play.card);

    // Preserve generated-card membership, never real deck order or insertion indices.
    auto& own=sim.players[side];
    std::vector<std::pair<Id,bool>> known;
    known.reserve(own.deck.size());
    for(Id card:own.deck) known.emplace_back(card,false);
    for(int index:own.inserted) known.at(index).second=true;
    std::ranges::sort(known);
    shuffle(known);
    own.inserted.clear();
    for(size_t i=0;i<known.size();++i) {
        own.deck[i]=known[i].first;
        if(known[i].second) own.inserted.push_back(int(i));
    }
    return Observation(std::move(sim));
}
}
