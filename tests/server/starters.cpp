#include "battle/core/game.hpp"
#include "battle/content/paths.hpp"
#include "projection/projection.hpp"
#include <gtest/gtest.h>
#include <algorithm>

using namespace ember;
namespace {
const Bundle& library() {
    static auto data=Bundle::load(contentRoot());
    return *data;
}
struct Table {
    const Bundle& b=library();
    State s;
    Player& me=s.players[0];
    Player& foe=s.players[1];
    Events events;
    explicit Table(int faction=1) {
        s.content=b.hash; s.phase=Phase::Main; s.turn=7;
        me.faction=faction; foe.faction=2;
        for(auto& p:s.players) {p.mana=p.crystals=10; p.deck=Deck(12,1000090);}
    }
    Id add(Player& owner,Id card,bool ready=true) {
        auto& c=b.cards.at(card);
        owner.board.push_back({s.nextId++,card,c.attack,c.health,c.health,c.flags,0,ready});
        return owner.board.back().id;
    }
    bool act(Command c) {
        if(!apply(s,b,s.actor(),c,&events)) return false;
        check(s,b);
        return true;
    }
    bool play(Id card,Id target=0) {
        me.hand={card}; me.mana=10;
        return act({Move::Play,0,target});
    }
    void resolveOne(Action action) {
        s.queue.push_back({std::move(action),0});
        resolve(s,b,events); check(s,b);
    }
};
}
TEST(Starters, AttackBudgetAndTargetRestrictions) {
    Table t;
    ASSERT_TRUE(t.play(1000281));
    auto id=t.me.board.front().id;
    auto guard=t.add(t.foe,1069542);
    auto hidden=t.add(t.foe,1069654);
    EXPECT_FALSE(t.act({Move::Attack,id,2}));
    EXPECT_FALSE(t.act({Move::Attack,id,hidden}));
    EXPECT_FALSE(t.play(1069501,hidden));
    ASSERT_TRUE(t.act({Move::Attack,id,guard}));
    EXPECT_EQ(t.s.find(id)->hp,2);
    EXPECT_FALSE(t.s.find(id)->flags&Shield);
    ASSERT_TRUE(t.play(1000051,id));
    ASSERT_TRUE(t.act({Move::Attack,id,guard}));
    EXPECT_FALSE(t.s.find(id)); EXPECT_FALSE(t.s.find(guard));
    auto bird=t.add(t.me,1000641);
    for(int i=0;i<2;++i) ASSERT_TRUE(t.act({Move::Attack,bird,2}));
    EXPECT_FALSE(t.act({Move::Attack,bird,2}));
    EXPECT_EQ(t.foe.hp,28);
    ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End}));
    ASSERT_TRUE(t.act({Move::Attack,bird,2}));
    ASSERT_TRUE(t.play(1000641));
    EXPECT_FALSE(t.act({Move::Attack,t.me.board.back().id,2}));
}
TEST(Starters, DeathCohortAndRebirth) {
    Table t(11);
    t.add(t.me,9001); auto a=t.add(t.me,1102228); auto b=t.add(t.me,1102228);
    auto last=t.add(t.me,1000090);
    t.me.board[1].attack=9;
    t.resolveOne(Damage{{{a,1},{b,1}}});
    ASSERT_EQ(t.me.board.size(),4);
    EXPECT_EQ(t.me.board.back().id,last);
    EXPECT_EQ(t.me.corpses,2);
    for(int i:{1,2}) {
        auto& u=t.me.board[i];
        EXPECT_EQ(u.attack,1); EXPECT_EQ(u.hp,1); EXPECT_GT(u.id,last); EXPECT_FALSE(u.flags&Reborn);
    }
    t.resolveOne(Damage{{{t.me.board[1].id,1},{t.me.board[2].id,1}}});
    EXPECT_EQ(t.me.board.size(),2); EXPECT_EQ(t.me.corpses,4);
}
TEST(Starters, DamageSourcesAndLifeSteal) {
    Table t(2);
    t.add(t.me,1000672); t.add(t.me,1000995);
    ASSERT_TRUE(t.play(1069501,2)); EXPECT_EQ(t.foe.hp,22);
    ASSERT_TRUE(t.act({Move::Power,0,2})); EXPECT_EQ(t.foe.hp,21);
    t.me.hp=10;
    auto victim=t.add(t.foe,1000757);
    ASSERT_TRUE(t.play(1078324,victim)); EXPECT_EQ(t.me.hp,10);
    ASSERT_TRUE(t.play(1078324,victim)); EXPECT_EQ(t.me.hp,18);
    ASSERT_TRUE(t.play(1069507));
    auto soldier=t.add(t.foe,1000090);
    ASSERT_TRUE(t.act({Move::Attack,1,soldier})); EXPECT_EQ(t.me.hp,16);
    ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End}));
    ASSERT_TRUE(t.act({Move::Attack,1,2})); EXPECT_EQ(t.me.hp,18); EXPECT_EQ(t.me.weapon,0);
}
TEST(Starters, AdjacencyAndEnrageAreLive) {
    Table t;
    auto id=t.add(t.me,1000045); auto gap=t.add(t.me,9001);
    auto wolf=t.add(t.me,1069668); auto right=t.add(t.me,9001);
    EXPECT_EQ(t.s.power(id),2); EXPECT_EQ(t.s.power(gap),2); EXPECT_EQ(t.s.power(right),2);
    t.resolveOne(Damage{{{gap,1},{id,1}}});
    EXPECT_EQ(t.s.power(id),6);
    t.resolveOne(Heal{id,1}); EXPECT_EQ(t.s.power(id),3);
    t.resolveOne(Status{wolf,Muted}); EXPECT_EQ(t.s.power(id),2); EXPECT_EQ(t.s.power(right),1);
}
