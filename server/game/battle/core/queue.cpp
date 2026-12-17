#include "battle/core/board.hpp"
#include "battle/core/commands.hpp"
#include "battle/core/resolution.hpp"
#include <utility>

namespace ember {
void resolve(State& s,const Bundle& b,Events& ev) {
    while(!s.queue.empty() && !s.prompt() && s.phase!=Phase::Finished) {
        auto frame=std::move(s.queue.back());
        s.queue.pop_back();
        if(++s.steps>512 || frame.depth>64) throw std::runtime_error("resolution budget exceeded");

        const auto first=ev.size();
        ActionResolver current{s,b,ev,frame.depth,frame.cause,{}};
        std::visit(current,frame.action);
        refreshAuras(s,b);
        for(auto i=first;i<ev.size();++i) {
            auto& event=ev[i];
            event.batch=s.steps;
            if(!event.cause.id) event.cause=current.cause;
        }
        // The stack runs children in emission order before the next sibling.
        // A request suspends this exact stack, including its event provenance.
        if(s.phase!=Phase::Finished)
            for(auto it=current.children.rbegin();it!=current.children.rend();++it)
                s.queue.push_back({std::move(*it),frame.depth+1,current.cause});
    }
}
}
