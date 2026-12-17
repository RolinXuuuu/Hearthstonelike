#include "network/service.hpp"
#include "lobby/lobby.hpp"
#include <spdlog/spdlog.h>
#include <thread>
using namespace ember;
int main(int argc,char** argv) try {
    ListenOptions listen;
    LobbyOptions lobby;
    int threads=4;
    for(int i=1;i<argc;i+=2) {
        const std::string key=argv[i];
        if(i+1>=argc) throw std::invalid_argument("missing value: "+key);
        const std::string v=argv[i+1];
        if(key=="--bind") listen.bind=v;
        else if(key=="--port") listen.port=std::stoi(v);
        else if(key=="--metrics") listen.metrics=std::stoi(v);
        else if(key=="--threads") threads=std::stoi(v);
        else if(key=="--ai") lobby.ai=std::stoi(v);
        else if(key=="--turn") lobby.turn=std::stoi(v);
        else if(key=="--grace") lobby.grace=std::stoi(v);
        else if(key=="--cert") listen.cert=v;
        else if(key=="--key") listen.key=v;
        else if(key=="--versions") lobby.versions=v;
        else if(key=="--replays") lobby.replays=v;
        else if(key=="--outbox") lobby.outbox=v;
        else if(key=="--retain") lobby.retain=std::stoi(v);
        else if(key=="--exchange") lobby.exchange=v;
        else if(key=="--accounts-only" && (v=="0" || v=="1")) lobby.accountsOnly=v=="1";
        else throw std::invalid_argument(key);
    }
    if(listen.port<1 || listen.port>65535 || listen.metrics<0 || listen.metrics>65535 || listen.cert.empty()!=listen.key.empty() ||
       threads<1 || threads>128 || lobby.ai<1 || lobby.ai>128 || lobby.turn<1 || lobby.grace<1 || lobby.retain<1 || lobby.outbox.empty())
        throw std::invalid_argument("invalid server options");
    net::io_context io;
    net::signal_set shutdown(io,SIGINT,SIGTERM);
    shutdown.async_wait([&](auto,int){io.stop();});
    auto service=makeLobby(io,lobby);
    serve(io,service,listen);
    spdlog::info("{}://{}:{} threads={} ai={}",listen.cert.empty()?"ws":"wss",listen.bind,listen.port,threads,lobby.ai);
    std::vector<std::jthread> pool;
    for(int i=1;i<threads;i++) pool.emplace_back([&]{io.run();});
    io.run();
    pool.clear();
    // Workers may still post final completions. Join before io_context teardown.
    service->shutdown();
    return 0;
} catch(const std::exception& e) {spdlog::error("{}",e.what());return 1;}
