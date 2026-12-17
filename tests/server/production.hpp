#pragma once
#include "driver.hpp"
#include "content/load.hpp"
#include "content/paths.hpp"
#include "replay/snapshot.hpp"
#include "projection/projection.hpp"
#include <gtest/gtest.h>
#include <algorithm>

namespace ember::production {
inline const Bundle& library() {
    static auto data=loadBundle(contentRoot());
    return *data;
}
struct Table {
    const Bundle& b;
    State s;
    Player& me=s.players[0];
    Player& foe=s.players[1];
    Events events;
    explicit Table(int faction=1,uint64_t seed=47,const Bundle& rules=library()):b(rules) {
        s.content=b.hash; s.phase=Phase::Main; s.turn=7; s.seed=seed;
        me.faction=faction; foe.faction=2;
        for(auto& p:s.players) {p.mana=p.crystals=10; p.deck=Deck(12,1000090);}
    }
    Id add(Player& p,Id card=1000090) {
        const auto& c=b.cards.at(card);
        p.board.push_back({s.nextId++,card,c.attack,c.health,c.health,c.flags,true});
        p.board.back().trait=c.trait; p.board.back().tribes=c.tribes;
        return p.board.back().id;
    }
    bool act(Command cmd) {
        auto before=snapshot(s);
        State other=restore(before);
        Events mirror;
        const int side=s.actor();
        if(!apply(s,b,side,cmd,&events)) { EXPECT_EQ(snapshot(s),before); return false; }
        check(s,b);
        EXPECT_TRUE(apply(other,b,side,cmd,&mirror));
        EXPECT_EQ(events,mirror);
        EXPECT_EQ(s.cursor,other.cursor);
        EXPECT_EQ(hash(s),hash(other));
        for(int seat:{0,1}) {
            EXPECT_EQ(legal(s,b,seat),legal(other,b,seat));
            EXPECT_EQ(project(s,b,seat,events).SerializeAsString(),
                      project(other,b,seat,mirror).SerializeAsString());
        }
        return true;
    }
    bool play(Id card,Id target=0,int position=-1,Deck rest={}) {
        const auto& def=b.cards.at(card);
        SCOPED_TRACE(def.name);
        me.mana=manaCap; me.hand={me.fresh(card)};
        for(Id extra:rest) me.hand.push_back(me.fresh(extra));
        const bool permanent=def.kind=="unit" || def.kind=="location";
        if(position<0) position=permanent?int(me.board.size()):0;
        Command cmd{Move::Play,0,target,0,me.hand.front().instance,position};
        int price=s.price(b,0,0).amount;
        auto stale=cmd; ++stale.instance;
        EXPECT_FALSE(act(stale));
        if(!act(cmd)) return false;
        EXPECT_EQ(me.mana,manaCap-price);
        EXPECT_FALSE(act(cmd));
        return true;
    }
    void one(Action a) {
        s.queue.push_back({std::move(a),0}); events.clear();
        auto other=restore(snapshot(s));
        Events mirror;
        resolve(s,b,events);
        resolve(other,b,mirror);
        check(s,b);
        EXPECT_EQ(events,mirror);
        EXPECT_EQ(s,other);
    }
    int count(EventKind type) const {
        return int(std::ranges::count(events,type,&Event::type));
    }
};
}
