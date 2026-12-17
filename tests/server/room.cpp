#include "room/room.hpp"
#include "content/paths.hpp"
#include <gtest/gtest.h>
#include <deque>

namespace ember {
namespace {
using namespace std::chrono_literals;

struct Client final:Peer {
    std::vector<wire::Reply> packets;
    bool closed=false;
    void close() override {closed=true;}
    void send(std::string bytes) override {
        ASSERT_TRUE(packets.emplace_back().ParseFromString(bytes));
    }
};

struct DelayedExchange final:MatchGateway {
    struct Pending {net::any_io_executor owner; Admission accept;};
    std::deque<Pending> pending;
    void redeem(std::string,int,std::string,net::any_io_executor owner,Admission accept) override {
        pending.push_back({owner,std::move(accept)});
    }
    void complete(const Bundle& b,std::string user) {
        ASSERT_FALSE(pending.empty());
        auto [owner,accept]=std::move(pending.front());
        pending.pop_front();
        net::post(owner,[accept=std::move(accept),&b,user] {
            accept(EntryTicket{user,"deck",b.roster.version,1,b.roster.heroes.at(1).deck});
        });
    }
    void publish(const MatchResult&,net::any_io_executor,std::function<void()>) override {
        FAIL()<<"unexpected settlement";
    }
};

TEST(Room, DelayedTicketsCannotOverwriteAnOccupiedOrReleasedSeat) {
    const auto b=loadBundle(contentRoot());
    Metrics metrics;
    ai::Worker bots(1,metrics);
    Archive archive(std::filesystem::temp_directory_path(),metrics);
    net::io_context io;
    DelayedExchange gateway;
    RoomServices services{75s,90s,90s,metrics,bots,archive,gateway,100ms};
    bool released=false;
    auto room=std::make_shared<Room>(io,"123456",b,services,[&]{released=true;});
    auto pump=[&] {if(io.stopped()) io.restart(); io.poll();};
    auto enter=[&](wire::Op op) {
        auto peer=std::make_shared<Client>();
        wire::Request req;
        req.set_op(op);req.set_room(room->code);req.set_account(true);
        req.set_roster_version(b->roster.version);req.set_catalogue_version(b->catalogueVersion);
        room->receive(peer,std::move(req));
        pump();
        return peer;
    };
    auto host=enter(wire::CREATE);
    gateway.complete(*b,"host");pump();
    ASSERT_EQ(host->packets.size(),1);
    ASSERT_FALSE(host->packets.back().token().empty());
    auto cancelled=enter(wire::JOIN);
    auto busy=enter(wire::JOIN);
    ASSERT_EQ(busy->packets.size(),1);
    EXPECT_EQ(busy->packets.back().error(),"ROOM_BUSY");
    EXPECT_EQ(gateway.pending.size(),1);
    room->lost(cancelled);pump();
    auto late=enter(wire::JOIN);
    io.run_for(200ms);
    ASSERT_EQ(late->packets.size(),1);
    EXPECT_EQ(late->packets.back().error(),"TICKET_TIMEOUT");
    auto guest=enter(wire::JOIN);
    ASSERT_EQ(gateway.pending.size(),3);
    gateway.complete(*b,"cancelled");pump();
    EXPECT_TRUE(cancelled->packets.empty());
    EXPECT_TRUE(guest->packets.empty());
    std::swap(gateway.pending[0],gateway.pending[1]);
    gateway.complete(*b,"correct");pump();
    ASSERT_EQ(guest->packets.size(),1);
    const auto id=guest->packets.back().match_id();
    ASSERT_FALSE(id.empty());
    gateway.complete(*b,"too late");pump();
    EXPECT_EQ(host->packets.size(),2);
    EXPECT_EQ(host->packets.back().match_id(),id);
    EXPECT_EQ(late->packets.size(),1);
    EXPECT_EQ(guest->packets.size(),1);
    EXPECT_EQ(metrics.active.load(),1);
    EXPECT_FALSE(released);
    bots.shutdown();
    archive.shutdown();
}
}
}
