#include "battle/engine.hpp"
#include "battle/core/commands.hpp"
#include <algorithm>
#include <utility>

namespace ember {
std::optional<Transition> step(const State& s,const Bundle& b,int side,Command c) {
    if(side<0 || side>1 || s.content!=b.hash || s.phase==Phase::Finished) return std::nullopt;
    if(c.kind==Move::Concede) {
        if(c!=Command{Move::Concede}) return std::nullopt;
    } else {
        const auto options=legal(s,b,side);
        if(std::ranges::find(options,c)==options.end()) return std::nullopt;
    }
    Transition result{s,{}};
    execute(result.state,b,side,c,result.events);
    return result;
}
}
