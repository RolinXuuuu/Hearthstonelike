#include "worker.hpp"
#include "battle/content/paths.hpp"

namespace ember::ai {
Worker::Worker(int threads, Metrics& stats)
    :pool(threads), weights(Weights::load(contentRoot()/"config/ai.json")), metrics(stats) {}

void Worker::submit(Observation obs, std::shared_ptr<const Bundle> bundle,
                    boost::asio::any_io_executor owner, Completion done) {
    ++metrics.ai_pending;
    boost::asio::post(pool,[this, obs=std::move(obs), bundle=std::move(bundle), owner, done=std::move(done)] {
        Decision result;
        std::string error;
        const auto start=std::chrono::steady_clock::now();
        try { result=search(obs,*bundle,weights); }
        catch(const std::exception& e) {error=e.what();}
        const auto elapsed=std::chrono::steady_clock::now()-start;
        metrics.ai_us+=std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
        metrics.ai_nodes+=result.nodes;
        --metrics.ai_pending;
        // Only the room strand may inspect or change live game state.
        boost::asio::post(owner,[done,result,error,v=obs.sample.version]{done(v,result.command,error);});
    });
}
}
