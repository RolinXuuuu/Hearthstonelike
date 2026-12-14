#include "network/service.hpp"
#include "room/projection.hpp"
#include "ai/search.hpp"
#include "replay/record.hpp"
#include <openssl/rand.h>
#include <spdlog/spdlog.h>
#include <chrono>
#include <fstream>
#include <mutex>
#include <sstream>
#include <unordered_map>

namespace ember {
namespace {
using namespace std::chrono_literals;
using Clock=std::chrono::steady_clock;
using Link=std::shared_ptr<Peer>;
uint64_t entropy() {
    uint64_t value{};
    if(RAND_bytes(reinterpret_cast<unsigned char*>(&value),sizeof(value))!=1) throw std::runtime_error("entropy unavailable");
    return value;
}
std::string token() { return digest(std::to_string(entropy())+":"+std::to_string(entropy())); }
void reject(const Link& peer,const std::string& error) {
    wire::Reply msg;
    msg.set_error(error);
    peer->send(msg.SerializeAsString());
}
struct Seat {
    std::weak_ptr<Peer> link;
    std::string token;
    uint64_t seq=0;
    Clock::time_point expires=Clock::time_point::max();
};
struct Room {
    Room(net::io_context& io,std::shared_ptr<const Bundle> data):strand(net::make_strand(io)),timer(strand),bundle(std::move(data)) {}
    net::strand<net::io_context::executor_type> strand;
    net::steady_timer timer;
    std::shared_ptr<const Bundle> bundle;
    std::string code;
    std::array<Seat,2> seats;
    std::optional<State> state;
    Record log{};
    Clock::time_point deadline=Clock::now()+5min;
    uint64_t timerGeneration=0;
    bool bot=false,closed=false,thinking=false;
};
using Match=std::shared_ptr<Room>;
struct Lobby final:Service {
    net::io_context& io;
    Options opt;
    std::shared_ptr<const Bundle> current=Bundle::load(".");
    const ai::Weights weights=ai::Weights::load("config/ai.json");
    std::mutex gate;
    std::unordered_map<std::string,Match> table;
    std::atomic<uint64_t> accepted{},rejected{},ai_nodes{},ai_us{},ai_pending{},faults{},active{},training{},action_us{};
    std::array<std::atomic<uint64_t>,9> latency{};
    const std::array<int,8> bounds{100,250,500,1000,2000,5000,10000,20000};
    net::steady_timer poll;
    std::string loaded;
    net::thread_pool thinking,storage{1};
    Lobby(net::io_context& ctx,const Options& options):io(ctx),opt(options),poll(io),thinking(opt.ai) {
        std::filesystem::create_directories(opt.replays);
        refresh();
    }
    void shutdown() override { thinking.stop(); thinking.join(); storage.join(); }
    void refresh() {
        std::string path;
        std::getline(std::ifstream(opt.versions),path);
        if(path.empty()) path=".";
        if(path!=loaded) try {
            auto next=Bundle::load(path);
            spdlog::info("new rooms use {} ({})",next->hash,path);
            std::lock_guard lock(gate);
            current=std::move(next); loaded=path;
        } catch(const std::exception& e) { spdlog::error("content rejected: {}",e.what()); }
        poll.expires_after(2s);
        poll.async_wait([this](auto ec){if(!ec) refresh();});
    }
    Match lookup(const std::string& code) {
        std::lock_guard lock(gate);
        auto it=table.find(code);
        return it==table.end()?nullptr:it->second;
    }
    void send(const Match& r,int side,const Events& events={},bool welcome=false,const std::string& error="") {
        auto peer=r->seats[side].link.lock();
        if(!peer) return;
        wire::Reply reply;
        reply.set_room(r->code); reply.set_ack(r->seats[side].seq); reply.set_error(error);
        reply.set_content(r->bundle->hash); reply.set_training(r->bot);
        if(welcome) {reply.set_token(r->seats[side].token); catalogue(*r->bundle,reply);}
        if(r->state) {
            auto& v=*reply.mutable_view();
            v=project(*r->state,*r->bundle,side,events);
            v.set_remaining_ms(std::max(0,int(std::chrono::duration_cast<std::chrono::milliseconds>(r->deadline-Clock::now()).count())));
            for(int i:{0,1}) v.mutable_players(i)->set_connected((r->bot && i==1) || !r->seats[i].link.expired());
        }
        peer->send(reply.SerializeAsString());
    }
    void remove(const Match& r) {
        r->closed=true; r->timer.cancel();
        std::lock_guard lock(gate);
        table.erase(r->code);
        if(r->state) { --active; if(r->bot) --training; }
    }
    void archive(const Match& r) {
        const auto file=std::filesystem::path(opt.replays)/(r->code+"-"+std::to_string(entropy())+".json");
        net::post(storage,[log=std::move(r->log),file] {
            try { log.save(file); } catch(const std::exception& e) {spdlog::error("replay: {}",e.what());}
        });
    }
    void fault(const Match& r,const std::string& what) {
        ++faults;
        spdlog::error("room={} content={} failure={}",r->code,r->bundle->hash,what);
        for(auto& seat:r->seats) if(auto peer=seat.link.lock()) reject(peer,"MATCH_FAULT");
        archive(r); remove(r);
    }
    void schedule(const Match& r) {
        if(r->closed) return;
        r->timer.expires_at(std::min({r->deadline,r->seats[0].expires,r->seats[1].expires}));
        r->timer.async_wait([this,r,generation=++r->timerGeneration](auto ec){
            if(ec || r->closed || generation!=r->timerGeneration) return;
            if(!r->state) {if(auto p=r->seats[0].link.lock()) reject(p,"ROOM_EXPIRED"); remove(r); return;}
            for(int i:{0,1}) if(r->seats[i].expires<=Clock::now()) { action(r,i,{Move::Concede},"disconnect"); return; }
            auto& s=*r->state;
            const int who=s.actor();
            const Command fallback=s.phase==Phase::Mulligan?Command{Move::Keep}:s.prompt()?legal(s,*r->bundle,who).at(0):Command{Move::End};
            action(r,who,fallback,"timeout");
        });
        if(!r->bot || r->thinking || !r->state || r->state->actor()!=1) return;
        r->thinking=true; ++ai_pending;
        auto obs=ai::observe(*r->state,*r->bundle,1,entropy());
        net::post(thinking,[this,r,obs=std::move(obs)] {
            ai::Decision result;
            auto t=Clock::now();
            std::string error;
            try { result=ai::search(obs,*r->bundle,weights); }
            catch(const std::exception& e) {error=e.what();}
            ai_us+=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-t).count();
            ai_nodes+=result.nodes; --ai_pending;
            net::post(r->strand,[this,r,result,error,v=obs.sample.version] {
                r->thinking=false;
                if(r->closed) return;
                if(v!=r->state->version) {schedule(r); return;}
                if(!error.empty()) {fault(r,error);return;}
                action(r,1,result.command,"beam");
            });
        });
    }
    void action(const Match& r,int side,Command c,const std::string& origin,uint64_t seq=0) {
        const auto t=Clock::now();
        auto& s=*r->state;
        Events ev;
        int turn=s.turn;
        try {
            if(!apply(s,*r->bundle,side,c,&ev)) {++rejected;send(r,side,{},false,"ILLEGAL");return;}
            r->log.append(s,side,c,origin);
        } catch(const std::exception& e) {fault(r,e.what());return;}
        if(seq) r->seats[side].seq=seq;
        if(turn!=s.turn) r->deadline=Clock::now()+std::chrono::seconds(opt.turn);
        for(int i:{0,1}) send(r,i,ev);
        ++accepted;
        auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-t).count();
        action_us+=elapsed;
        ++latency[std::lower_bound(bounds.begin(),bounds.end(),elapsed)-bounds.begin()];
        if(s.phase==Phase::Finished) {archive(r);remove(r);} else schedule(r);
    }
    void receive(Link peer,wire::Request req) override {
        if(req.protocol()!=1) {reject(peer,"PROTOCOL");return;}
        auto op=req.op();
        const bool fresh=op==wire::CREATE || op==wire::BOT;
        if((op==wire::ACT)!=!peer->room.empty()) {reject(peer,"SESSION");return;}
        Match r;
        if(fresh) {
            std::lock_guard lock(gate);
            if(table.size()>=10000) {reject(peer,"FULL");return;}
            r=std::make_shared<Room>(io,current);
            do {r->code=std::to_string(100000+entropy()%900000);} while(table.contains(r->code));
            table.emplace(r->code,r);
        } else r=lookup(op==wire::ACT?peer->room:req.room());
        if(!r) {reject(peer,"NO_ROOM");return;}
        // Peer membership is written only on its socket executor. A failed join
        // requires a new socket, so queued requests cannot change identity.
        peer->room=r->code;
        net::post(r->strand,[this,r,peer,req=std::move(req),fresh] {
            if(r->closed) {reject(peer,"NO_ROOM");return;}
            auto op=req.op();
            if(op==wire::ACT || op==wire::RESUME) {
                for(int side:{0,1}) {
                    auto& seat=r->seats[side];
                    if(op==wire::RESUME && !seat.token.empty() && req.token()==seat.token && seat.expires>Clock::now()) {
                        if(auto prev=seat.link.lock()) prev->close();
                        seat.link=peer; seat.expires=Clock::time_point::max(); seat.token=token();
                        send(r,side,{},true); send(r,1-side); schedule(r); return;
                    }
                    if(op!=wire::ACT || seat.link.lock()!=peer || !r->state) continue;
                    if(req.seq()<=seat.seq) {send(r,side);return;}
                    if(req.version()!=r->state->version || req.seq()!=seat.seq+1) {
                        ++rejected;send(r,side,{},false,"STALE");return;
                    }
                    const auto& cmd=req.command();
                    action(r,side,{Move(cmd.kind()),cmd.source(),cmd.target(),cmd.request()},"human",req.seq());return;
                }
                reject(peer,"SESSION"); return;
            }
            if(!fresh && (op!=wire::JOIN || r->state || r->seats[0].token.empty())) {reject(peer,"ROOM_BUSY");return;}
            Deck d(req.deck().begin(),req.deck().end());
            if(!r->bundle->valid(req.faction(),d)) { reject(peer,"DECK"); if(fresh) remove(r); return; }
            int side=fresh?0:1;
            r->log.decks[side]=std::move(d); r->log.factions[side]=req.faction();
            r->seats[side].link=peer; r->seats[side].token=token();
            if(op==wire::CREATE) {send(r,0,{},true);schedule(r);return;}
            if(op==wire::BOT) {
                r->bot=true; ++training;
                r->log.factions[1]=3-req.faction();
                r->log.decks[1]=r->bundle->presets[r->log.factions[1]-1];
            }
            ++active;
            r->log.seed=entropy(); r->log.content=r->bundle->hash;
            r->state=create(*r->bundle,r->log.seed,r->log.factions,r->log.decks);
            r->log.first=r->state->active;
            r->deadline=Clock::now()+std::chrono::seconds(opt.turn);
            send(r,0,{},fresh); send(r,1,{},true); schedule(r);
        });
    }
    void lost(Link peer) override {
        auto r=lookup(peer->room);
        if(!r) return;
        net::post(r->strand,[this,r,peer] {
            if(r->closed) return;
            for(int i:{0,1}) if(r->seats[i].link.lock()==peer) {
                r->seats[i].link.reset();
                r->seats[i].expires=Clock::now()+std::chrono::seconds(opt.grace);
                send(r,1-i); schedule(r);
            }
        });
    }
    std::string metrics() override {
        std::ostringstream out;
        out<<"ember_matches "<<active<<"\nember_training "<<training<<"\nember_actions_total "<<accepted
           <<"\nember_rejected_total "<<rejected<<"\nember_match_faults_total "<<faults
           <<"\nember_ai_nodes_total "<<ai_nodes<<"\nember_ai_microseconds_total "<<ai_us<<"\nember_ai_pending "<<ai_pending<<'\n';
        out<<"# TYPE ember_action_us histogram\n";
        uint64_t total=0;
        for(size_t i=0;i<latency.size();++i) {
            total+=latency[i];
            out<<"ember_action_us_bucket{le=\""<<(i==bounds.size()?"+Inf":std::to_string(bounds[i]))<<"\"} "<<total<<'\n';
        }
        out<<"ember_action_us_sum "<<action_us<<"\nember_action_us_count "<<total<<'\n';
        return out.str();
    }
};
}
std::shared_ptr<Service> rooms(net::io_context& io,const Options& opt) {return std::make_shared<Lobby>(io,opt);}
}
