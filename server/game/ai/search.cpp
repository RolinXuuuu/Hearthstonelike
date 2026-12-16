#include "ai/search.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <nlohmann/json.hpp>
#include <treesearchsolver/greedy.hpp>
#include <treesearchsolver/iterative_beam_search.hpp>

namespace ember::ai {
Weights Weights::load(const std::filesystem::path& file) {
    auto j=nlohmann::json::parse(std::ifstream(file));
    return {j.at("leader"),j.at("attack"),j.at("life"),j.at("guard"),j.at("shield"),j.at("hand"),j.at("relic"),j.at("mana")};
}
Observation observe(const State& s,const Bundle& b,int side,uint64_t seed) {
    if(side!=s.actor() || s.phase==Phase::Finished) throw std::invalid_argument("not actor");
    State sim=s;
    sim.seed=seed;
    sim.cursor=0;
    auto& opp=sim.players[1-side];
    Deck pool,secrets;
    for(auto& [id,rule]:b.roster.cards) if(rule.allows(opp.faction) && b.cards.at(id).script!="pending") {
        pool.insert(pool.end(),rule.limit,id);
        if(b.cards.at(id).kind=="secret" && b.cards.at(id).script!="pending") secrets.push_back(id);
    }
    auto shuffle=[&](Deck& d) {
        for(int i=int(d.size());i>1;--i) std::swap(d[i-1],d[sim.random(i)]);
    };
    shuffle(pool);
    int i=0;
    opp.nextInstance=1;
    for(auto& card:opp.hand) card=opp.fresh(pool.at(i++));
    for(auto& card:opp.deck) card=pool.at(i++);
    if(!opp.secrets.empty()) {
        // Copies from another class can add more secrets than the class pool contains.
        if(secrets.size()<opp.secrets.size()) for(const auto& [id,card]:b.cards)
            if(card.kind=="secret" && card.script!="pending" && std::ranges::find(secrets,id)==secrets.end()) secrets.push_back(id);
        shuffle(secrets);
        secrets.resize(opp.secrets.size());
        opp.secrets=std::move(secrets);
    }
    // Sort before shuffling: a fixed seed must not depend on the real draw order.
    auto& own=sim.players[side].deck;
    std::ranges::sort(own);
    shuffle(own);
    return {std::move(sim),side};
}
int score(const State& s,int side,const Weights& w) {
    if(s.winner>=0) return s.winner==2?0:s.winner==side?1000000:-1000000;
    auto value=[&](int x) {
        const auto& p=s.players[x];
        int v=(p.hp+p.armor)*w.leader+int(p.hand.size()+p.secrets.size())*w.hand+(p.relic!=0)*w.relic;
        v+=p.weaponAttack*p.durability*w.life+p.corpses-p.overload*w.mana;
        if(!p.attacked && !p.frozen) v+=p.bonusAttack*w.life;
        for(auto& u:p.board) {
            v+=s.power(u.id)*w.attack+u.hp*w.life;
            if(u.flags&Guard) v+=w.guard;
            if(u.flags&Shield) v+=w.shield;
            if(u.flags&Frozen) v-=s.power(u.id)*w.life;
            if(u.flags&Hidden) v+=w.guard;
        }
        return v;
    };
    return value(side)-value(1-side)-s.players[side].mana*w.mana;
}
namespace {
using Clock=std::chrono::steady_clock;
struct Branches {
    struct Node;
    using Ptr=std::shared_ptr<Node>;
    struct Node {
        State state;
        Command first{};
        int value=-2000000,level=0,seq=0;
        std::string key;
        std::vector<Ptr> children;
        size_t cursor=0;
        bool expanded=false;
    };
    struct NodeHasher {
        size_t operator()(const Ptr& n) const { return std::hash<std::string>{}(n->key); }
        bool operator()(const Ptr& a,const Ptr& b) const { return a->key==b->key; }
    };
    const Bundle& b;
    const Observation& obs;
    Weights weights;
    Limits limits;
    Clock::time_point until;
    mutable int nodes=0;
    mutable Ptr fallback;
    Ptr root() const { auto n=std::make_shared<Node>(); n->state=obs.sample; return n; }
    NodeHasher node_hasher() const { return {}; }
    bool comparable(const Ptr&) const {return true;}
    bool dominates(const Ptr& a,const Ptr& z) const {return a->value>=z->value;}
    bool equals(const Ptr& a,const Ptr& z) const {return a->key==z->key;}
    bool better(const Ptr& a,const Ptr& z) const {
        return a->value!=z->value ? a->value>z->value : a->seq<z->seq;
    }
    bool operator()(const Ptr& a,const Ptr& z) const {return better(a,z);}
    std::string display(const Ptr& p) const {return std::to_string(p->value);}
    bool bound(const Ptr&,const Ptr&) const {return nodes>=limits.nodes || Clock::now()>=until;}
    bool leaf(const Ptr& n) const {
        return n->level>=limits.depth || n->state.phase==Phase::Finished || n->state.actor()!=obs.side;
    }
    bool infertile(const Ptr& n) const {
        if(!n->expanded) {
            n->expanded=true;
            // TreeSearchSolver consumes at most width successors per expansion.
            // Score the full legal set before trimming so late lethal moves survive.
            for(auto c:legal(n->state,b,obs.side)) {
                if(nodes>0 && bound(n,n)) break;
                auto child=std::make_shared<Node>();
                child->state=n->state;
                if(!apply(child->state,b,obs.side,c)) continue;
                child->seq=++nodes;
                child->first=n->level?n->first:c;
                child->level=n->level+1;
                child->value=score(child->state,obs.side,weights);
                child->key=hash(child->state);
                if(!fallback || better(child,fallback)) fallback=child;
                n->children.push_back(std::move(child));
            }
            std::ranges::sort(n->children,[&](auto& a,auto& z){return better(a,z);});
        }
        return n->cursor>=n->children.size();
    }
    Ptr next_child(const Ptr& n) const { return n->children.at(n->cursor++); }
};
}
Decision search(const Observation& obs,const Bundle& b,const Weights& w,Limits lim) {
    auto until=Clock::now()+std::chrono::milliseconds(lim.millis);
    const auto& s=obs.sample;
    if(s.phase==Phase::Mulligan) {
        int mask=0;
        const auto& hand=s.players[obs.side].hand;
        for(int i=0;i<int(hand.size());++i) if(hand[i].cost(b.cards.at(hand[i].card))>=4) mask|=1<<i;
        return {{Move::Keep,mask}};
    }
    Branches tree{b,obs,w,lim,until};
    if(lim.depth==1) {
        treesearchsolver::Parameters<Branches> p;
        p.verbosity_level=0;
        treesearchsolver::greedy(tree,p);
    } else {
        treesearchsolver::IterativeBeamSearchParameters<Branches> p;
        p.minimum_size_of_the_queue=p.maximum_size_of_the_queue=lim.width;
        p.maximum_number_of_nodes=lim.nodes;
        p.verbosity_level=0;
        p.timer.set_time_limit(lim.millis/1000.0);
        treesearchsolver::iterative_beam_search(tree,p);
    }
    if(!tree.fallback) {
        if(lim.depth!=1) return search(obs,b,w,{1,1,64,3});
        return {legal(s,b,obs.side).at(0)};
    }
    return {tree.fallback->first,tree.nodes};
}
}
