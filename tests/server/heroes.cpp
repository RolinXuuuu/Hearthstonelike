#include "driver.hpp"
#include "content/load.hpp"
#include "content/paths.hpp"
#include "replay/snapshot.hpp"
#include "projection/projection.hpp"
#include "replay/record.hpp"
#include <gtest/gtest.h>
#include <algorithm>

using namespace ember;
namespace {
const Bundle& live() {
    static auto data=loadBundle(contentRoot());
    return *data;
}
State mainPhase(int hero) {
    const auto& b=live();
    auto s=create(b,73,{hero,hero},b.presets(hero,hero));
    for(int i:{0,1}) if(!apply(s,b,i,{Move::Keep})) throw std::logic_error("keep");
    return s;
}
bool canPower(const State& s) {
    auto options=legal(s,live(),s.active);
    return std::ranges::any_of(options,[](auto& c){return c.kind==Move::Power;});
}
}
TEST(Heroes, EveryOrderedOpening) {
    const auto& b=live();
    ASSERT_EQ(b.roster.heroes.size(),11);
    ASSERT_EQ(b.roster.cards.size(),673);
    for(int left=1;left<=11;left++) for(int right=1;right<=11;right++) {
        const uint64_t seed=11*(left-1)+right;
        SCOPED_TRACE(seed);
        auto decks=b.presets(left,right);
        auto s=create(b,seed,{left,right},decks);
        int first=s.active, second=1-first;
        Record log{seed,{left,right},decks,b.hash,b.roster.version,first};
        auto step=[&](int side,Command c) {
            Events events;
            ASSERT_TRUE(apply(s,b,side,c,&events));
            log.append(s,side,c,"test",events);
            check(s,b);
        };
        for(int i:{0,1}) {
            EXPECT_EQ(s.players[i].hp,30);
            EXPECT_EQ(s.players[i].hand.size(),i==first?3:4);
            EXPECT_EQ(legal(s,b,i).size(),i==first?8:16);
            EXPECT_TRUE(project(s,b,1-i,{}).players(i).hand().empty());
        }
        EXPECT_FALSE(apply(s,b,first,{Move::Keep,8}));
        step(second,{Move::Keep,15});
        step(first,{Move::Keep,7});
        EXPECT_EQ(s.players[first].hand.size(),4);
        ASSERT_EQ(s.players[second].hand.size(),5);
        EXPECT_EQ(s.players[second].hand.back().card,b.bonusMana);
        step(first,{Move::End});
        EXPECT_EQ(s.players[second].mana,1);
        step(second,{Move::End});
        step(first,{Move::End});
        step(second,{Move::Play,4,0,0,s.players[second].hand[4].instance});
        EXPECT_EQ(s.players[second].mana,3);
        EXPECT_EQ(s.players[second].crystals,2);
        EXPECT_EQ(hash(log.play(b)),hash(s));
    }
}
TEST(Heroes, CostsTargetsLimitsAndRefresh) {
    const auto& b=live();
    for(int hero=1;hero<=11;hero++) {
        SCOPED_TRACE(hero);
        auto s=mainPhase(hero);
        int side=s.active;
        auto& p=s.players[side]; auto& foe=s.players[1-side];
        const int cost=hero==10?1:2;
        p.mana=cost-1;
        EXPECT_FALSE(canPower(s));
        p.mana=10;
        p.hp=26;
        const auto hand=p.hand.size();
        auto before=hash(s);
        const auto target=hero==2?leader(1-side):hero==5?leader(side):0;
        EXPECT_FALSE(apply(s,b,side,{Move::Power,0,target?0:leader(side)}));
        EXPECT_FALSE(apply(s,b,side,{Move::Power,0,7777}));
        EXPECT_EQ(hash(s),before);
        ASSERT_TRUE(apply(s,b,side,{Move::Power,0,target}));
        EXPECT_EQ(p.mana,10-cost);
        EXPECT_FALSE(canPower(s));
        auto view=project(s,b,1-side,{});
        EXPECT_EQ(view.players(side).power_id(),b.power(hero).id);
        EXPECT_TRUE(view.players(side).power_used());
        switch(hero) {
        case 1: EXPECT_EQ(p.armor,2); break;
        case 2: EXPECT_EQ(foe.hp,29); break;
        case 3: EXPECT_EQ(foe.hp,28); break;
        case 4: ASSERT_EQ(p.board.size(),1); EXPECT_EQ(p.board.front().card,9001); EXPECT_FALSE(p.board.front().ready); break;
        case 5: EXPECT_EQ(p.hp,28); break;
        case 6: EXPECT_EQ(p.weaponAttack,1); EXPECT_EQ(p.durability,2); break;
        case 7: EXPECT_EQ(p.availableTotems(b.power(hero)).size(),3); break;
        case 8: EXPECT_EQ(p.hp,24); EXPECT_EQ(p.hand.size(),hand+1); break;
        case 9: EXPECT_EQ(p.armor,1); EXPECT_EQ(p.bonusAttack,1); break;
        case 10: EXPECT_EQ(p.bonusAttack,1); break;
        case 11: ASSERT_EQ(p.board.size(),1); EXPECT_TRUE(p.board.front().ready); break;
        }
        if(hero==6 || hero==9 || hero==10) {
            ASSERT_TRUE(apply(s,b,side,{Move::Attack,leader(side),leader(1-side)}));
            EXPECT_EQ(foe.hp,29);
            EXPECT_FALSE(apply(s,b,side,{Move::Attack,leader(side),leader(1-side)}));
            if(hero==6) EXPECT_EQ(p.durability,1);
        }
        EXPECT_EQ(hash(restore(snapshot(s))),hash(s));
        ASSERT_TRUE(apply(s,b,side,{Move::End}));
        EXPECT_EQ(p.bonusAttack,0);
        if(hero==11) { EXPECT_TRUE(p.board.empty()); EXPECT_EQ(p.corpses,1); }
        ASSERT_TRUE(apply(s,b,1-side,{Move::End}));
        EXPECT_TRUE(canPower(s));
        check(s,b);
    }
}
TEST(Heroes, TargetsAndSummonLimits) {
    const auto& b=live();
    for(int hero:{4,7,11}) {
        auto s=mainPhase(hero); auto& p=s.players[s.active];
        p.mana=10;
        for(int i=0;i<7;i++) p.board.push_back({s.nextId++,9001,1,1,1});
        EXPECT_FALSE(canPower(s));
        if(hero==7) {
            p.board.clear();
            for(auto id:b.power(hero).summons) p.board.push_back({s.nextId++,id,1,1,1});
            EXPECT_FALSE(canPower(s));
            p.board.pop_back();
            ASSERT_TRUE(apply(s,b,s.active,{Move::Power}));
            EXPECT_EQ(p.board.back().card,b.power(hero).summons.back());
        }
    }
    for(int hero:{2,5}) {
        auto s=mainPhase(hero); int side=s.active;
        s.players[side].mana=2;
        auto& foe=s.players[1-side];
        foe.board={{3,1000090,4,4,5,Hidden},{4,1000090,4,4,5}};
        s.nextId=5;
        EXPECT_FALSE(apply(s,b,side,{Move::Power,0,3}));
        ASSERT_TRUE(apply(s,b,side,{Move::Power,0,4}));
        EXPECT_EQ(s.find(4)->hp,hero==2?3:5);
    }
}
