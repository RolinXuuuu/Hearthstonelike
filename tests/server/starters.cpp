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
TEST(Starters, BattlecryAndDeathrattleAreDifferentWindows) {
    Table t(11);
    ASSERT_TRUE(t.play(1080647)); EXPECT_EQ(t.me.hand.size(),1);
    t.resolveOne(Summon{0,1080647,0,false}); EXPECT_EQ(t.me.hand.size(),1);
    t.resolveOne(Damage{{{t.me.board[0].id,2},{t.me.board[1].id,2}}});
    EXPECT_EQ(t.me.hand.size(),3); EXPECT_EQ(t.me.corpses,2);
    ASSERT_TRUE(t.play(1069665)); EXPECT_TRUE(t.me.hand.empty());
    t.resolveOne(Damage{{{t.me.board.front().id,1}}}); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1069611)); EXPECT_FALSE(t.me.board.front().flags&Shield);
    EXPECT_FALSE(t.play(1069611));
    auto target=t.me.board.front().id;
    ASSERT_TRUE(t.play(1069611,target)); EXPECT_TRUE(t.s.find(target)->flags&Shield);
    for(auto [card,draws]:std::vector<std::pair<Id,int>>{{1000284,1},{1000308,1},{1069500,2},{1000630,4}}) {
        ASSERT_TRUE(t.play(card)); EXPECT_EQ(t.me.hand.size(),draws);
    }
}
TEST(Starters, AreaScopesAndSimultaneousLethal) {
    Table t;
    auto a=t.add(t.me,1000090); auto b=t.add(t.foe,1000090);
    t.me.hp=25;
    ASSERT_TRUE(t.play(1000447)); EXPECT_EQ(t.s.find(b)->hp,4); EXPECT_EQ(t.foe.hp,30);
    ASSERT_TRUE(t.play(1069532)); EXPECT_EQ(t.s.find(b)->hp,2); EXPECT_EQ(t.foe.hp,28);
    EXPECT_EQ(t.s.find(a)->hp,5);
    t.me.board.front().hp=3;
    ASSERT_TRUE(t.play(1069508)); EXPECT_EQ(t.me.hp,27); EXPECT_EQ(t.s.find(a)->hp,5); EXPECT_FALSE(t.s.find(b));
    ASSERT_TRUE(t.play(1080648)); EXPECT_EQ(t.foe.hp,26); EXPECT_EQ(t.me.hand.size(),1);
    t.add(t.foe,1000090);
    ASSERT_TRUE(t.play(1057847)); EXPECT_EQ(t.foe.hp,26); EXPECT_EQ(t.s.find(a)->hp,1);
    ASSERT_TRUE(t.play(1069502)); EXPECT_TRUE(t.foe.board.empty()); EXPECT_TRUE(t.s.find(a));
    t.me.hp=t.foe.hp=3;
    ASSERT_TRUE(t.play(1069519)); EXPECT_TRUE(t.me.board.empty()); EXPECT_EQ(t.s.winner,2);
}
TEST(Starters, TargetsModifiersAndConditionalDamage) {
    Table t;
    auto u=t.add(t.foe,1000090);
    EXPECT_FALSE(t.play(1069509,2));
    ASSERT_TRUE(t.play(1069521,u)); EXPECT_EQ(t.s.find(u)->hp,3);
    EXPECT_FALSE(t.play(1069521,u));
    ASSERT_TRUE(t.play(1000773,u)); EXPECT_EQ(t.s.find(u)->hp,5);
    ASSERT_TRUE(t.play(1000296,2)); EXPECT_EQ(t.foe.hp,27);
    auto pet=t.add(t.me,1001369);
    ASSERT_TRUE(t.play(1000296,2)); EXPECT_EQ(t.foe.hp,22);
    ASSERT_TRUE(t.play(1069511,pet)); EXPECT_EQ(t.s.power(pet),4); EXPECT_EQ(t.s.find(pet)->hp,6);
    EXPECT_TRUE(t.s.find(pet)->flags&Guard);
    ASSERT_TRUE(t.play(1000943,pet)); ASSERT_TRUE(t.play(1000070,pet));
    EXPECT_EQ(t.s.power(pet),11); EXPECT_EQ(t.s.find(pet)->maxHp,10);
    t.me.hp=10;
    ASSERT_TRUE(t.play(1000919,2)); EXPECT_EQ(t.me.hp,12);
    EXPECT_FALSE(t.play(1120459,2));
    ASSERT_TRUE(t.play(1120459,1)); EXPECT_EQ(t.me.hp,24); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1069707,1)); EXPECT_EQ(t.me.hp,29);
    ASSERT_TRUE(t.play(1000291)); EXPECT_EQ(t.me.hp,30);
    ASSERT_TRUE(t.play(1069636)); EXPECT_EQ(t.me.hp,27);
    ASSERT_TRUE(t.play(1076304,2)); EXPECT_EQ(t.me.armor,3);
    ASSERT_TRUE(t.play(1076302)); EXPECT_EQ(t.me.armor,8); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1069691,2)); EXPECT_EQ(t.me.hand.size(),1);
    t.me.hand={1069691,1000090}; t.me.mana=10;
    ASSERT_TRUE(t.act({Move::Play,0,2})); EXPECT_EQ(t.me.hand.size(),1);
}
TEST(Starters, GrowthChoiceAndTemporaryAttack) {
    Table t(9);
    t.me.crystals=6;
    ASSERT_TRUE(t.play(1001124)); EXPECT_EQ(t.me.crystals,7); EXPECT_EQ(t.me.mana,8);
    t.me.crystals=10;
    ASSERT_TRUE(t.play(1001124)); ASSERT_EQ(t.me.hand.size(),1); EXPECT_EQ(t.me.hand[0],9009);
    ASSERT_TRUE(t.act({Move::Play})); EXPECT_EQ(t.me.hand[0],1000090);
    ASSERT_TRUE(t.play(1069688)); ASSERT_TRUE(t.s.prompt());
    auto saved=restore(snapshot(t.s)); auto options=legal(t.s,t.b,0);
    ASSERT_EQ(options.size(),2);
    ASSERT_TRUE(t.act(options[0])); EXPECT_EQ(t.s.power(1),4);
    ASSERT_TRUE(apply(saved,t.b,0,options[1])); EXPECT_EQ(saved.players[0].armor,8); EXPECT_EQ(saved.power(1),0);
    ASSERT_TRUE(t.play(1069558)); EXPECT_EQ(t.s.power(1),6); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1059867)); EXPECT_EQ(t.s.power(1),14);
    ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.s.power(1),0);
}
TEST(Starters, ComboCountsCardsAndOutcastUsesOriginalSlot) {
    Table t(6);
    ASSERT_TRUE(t.act({Move::Power}));
    ASSERT_TRUE(t.play(1000904,2)); EXPECT_EQ(t.foe.hp,28);
    ASSERT_TRUE(t.play(1000904,2)); EXPECT_EQ(t.foe.hp,24);
    ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.me.played,0);
    ASSERT_TRUE(t.play(9008)); ASSERT_TRUE(t.play(1000904,2)); EXPECT_EQ(t.foe.hp,20);
    for(Id card:{1069683,1069684}) for(int slot:{0,1,2}) {
        Table h(10);
        h.me.hand={1000090,1000090,1000090}; h.me.hand[slot]=card;
        ASSERT_TRUE(h.act({Move::Play,slot}));
        EXPECT_EQ(h.me.hand.size(),2+(slot!=1)+(card==1069684));
    }
}
TEST(Starters, OverloadIsPublicAndClearsAfterOneTurn) {
    Table t(7);
    t.me.crystals=5;
    ASSERT_TRUE(t.play(1069625,2)); ASSERT_TRUE(t.play(1129849)); ASSERT_TRUE(t.play(1069627));
    EXPECT_EQ(t.me.overload,4); EXPECT_TRUE(t.me.board.back().flags&Guard);
    auto v=project(t.s,t.b,1,{}); EXPECT_EQ(v.players(0).overload(),4);
    ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.me.mana,2); EXPECT_EQ(t.me.locked,4); EXPECT_EQ(t.me.overload,0);
    EXPECT_EQ(hash(restore(snapshot(t.s))),hash(t.s));
    ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.me.mana,7); EXPECT_EQ(t.me.locked,0);
    ASSERT_TRUE(t.play(1000864,2)); ASSERT_TRUE(t.play(1069629)); EXPECT_EQ(t.me.overload,3);
}
TEST(Starters, FrostSkipsNextAttackOpportunity) {
    Table t(2);
    t.foe.weapon=9002; t.foe.durability=2; t.foe.weaponAttack=1;
    auto id=t.add(t.foe,1000090);
    ASSERT_TRUE(t.play(1111365,2)); ASSERT_TRUE(t.play(1111365,id));
    ASSERT_TRUE(t.act({Move::End}));
    EXPECT_FALSE(t.act({Move::Attack,id,1})); EXPECT_FALSE(t.act({Move::Attack,2,1}));
    ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End}));
    ASSERT_TRUE(t.act({Move::Attack,id,1})); ASSERT_TRUE(t.act({Move::Attack,2,1}));
    t.resolveOne(Status{id,Frozen}); t.resolveOne(Status{2,Frozen});
    ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End}));
    EXPECT_FALSE(t.act({Move::Attack,id,1})); EXPECT_FALSE(t.act({Move::Attack,2,1}));
}
TEST(Starters, RemainsOnlyOnKillAndSpendWhenAvailable) {
    Table t(11);
    ASSERT_TRUE(t.play(1080818)); EXPECT_EQ(t.me.corpses,1);
    ASSERT_TRUE(t.play(1113190)); EXPECT_EQ(t.me.hand.size(),1); EXPECT_EQ(t.me.corpses,1);
    auto u=t.add(t.foe,1000090);
    ASSERT_TRUE(t.play(1113185,u)); EXPECT_EQ(t.me.corpses,1);
    ASSERT_TRUE(t.play(1113185,u)); EXPECT_EQ(t.me.corpses,2);
    ASSERT_TRUE(t.play(1113190)); EXPECT_EQ(t.me.hand.size(),2); EXPECT_EQ(t.me.corpses,0);
    auto shield=t.add(t.foe,1000757);
    ASSERT_TRUE(t.play(1113185,shield)); EXPECT_EQ(t.me.corpses,0);
}
