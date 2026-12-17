#pragma once
#include "match_gateway.hpp"
#include "outbox.hpp"

namespace ember {
class PlayerExchange final:public MatchGateway {
    const std::filesystem::path folder;
    Outbox outbox;
    boost::asio::thread_pool readers{2};
    std::optional<EntryTicket> take(const std::string& token,int op,const std::string& room) const;
public:
    PlayerExchange(const std::filesystem::path& path,const std::filesystem::path& spool,Metrics& stats)
        :folder(path),outbox(spool,path,stats) {}
    void redeem(std::string token,int op,std::string room,boost::asio::any_io_executor owner,Admission) override;
    void publish(const MatchResult&,boost::asio::any_io_executor owner,std::function<void()> done) override;
    void shutdown() {readers.join();outbox.shutdown();}
};
}
