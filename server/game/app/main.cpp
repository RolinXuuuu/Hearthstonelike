#include "network/service.hpp"
#include "lobby/lobby.hpp"
#include <spdlog/spdlog.h>
#include <thread>
using namespace ember;
int main(int argc,char** argv) try {
    Options opt;
    for(int i=1;i<argc;i+=2) {
        const std::string key=argv[i];
        if(i+1>=argc) throw std::invalid_argument("missing value: "+key);
        const std::string v=argv[i+1];
        if(key=="--bind") opt.bind=v;
        else if(key=="--port") opt.port=std::stoi(v);
        else if(key=="--metrics") opt.metrics=std::stoi(v);
        else if(key=="--threads") opt.threads=std::stoi(v);
        else if(key=="--ai") opt.ai=std::stoi(v);
        else if(key=="--turn") opt.turn=std::stoi(v);
        else if(key=="--grace") opt.grace=std::stoi(v);
        else if(key=="--cert") opt.cert=v;
        else if(key=="--key") opt.key=v;
        else if(key=="--versions") opt.versions=v;
        else if(key=="--replays") opt.replays=v;
        else throw std::invalid_argument(key);
    }
    if(opt.port<1 || opt.port>65535 || opt.metrics<0 || opt.metrics>65535 || opt.ai<1 || opt.ai>128 ||
       opt.threads<1 || opt.threads>128 || opt.cert.empty()!=opt.key.empty() || opt.turn<1 || opt.grace<1)
        throw std::invalid_argument("invalid server options");
    net::io_context io;
    net::signal_set shutdown(io,SIGINT,SIGTERM);
    shutdown.async_wait([&](auto,int){io.stop();});
    auto service=makeLobby(io,opt);
    serve(io,service,opt);
    spdlog::info("{}://{}:{} threads={} ai={}",opt.cert.empty()?"ws":"wss",opt.bind,opt.port,opt.threads,opt.ai);
    std::vector<std::jthread> pool;
    for(int i=1;i<opt.threads;i++) pool.emplace_back([&]{io.run();});
    io.run();
    pool.clear();
    // Workers may still post final completions. Join before io_context teardown.
    service->shutdown();
    return 0;
} catch(const std::exception& e) {spdlog::error("{}",e.what());return 1;}
