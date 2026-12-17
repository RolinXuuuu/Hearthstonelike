#include "metrics.hpp"
#include <algorithm>
#include <sstream>

namespace ember {
void Metrics::recordAction(uint64_t microseconds) {
    ++accepted;
    action_us+=microseconds;
    ++latency[std::lower_bound(bounds.begin(),bounds.end(),microseconds)-bounds.begin()];
}

std::string Metrics::render() const {
    std::ostringstream out;
    out<<"ember_matches "<<active<<"\nember_training "<<training<<"\nember_actions_total "<<accepted
       <<"\nember_rejected_total "<<rejected<<"\nember_match_faults_total "<<faults
       <<"\nember_ai_nodes_total "<<ai_nodes<<"\nember_ai_microseconds_total "<<ai_us<<"\nember_ai_pending "<<ai_pending<<'\n';
    out<<"ember_pending_results "<<pendingResults<<"\nember_oldest_result_seconds "<<oldestResultSeconds
       <<"\nember_delivery_failures_total "<<deliveryFailures<<"\nember_recovered_seats_total "<<recoveredSeats
       <<"\nember_quarantined_results_total "<<quarantinedResults<<"\nember_archive_failures_total "<<archiveFailures<<'\n';
    out<<"# TYPE ember_action_us histogram\n";
    uint64_t total=0;
    for(size_t i=0;i<latency.size();++i) {
        total+=latency[i];
        out<<"ember_action_us_bucket{le=\""<<(i==bounds.size()?"+Inf":std::to_string(bounds[i]))<<"\"} "<<total<<'\n';
    }
    out<<"ember_action_us_sum "<<action_us<<"\nember_action_us_count "<<total<<'\n';
    return out.str();
}
}
