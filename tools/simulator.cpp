#include "ai/search.hpp"
#include "battle/content/paths.hpp"
#include "replay/record.hpp"
#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <mutex>
#include <thread>
#include <algorithm>

using namespace ember;
namespace {
int game(const Bundle& b,const ai::Weights& w,uint64_t seed,int beam,const std::string& file={}) {
    const auto& heroes=b.roster.heroes;
    auto hero=[&](uint64_t k){return std::next(heroes.begin(),k%heroes.size())->first;};
    const auto pair=seed?seed-1:0;
    const std::array<int,2> sides{hero(pair/heroes.size()),hero(pair)};
    auto decks=b.presets(sides[0],sides[1]);
    State s=create(b,seed,sides,decks);
    Record record{seed,sides,decks,b.hash,s.active};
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
        if(!apply(s,b,side,c)) throw std::runtime_error("invalid generated command");
        check(s,b);
        if(s.prompt() && rng(4)==0) {
            auto copy=restore(snapshot(s));
            if(hash(copy)!=hash(s)) throw std::runtime_error("bad snapshot");
            s=std::move(copy);
        }
        if(!file.empty()) record.append(s,side,c,beam<0?"random":beam==side?"beam":"greedy");
    }
    if(!file.empty()) { record.save(file); record.play(b); }
    return s.winner;
}
}
int main(int argc,char** argv) try {
    if(argc<3) throw std::invalid_argument("ember_sim fuzz|pairs N [workers] [firstSeed] | record FILE [seed] | replay FILE [step] [snapshot] [bundle-root]");
    std::string mode=argv[1];
    const auto root=contentRoot(mode=="replay" && argc>=6 ? argv[5] : ".");
    const auto bundle=Bundle::load(root);
    const auto& b=*bundle;
    if(mode=="replay") {
        auto s=Record::load(argv[2]).play(b,argc>=4?std::stoi(argv[3]):-1,true);
        if(argc>=5) {std::ofstream out(argv[4],std::ios::binary); out<<snapshot(s); if(!out) throw std::runtime_error("snapshot write failed");}
        std::cout<<"verified steps="<<s.version<<" winner="<<s.winner<<" hash="<<hash(s)<<'\n';
        return 0;
    }
    const auto weights=ai::Weights::load(root/"config/ai.json");
    if(mode=="record") {game(b,weights,argc>=4?std::stoull(argv[3]):42,-1,argv[2]);return 0;}
    const bool pairs=mode=="pairs";
    if(!pairs && mode!="fuzz") throw std::invalid_argument("unknown mode");
    const int n=std::stoi(argv[2]),workers=argc>=4?std::stoi(argv[3]):4;
    const uint64_t first=argc>=5?std::stoull(argv[4]):1;
    if(n<1 || workers<1 || workers>128) throw std::invalid_argument("invalid workload");
    std::atomic<int> next=0,done=0,wins=0,draws=0;
    std::atomic<bool> failed=false;
    auto t=std::chrono::steady_clock::now();
    std::vector<std::jthread> threads;
    for(int i=0;i<workers;i++) threads.emplace_back([&] {
        while(!failed) {
            int ix=next++;
            if(ix>=n) break;
            try {
                if(pairs) {
                    for(int beam:{0,1}) {
                        const int win=game(b,weights,first+ix,beam);
                        wins+=int(win==beam); draws+=int(win==2);
                    }
                } else game(b,weights,first+ix,-1);
                if(++done%std::max(1,n/10)==0) std::cout<<"completed="<<done.load()<<std::endl;
            } catch(const std::exception& e) {failed=true; std::cerr<<"seed="<<first+ix<<" "<<e.what()<<std::endl;}
        }
    });
    threads.clear();
    if(failed) return 1;
    std::cout<<mode<<"="<<n<<" first="<<first<<" bundle="<<b.hash<<" seconds="<<std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count();
    if(pairs) std::cout<<" wins="<<wins<<" draws="<<draws<<" score="<<(wins+draws*0.5)/(2*n);
    std::cout<<std::endl;
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
