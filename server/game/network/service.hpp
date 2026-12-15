#pragma once
#include <utility>
#include <boost/asio.hpp>
#include <atomic>
#include <memory>
#include <string>
#include "game.pb.h"
namespace ember {
namespace net=boost::asio;
using Tcp=net::ip::tcp;
struct Peer {
    virtual ~Peer()=default;
    virtual void send(std::string bytes)=0;
    virtual void close()=0;
    std::string room;
};
using Link=std::shared_ptr<Peer>;
inline void reject(const Link& peer,const std::string& error) {
    wire::Reply msg;
    msg.set_error(error);
    peer->send(msg.SerializeAsString());
}
struct Service {
    virtual ~Service()=default;
    virtual void receive(std::shared_ptr<Peer>,wire::Request)=0;
    virtual void lost(std::shared_ptr<Peer>)=0;
    virtual std::string metrics()=0;
    virtual void shutdown()=0;
};
struct Options {
    std::string bind="127.0.0.1",cert,key,versions="content.current",replays="replays";
    int port=9071,metrics=9072,threads=4,ai=2,turn=75,grace=90;
};
void serve(net::io_context&,std::shared_ptr<Service>,const Options&);
}
