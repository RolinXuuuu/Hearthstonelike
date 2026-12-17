#include "ai/search.hpp"
#include "content/load.hpp"
#include "content/paths.hpp"
#include "projection/projection.hpp"
#include "replay/snapshot.hpp"
#include "replay/record.hpp"
#include "support/digest.hpp"
#include <pcg_random.hpp>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>
#include <algorithm>

using namespace ember;
namespace {
struct Coverage {
    int games{},snapshots{},activations{},choices{};
    uint64_t commands{};
    std::map<std::array<int,2>,int> matches;
    std::map<int,int> powers;
    std::set<Id> cards;
    void merge(const Coverage& c) {
        games+=c.games; commands+=c.commands; snapshots+=c.snapshots;
        activations+=c.activations; choices+=c.choices;
        for(auto [key,n]:c.matches) matches[key]+=n;
        for(auto [key,n]:c.powers) powers[key]+=n;
        cards.insert(c.cards.begin(),c.cards.end());
    }
};
Deck constructed(const Bundle& b,int hero,pcg32& rng) {
    Deck choices,deck;
    for(const auto& [id,rule]:b.roster.cards) {
        if(!rule.allows(hero)) continue;
        choices.insert(choices.end(),rule.limit,id);
    }
    while(deck.size()<30 && !choices.empty()) {
        const auto i=rng(uint32_t(choices.size()));
        deck.push_back(choices[i]);
        choices[i]=choices.back(); choices.pop_back();
        if(!b.roster.valid(hero,deck,false)) deck.pop_back();
    }
    if(!b.valid(hero,deck)) throw std::runtime_error("cannot construct legal deck");
    return deck;
}
// Keep the observable columns independent of the binary snapshot layout. Each
// view already includes its own legal moves and has no room clock or token.
void traceStep(const State& s,const Bundle& b,int side,const Command& cmd,const Events& events) {
    std::ostringstream sequence;
    for(const auto& e:events)
        sequence<<int(e.type)<<','<<e.source<<','<<e.target<<','<<e.value<<','<<e.cause.card<<','
                <<e.cause.origin<<','<<e.cause.id<<','<<e.batch<<'\n';
    std::cout<<s.seed<<' '<<s.version<<' '<<side<<' '<<int(cmd.kind)<<','<<cmd.source<<','<<cmd.target
             <<','<<cmd.request<<','<<cmd.instance<<','<<cmd.position<<' '<<s.cursor<<' '<<digest(sequence.str());
    for(int seat:{0,1}) std::cout<<' '<<digest(project(s,b,seat,events).SerializeAsString());
    std::cout<<' '<<hash(s)<<'\n';
}
int game(const Bundle& b,const ai::Weights& w,uint64_t seed,int beam,const std::string& file={},Coverage* coverage=nullptr,bool draft=false,bool trace=false) {
    const auto& heroes=b.roster.heroes;
    auto hero=[&](uint64_t k){return std::next(heroes.begin(),k%heroes.size())->first;};
    const auto pair=seed?seed-1:0;
    const std::array<int,2> sides{hero(pair/heroes.size()),hero(pair)};
    auto decks=b.presets(sides[0],sides[1]);
    if(draft) {
        pcg32 picker(seed,91);
        for(int side:{0,1}) decks[side]=constructed(b,sides[side],picker);
    }
    State s=create(b,seed,sides,decks);
    Record record{seed,sides,decks,b.hash,b.roster.version,s.active};
    const bool audit=coverage || !file.empty() || trace;
    pcg32 rng(seed,72);
    while(s.phase!=Phase::Finished) {
        if(s.version>=1200) throw std::runtime_error("command limit");
        int side=s.actor();
        Command c;
        if(beam>=0) {
            auto obs=ai::observe(s,b,side,seed*8191+s.version);
            auto limits=ai::Limits{};
            if(beam!=side) limits.depth=1;
            c=ai::search(obs,b,w,limits).command;
        } else {
            const auto options=legal(s,b,side);
            if(options.empty()) throw std::runtime_error("stuck match");
            // Bias towards active moves without eliminating the pass branch.
            auto k=rng(uint32_t(options.size()));
            if(options[k].kind==Move::End && k>0 && rng(4)) k=rng(k);
            c=options[k];
        }
        if(coverage) {
            if(c.kind==Move::Power) ++coverage->powers[sides[side]];
            if(c.kind==Move::Activate) ++coverage->activations;
            if(c.kind==Move::Choose) ++coverage->choices;
            if(c.kind==Move::Play) {
                Id card=s.players[side].hand.at(c.source).card;
                if(b.roster.cards.contains(card)) coverage->cards.insert(card);
            }
        }
        Events events;
        const Id played=c.kind==Move::Play?s.players[side].hand.at(c.source).card:0;
        try {
            auto result=step(s,b,side,c);
            if(!result) throw std::runtime_error("invalid generated command at step "+std::to_string(s.version+1));
            s=std::move(result->state);
            if(audit) events=std::move(result->events);
            check(s,b);
        } catch(const std::exception& error) {
            throw std::runtime_error(std::string(error.what())+" move="+std::to_string(int(c.kind))+
                " played="+std::to_string(played)+" source="+std::to_string(c.source)+" target="+std::to_string(c.target));
        }
        if(audit && (s.version==1 || s.version%17==0 || s.prompt())) {
            auto copy=restore(snapshot(s));
            if(hash(copy)!=hash(s) || legal(copy,b,copy.actor())!=legal(s,b,s.actor()))
                throw std::runtime_error("bad snapshot at step "+std::to_string(s.version));
            if(coverage) ++coverage->snapshots;
            s=std::move(copy);
        }
        if(trace) traceStep(s,b,side,c,events);
        if(audit) record.append(s,side,c,beam<0?"random":beam==side?"beam":"greedy",events);
    }
    if(!file.empty()) {record.save(file); record=Record::load(file);}
    if(audit) {
        auto replay=record.play(b);
        if(replay.winner!=s.winner || hash(replay)!=hash(s)) throw std::runtime_error("outcome mismatch");
    }
    if(coverage) {
        ++coverage->games; ++coverage->matches[sides]; coverage->commands+=s.version;
    }
    return s.winner;
}
}
int main(int argc,char** argv) try {
    if(argc<3) throw std::invalid_argument("ember_sim fuzz|pairs|audit|draft|draft-ai N [workers] [firstSeed] | trace N [firstSeed] | record FILE [seed] | replay FILE [step] [snapshot] [bundle-root]");
    std::string mode=argv[1];
    const auto root=contentRoot(mode=="replay" && argc>=6 ? argv[5] : ".");
    const auto bundle=loadBundle(root);
    const auto& b=*bundle;
    if(mode=="replay") {
        auto s=Record::load(argv[2]).play(b,argc>=4?std::stoi(argv[3]):-1,true);
        if(argc>=5) {std::ofstream out(argv[4],std::ios::binary); out<<snapshot(s); if(!out) throw std::runtime_error("snapshot write failed");}
        std::cout<<"verified steps="<<s.version<<" winner="<<s.winner<<" hash="<<hash(s)<<'\n';
        return 0;
    }
    const auto weights=ai::Weights::load(root/"config/ai.json");
    if(mode=="trace") {
        const int count=std::stoi(argv[2]);
        const uint64_t first=argc>=4?std::stoull(argv[3]):1;
        if(count<1) throw std::invalid_argument("trace requires a positive game count");
        std::cout<<"seed step seat command cursor events seat0 seat1 state\n";
        for(int i=0;i<count;++i) game(b,weights,first+i,-1,{},nullptr,true,true);
        if(!std::cout.flush()) throw std::runtime_error("trace output failed");
        return 0;
    }
    if(mode=="record") {game(b,weights,argc>=4?std::stoull(argv[3]):42,-1,argv[2]);return 0;}
    const bool pairs=mode=="pairs" || mode=="draft-ai";
    const bool draft=mode=="draft" || mode=="draft-ai";
    const bool audit=pairs || draft || mode=="audit";
    if(!audit && mode!="fuzz") throw std::invalid_argument("unknown mode");
    const int n=std::stoi(argv[2]),workers=argc>=4?std::stoi(argv[3]):4;
    const uint64_t first=argc>=5?std::stoull(argv[4]):1;
    if(n<1 || workers<1 || workers>128) throw std::invalid_argument("invalid workload");
    std::atomic<int> next=0,done=0,wins=0,draws=0;
    std::atomic<bool> failed=false;
    std::mutex lock;
    Coverage total;
    auto t=std::chrono::steady_clock::now();
    std::vector<std::jthread> threads;
    for(int i=0;i<workers;i++) threads.emplace_back([&] {
        Coverage report;
        while(!failed) {
            int ix=next++;
            if(ix>=n) break;
            try {
                if(pairs) {
                    for(int beam:{0,1}) {
                        const int win=game(b,weights,first+ix,beam,{},&report,draft);
                        wins+=int(win==beam); draws+=int(win==2);
                    }
                } else game(b,weights,first+ix,-1,{},audit?&report:nullptr,draft);
                if(++done%std::max(1,n/10)==0) std::cout<<"completed="<<done.load()<<std::endl;
            } catch(const std::exception& e) {failed=true; std::cerr<<"seed="<<first+ix<<" "<<e.what()<<std::endl;}
        }
        std::lock_guard guard(lock);
        total.merge(report);
    });
    threads.clear();
    if(failed) return 1;
    if(audit) {
        if(draft) {
            for(const auto& [id,rule]:b.roster.cards)
                std::cout<<"card="<<id<<" played="<<total.cards.contains(id)<<'\n';
        }
        for(const auto& [heroes,count]:total.matches)
            std::cout<<"left="<<heroes[0]<<" right="<<heroes[1]<<" games="<<count<<'\n';
        for(const auto& [hero,uses]:total.powers) std::cout<<"hero="<<hero<<" powers="<<uses<<'\n';
        std::cout<<"verified_games="<<total.games<<" verified_steps="<<total.commands<<" restored="<<total.snapshots
                 <<" ordered_pairs="<<total.matches.size()<<" powers_used="<<total.powers.size()<<" cards_played="<<total.cards.size()
                 <<" activations="<<total.activations<<" choices="<<total.choices<<'\n';
        const auto classes=b.roster.heroes.size();
        if(total.games!=n*(pairs?2:1) || (first>0 && total.matches.size()!=std::min(size_t(n),classes*classes)))
            throw std::runtime_error("missing match coverage");
    }
    std::cout<<mode<<"="<<n<<" first="<<first<<" bundle="<<b.hash<<" seconds="<<std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count();
    if(pairs) std::cout<<" wins="<<wins<<" draws="<<draws<<" score="<<(wins+draws*0.5)/(2*n);
    std::cout<<std::endl;
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
