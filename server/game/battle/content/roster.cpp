#include "roster.hpp"
#include <algorithm>

namespace ember {
bool DeckRule::allows(int hero) const {
    return std::ranges::find(classes,0)!=classes.end() || std::ranges::find(classes,hero)!=classes.end();
}

bool Roster::valid(int hero, const std::vector<int32_t>& ids, bool complete) const {
    if(!heroes.contains(hero) || ids.size()>30 || (complete && ids.size()!=30)) return false;
    std::map<int32_t,int> used;
    std::array<int,3> runes{};
    for(auto id:ids) {
        const auto it=cards.find(id);
        if(it==cards.end()) return false;
        const auto& rule=it->second;
        if(!rule.allows(hero) || ++used[id]>rule.limit) return false;
        for(std::size_t k=0;k<runes.size();++k) runes[k]=std::max(runes[k],rule.runes[k]);
    }
    return runes[0]+runes[1]+runes[2]<=3;
}
}
