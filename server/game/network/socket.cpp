#include "service.hpp"
#include <boost/asio/ssl.hpp>
#include <boost/beast.hpp>
#include <boost/beast/ssl.hpp>
#include <deque>
#include <optional>
#include <spdlog/spdlog.h>

namespace ember {
namespace {
namespace beast=boost::beast;
namespace ws=beast::websocket;
namespace ssl=net::ssl;
using Error=boost::system::error_code;
using namespace std::chrono_literals;
template<class Stream>
struct Socket final:Peer,std::enable_shared_from_this<Socket<Stream>> {
    ws::stream<Stream> stream;
    beast::flat_buffer input;
    std::deque<std::string> output;
    std::shared_ptr<Service> service;
    bool closed=false;
    int count=0;
    std::chrono::steady_clock::time_point started=std::chrono::steady_clock::now();
    template<class... Args> Socket(std::shared_ptr<Service> service,Args&&... args):
        stream(std::forward<Args>(args)...),service(std::move(service)) {}
    void start() {
        if constexpr(std::is_same_v<Stream,Tcp::socket>) accept();
        else {
            auto timeout=std::make_shared<net::steady_timer>(stream.get_executor(),10s);
            timeout->async_wait([self=this->shared_from_this()](Error ec){if(!ec) self->stop();});
            stream.next_layer().async_handshake(ssl::stream_base::server,[self=this->shared_from_this(),timeout](Error ec){
                timeout->cancel(); if(ec) self->stop(); else self->accept();
            });
        }
    }
    void accept() {
        stream.binary(true);
        stream.read_message_max(4096);
        stream.set_option(ws::stream_base::timeout{10s,40s,true});
        stream.async_accept([self=this->shared_from_this()](Error ec){if(ec) self->stop(); else self->read();});
    }
    void read() {
        stream.async_read(input,[self=this->shared_from_this()](Error ec,size_t) {
            if(ec || !self->stream.got_binary()) return self->stop();
            const auto now=std::chrono::steady_clock::now();
            if(now-self->started>=1s) {self->started=now;self->count=0;}
            wire::Request req;
            if(++self->count>50 || !req.ParseFromString(beast::buffers_to_string(self->input.data()))) return self->stop();
            self->input.consume(self->input.size());
            self->service->receive(self,std::move(req));
            if(!self->closed) self->read();
        });
    }
    void send(std::string bytes) override {
        net::post(stream.get_executor(),[self=this->shared_from_this(),bytes=std::move(bytes)]() mutable {
            if(self->closed) return;
            if(self->output.size()>=64) return self->stop();
            self->output.push_back(std::move(bytes));
            if(self->output.size()==1) self->write();
        });
    }
    void write() {
        stream.async_write(net::buffer(output.front()),[self=this->shared_from_this()](Error ec,size_t){
            if(ec) return self->stop();
            self->output.pop_front(); if(!self->output.empty() && !self->closed) self->write();
        });
    }
    void close() override {net::post(stream.get_executor(),[self=this->shared_from_this()]{self->stop();});}
    void stop() {
        if(std::exchange(closed,true)) return;
        Error ec;
        beast::get_lowest_layer(stream).close(ec);
        service->lost(this->shared_from_this());
    }
};
struct Listener : std::enable_shared_from_this<Listener> {
    net::io_context& io;
    Tcp::acceptor port;
    std::shared_ptr<Service> service;
    std::optional<ssl::context> tls;
    bool stats;
    Listener(net::io_context& io,std::shared_ptr<Service> svc,const ListenOptions& opt,bool stats):io(io),
        port(io,{net::ip::make_address(opt.bind),static_cast<unsigned short>(stats?opt.metrics:opt.port)}),service(svc),stats(stats) {
        if(!stats && !opt.cert.empty()) {
            tls.emplace(ssl::context::tls_server);
            SSL_CTX_set_min_proto_version(tls->native_handle(),TLS1_2_VERSION);
            tls->use_certificate_chain_file(opt.cert);
            tls->use_private_key_file(opt.key,ssl::context::pem);
        }
    }
    void listen() {
        port.async_accept(net::make_strand(io),[self=shared_from_this()](Error ec,Tcp::socket sock){
            if(ec==net::error::operation_aborted) return;
            self->listen();
            if(ec) return;
            if(self->stats) {
                auto conn=std::make_shared<beast::tcp_stream>(std::move(sock));
                auto req=std::make_shared<beast::http::request<beast::http::empty_body>>();
                auto buf=std::make_shared<beast::flat_buffer>(4096);
                conn->expires_after(3s);
                beast::http::async_read(*conn,*buf,*req,[self,conn,req,buf](Error ec,size_t){
                    if(ec) return;
                    auto body=self->service->metrics();
                    auto data=std::make_shared<std::string>("HTTP/1.1 200 OK\r\nContent-Type: text/plain; version=0.0.4\r\nConnection: close\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body);
                    net::async_write(*conn,net::buffer(*data),[data,conn](Error,size_t){});
                });
            } else if(self->tls) std::make_shared<Socket<ssl::stream<Tcp::socket>>>(self->service,std::move(sock),*self->tls)->start();
            else std::make_shared<Socket<Tcp::socket>>(self->service,std::move(sock))->start();
        });
    }
};
}
void serve(net::io_context& io,std::shared_ptr<Service> service,const ListenOptions& opt) {
    std::make_shared<Listener>(io,service,opt,false)->listen();
    if(opt.metrics) std::make_shared<Listener>(io,service,opt,true)->listen();
}
}
