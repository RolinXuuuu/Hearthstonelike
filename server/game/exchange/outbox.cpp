#include "outbox.hpp"
#include "support/digest.hpp"
#include <boost/asio/executor_work_guard.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <boost/asio/post.hpp>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>
#ifdef _WIN32
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace ember {
namespace fs=std::filesystem;
namespace {
std::string readFile(const fs::path& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in) throw std::runtime_error("cannot read "+path.string());
    std::string bytes{std::istreambuf_iterator<char>(in),{}};
    if(in.bad() || bytes.size()!=fs::file_size(path)) throw std::runtime_error("incomplete read "+path.string());
    return bytes;
}

void publishFile(const fs::path& target,const std::string& bytes,bool durable) {
    fs::create_directories(target.parent_path());
    auto tmp=target;
    tmp.replace_extension(".tmp");
#ifdef _WIN32
    auto raw=_wfopen(tmp.c_str(),L"wb");
#else
    auto raw=std::fopen(tmp.c_str(),"wb");
#endif
    std::unique_ptr<std::FILE,decltype(&std::fclose)> file(raw,std::fclose);
    if(!raw || std::fwrite(bytes.data(),1,bytes.size(),raw)!=bytes.size() || std::fflush(raw))
        throw std::runtime_error("cannot write "+tmp.string());
    if(durable) {
#ifdef _WIN32
        if(_commit(_fileno(raw))) throw std::runtime_error("cannot commit "+tmp.string());
#else
        if(::fsync(::fileno(raw))) throw std::runtime_error("cannot sync "+tmp.string());
#endif
    }
    if(std::fclose(file.release())) throw std::runtime_error("cannot close "+tmp.string());
    fs::rename(tmp,target);
#ifndef _WIN32
    if(durable) {
        const int directory=::open(target.parent_path().c_str(),O_DIRECTORY|O_RDONLY);
        if(directory<0) throw std::runtime_error("cannot open outbox");
        const auto result=::fsync(directory);
        ::close(directory);
        if(result) throw std::runtime_error("cannot sync outbox");
    }
#endif
}
}

Outbox::Outbox(fs::path spool,fs::path shared,Metrics& metrics)
    :local(std::move(spool)),exchange(std::move(shared)),stats(metrics) {
    boost::asio::post(writer,[this]{tick();});
}

Outbox::~Outbox() { shutdown(); }

void Outbox::shutdown() {
    if(std::exchange(joined,true)) return;
    boost::asio::post(writer,[this] {
        stopping=true;
        timer.cancel();
    });
    writer.join();
    sender.join();
}

void Outbox::recover() {
    if(!fs::exists(local)) {recovered=true;return;}
    recovered=true;
    for(const auto& entry:fs::directory_iterator(local)) {
        if(!entry.is_regular_file() || entry.path().extension()!=".json") continue;
        const auto id=entry.path().stem().string();
        if(pending.contains(id)) continue;
        std::string data;
        try {data=readFile(entry.path());}
        catch(const std::exception& e) {
            ++stats.deliveryFailures;
            recovered=false;
            spdlog::error("unreadable local result {}: {}",id,e.what());
            continue;
        }
        const auto record=nlohmann::json::parse(data,nullptr,false);
        if(id.size()!=64 || id.find_first_not_of("0123456789abcdef")!=std::string::npos ||
           !record.contains("id") || record.at("id")!=id ||
           !record.contains("finished") || !record.at("finished").is_number_integer() ||
           record.at("finished").get<int64_t>()<=0) {
            ++stats.deliveryFailures;
            auto bad=entry.path();
            bad.replace_extension(".bad");
            std::error_code ec;
            fs::rename(entry.path(),bad,ec);
            if(ec) recovered=false;
            else ++stats.quarantinedResults;
            spdlog::error("corrupt local result {}: {}",id,ec ? ec.message() : "isolated");
            continue;
        }
        pending.emplace(id,Delivery{std::move(data),record.at("finished").get<int64_t>(),{}});
    }
}

// The sender never accesses the pending map. A stalled shared filesystem
// cannot prevent a later room from durably storing its result on local disk.
Outbox::Status Outbox::deliver(const std::string& id,const std::string& bytes) const {
    try {
        const auto name=id+".json";
        const auto file=local/name;
        const auto receipt=exchange/"receipts"/name;
        if(fs::exists(receipt) && readFile(receipt)==bytes) {
            fs::remove(file);
            fs::remove(receipt);
            return Status::Confirmed;
        }
        const auto rejected=exchange/"quarantine"/(name+"."+digest(bytes));
        if(fs::exists(rejected) && readFile(rejected)==bytes) {
            fs::rename(file,local/(id+".rejected"));
            spdlog::error("permanently rejected match {}, retained locally",id);
            return Status::Rejected;
        }
        const auto target=exchange/"results"/name;
        if(!fs::exists(target)) publishFile(target,bytes,false);
        return Status::Pending;
    } catch(const std::exception& e) {
        ++stats.deliveryFailures;
        spdlog::error("pending match {}: {}",id,e.what());
        return Status::Retry;
    }
}

void Outbox::advance(const std::string& id,Delivery& item) {
    if(item.sending || item.retry>std::chrono::steady_clock::now()) return;
    if(item.onStored) {
        try {publishFile(local/(id+".json"),item.bytes,true);}
        catch(const std::exception& e) {
            ++stats.deliveryFailures;
            spdlog::error("cannot persist match {}: {}",id,e.what());
            return;
        }
        std::exchange(item.onStored,{})();
    }
    item.sending=true;
    // Hold the writer alive until it has received this transfer's completion.
    auto guard=boost::asio::make_work_guard(writer.get_executor());
    boost::asio::post(sender,[this,id,bytes=item.bytes,guard=std::move(guard)] {
        const auto status=deliver(id,bytes);
        boost::asio::post(writer,[this,id,status] {
            auto it=pending.find(id);
            if(it==pending.end()) return;
            auto& item=it->second;
            item.sending=false;
            if(status==Status::Confirmed || status==Status::Rejected) {
                if(status==Status::Rejected) ++stats.quarantinedResults;
                pending.erase(it);
                stats.pendingResults=pending.size();
                if(pending.empty()) stats.oldestResultSeconds=0;
            } else if(status==Status::Retry) {
                item.failures=std::min(5,item.failures+1);
                item.retry=std::chrono::steady_clock::now()+std::chrono::seconds(1<<(item.failures-1));
            } else item.failures=0;
        });
    });
}

void Outbox::enqueue(std::string id,std::string data,int64_t finished,std::function<void()> onStored) {
    boost::asio::post(writer,[this,id=std::move(id),item=Delivery{std::move(data),finished,std::move(onStored)}]() mutable {
        auto [it,inserted]=pending.try_emplace(id,std::move(item));
        if(!inserted) { spdlog::error("duplicate outbox ID {}",id); return; }
        advance(id,it->second);
        stats.pendingResults=pending.size();
    });
}

void Outbox::tick() {
    if(stopping) return;
    if(!recovered) try { recover(); }
    catch(const std::exception& e) {
        ++stats.deliveryFailures;
        recovered=false;
        spdlog::error("outbox recovery: {}",e.what());
    }
    const auto now=std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    int64_t oldest=now;
    for(auto& [id,item]:pending) {
        advance(id,item);
        oldest=std::min(oldest,item.finished);
    }
    stats.pendingResults=pending.size();
    stats.oldestResultSeconds=now-oldest;
    timer.expires_after(std::chrono::seconds(1));
    timer.async_wait([this](auto ec){if(!ec) tick();});
}
}
