#include "driver.hpp"
#include "content/load.hpp"
#include "content/paths.hpp"
#include "replay/snapshot.hpp"
#include "projection/projection.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <set>

using namespace ember;
namespace {
const Bundle& library() {
    static auto data=loadBundle(contentRoot());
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
        owner.board.push_back({s.nextId++,card,c.attack,c.health,c.health,c.flags,ready});
        return owner.board.back().id;
    }
    bool act(Command c) {
        if(!apply(s,b,s.actor(),c,&events)) return false;
        check(s,b);
        return true;
    }
    bool play(Id card,Id target=0) {
        me.hand={me.fresh(card)}; me.mana=10;
        return act({Move::Play,0,target,0,me.hand[0].instance,b.cards.at(card).kind=="unit"?int(me.board.size()):0});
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
    EXPECT_EQ(t.s.power(t.b,id),2); EXPECT_EQ(t.s.power(t.b,gap),2); EXPECT_EQ(t.s.power(t.b,right),2);
    t.resolveOne(Damage{{{gap,1},{id,1}}});
    EXPECT_EQ(t.s.power(t.b,id),6);
    t.resolveOne(Heal{id,1}); EXPECT_EQ(t.s.power(t.b,id),3);
    t.resolveOne(Status{wolf,Muted}); EXPECT_EQ(t.s.power(t.b,id),2); EXPECT_EQ(t.s.power(t.b,right),1);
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
    ASSERT_TRUE(t.play(1069511,pet)); EXPECT_EQ(t.s.power(t.b,pet),4); EXPECT_EQ(t.s.find(pet)->hp,6);
    EXPECT_TRUE(t.s.find(pet)->flags&Guard);
    ASSERT_TRUE(t.play(1000943,pet)); ASSERT_TRUE(t.play(1000070,pet));
    EXPECT_EQ(t.s.power(t.b,pet),11); EXPECT_EQ(t.s.find(pet)->maxHp,10);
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
    t.me.hand={t.me.fresh(1069691),t.me.fresh(1000090)}; t.me.mana=10;
    ASSERT_TRUE(t.act({Move::Play,0,2,0,t.me.hand[0].instance})); EXPECT_EQ(t.me.hand.size(),1);
}
TEST(Starters, GrowthChoiceAndTemporaryAttack) {
    Table t(9);
    t.me.crystals=6;
    ASSERT_TRUE(t.play(1001124)); EXPECT_EQ(t.me.crystals,7); EXPECT_EQ(t.me.mana,8);
    t.me.crystals=10;
    ASSERT_TRUE(t.play(1001124)); ASSERT_EQ(t.me.hand.size(),1); EXPECT_EQ(t.me.hand[0].card,9009);
    ASSERT_TRUE(t.act({Move::Play,0,0,0,t.me.hand[0].instance})); EXPECT_EQ(t.me.hand[0].card,1000090);
    ASSERT_TRUE(t.play(1069688)); ASSERT_TRUE(t.s.prompt());
    auto saved=restore(snapshot(t.s)); auto options=legal(t.s,t.b,0);
    ASSERT_EQ(options.size(),2);
    ASSERT_TRUE(t.act(options[0])); EXPECT_EQ(t.s.power(t.b,1),4);
    ASSERT_TRUE(apply(saved,t.b,0,options[1])); EXPECT_EQ(saved.players[0].armor,8); EXPECT_EQ(saved.power(t.b,1),0);
    ASSERT_TRUE(t.play(1069558)); EXPECT_EQ(t.s.power(t.b,1),6); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1059867)); EXPECT_EQ(t.s.power(t.b,1),14);
    ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.s.power(t.b,1),0);
}
TEST(Starters, ComboCountsCardsAndOutcastUsesOriginalSlot) {
    Table t(6);
    ASSERT_TRUE(t.act({Move::Power}));
    ASSERT_TRUE(t.play(1000904,2)); EXPECT_EQ(t.foe.hp,28);
    ASSERT_TRUE(t.play(1000904,2)); EXPECT_EQ(t.foe.hp,24);
    ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.me.played(),0);
    ASSERT_TRUE(t.play(9008)); ASSERT_TRUE(t.play(1000904,2)); EXPECT_EQ(t.foe.hp,20);
    for(Id card:{1069683,1069684}) for(int slot:{0,1,2}) {
        Table h(10);
        h.me.hand={h.me.fresh(1000090),h.me.fresh(1000090),h.me.fresh(1000090)};
        h.me.hand[slot].card=card;
        ASSERT_TRUE(h.act({Move::Play,slot,0,0,h.me.hand[slot].instance}));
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
TEST(Starters, HandInstancesPlacementAndPrivateProjection) {
    Table t;
    auto& p=t.me;
    auto left=t.add(p,9001); auto right=t.add(p,9001);
    p.hand={p.fresh(1069668),p.fresh(1069668)};
    auto one=p.hand[0].instance, two=p.hand[1].instance;
    p.hand[0].discount=1; p.hand[0].attack=2; p.hand[0].health=1;
    auto loaded=restore(snapshot(t.s));
    auto v=project(loaded,t.b,0,{}); auto& hand=v.players(0).hand();
    ASSERT_EQ(hand.size(),2); EXPECT_EQ(hand[0].instance(),one); EXPECT_EQ(hand[1].instance(),two);
    EXPECT_EQ(hand[0].cost(),1); EXPECT_EQ(hand[1].cost(),2);
    EXPECT_EQ(hand[0].attack(),4); EXPECT_EQ(hand[0].health(),3);
    auto other=project(loaded,t.b,1,{});
    EXPECT_TRUE(other.players(0).hand().empty()); EXPECT_EQ(other.players(0).hand_count(),2);
    auto before=hash(t.s);
    for(auto invalid:std::vector<Command>{{Move::Play,0},{Move::Play,0,0,0,two},{Move::Play,0,0,0,one,-1},{Move::Play,0,0,0,one,3}})
        EXPECT_FALSE(t.act(invalid));
    EXPECT_EQ(hash(t.s),before);
    auto options=legal(t.s,t.b,0);
    EXPECT_EQ(std::ranges::count(options,Move::Play,&Command::kind),6);
    ASSERT_TRUE(t.act({Move::Play,0,0,0,one,1})); EXPECT_EQ(p.mana,9);
    EXPECT_EQ(t.s.power(t.b,left),2); EXPECT_EQ(t.s.power(t.b,right),2);
    ASSERT_EQ(p.board.size(),3); EXPECT_EQ(p.board[1].attack,4); EXPECT_EQ(p.board[1].maxHp,3);
    EXPECT_FALSE(t.act({Move::Play,0,0,0,one,1}));
    ASSERT_TRUE(t.act({Move::Play,0,0,0,two,3})); EXPECT_EQ(p.mana,7);
}
TEST(Starters, BounceRepricesOnlyReturnedInstance) {
    Table t(6); auto& p=t.me;
    auto id=t.add(p,1069665);
    p.board.front().attack=12;
    p.hand={p.fresh(1000365),p.fresh(1069665)};
    ASSERT_TRUE(t.act({Move::Play,0,id,0,p.hand[0].instance}));
    ASSERT_TRUE(p.board.empty()); ASSERT_EQ(p.hand.size(),2); EXPECT_EQ(p.deck.size(),12);
    const auto v=project(t.s,t.b,0,{});
    EXPECT_EQ(v.players(0).hand(0).cost(),2); EXPECT_EQ(v.players(0).hand(1).cost(),0);
    p.mana=0;
    EXPECT_FALSE(t.act({Move::Play,0,0,0,p.hand[0].instance}));
    ASSERT_TRUE(t.act({Move::Play,1,0,0,p.hand[1].instance}));
    EXPECT_EQ(p.board.front().attack,2);
}
TEST(Starters, CopyDiscardAndHandBuff) {
    Table t(11); auto& p=t.me;
    for(int n:{1,2}) {
        p.corpses=n;
        p.hand={p.fresh(1111321),p.fresh(1000090),p.fresh(1069501)};
        ASSERT_TRUE(t.act({Move::Play,0,0,0,p.hand[0].instance}));
        EXPECT_EQ(p.hand[0].attack,n); EXPECT_EQ(p.hand[0].health,n);
        EXPECT_EQ(p.hand[1].attack,0); EXPECT_EQ(p.corpses,n%2);
    }
    t.foe.hand={t.foe.fresh(1000090)}; t.foe.hand[0].discount=3;
    ASSERT_TRUE(t.play(1001099)); ASSERT_EQ(p.hand.size(),1);
    EXPECT_EQ(p.hand[0].card,1000090); EXPECT_EQ(p.hand[0].discount,3);
    for(const auto& event:t.events) EXPECT_NE(event.value,1000090);
    p.hand.push_back(p.fresh(1000974)); p.hand.push_back(p.fresh(1069501));
    auto saved=restore(snapshot(t.s));
    Command c{Move::Play,1,2,0,p.hand[1].instance};
    ASSERT_TRUE(t.act(c)); ASSERT_TRUE(apply(saved,t.b,0,c)); EXPECT_EQ(hash(t.s),hash(saved));
    EXPECT_EQ(t.foe.hp,26); EXPECT_EQ(p.hand.size(),1);
}
TEST(Starters, ControlAndDestruction) {
    Table t(5); auto u=t.add(t.foe,1069665);
    ASSERT_TRUE(t.play(1000008,u)); EXPECT_TRUE(t.foe.board.empty());
    EXPECT_EQ(t.me.board.front().id,u); EXPECT_FALSE(t.s.find(u)->ready);
    EXPECT_TRUE(t.foe.hand.empty());
    for(int i=1;i<fieldCap;++i) t.add(t.me,9001);
    auto v=t.add(t.foe,1000090);
    EXPECT_FALSE(t.play(1000008,v)); EXPECT_FALSE(t.play(1069535,v));
    t.resolveOne(Damage{{{v,1}}}); ASSERT_TRUE(t.play(1069535,v)); EXPECT_FALSE(t.s.find(v));
    auto shield=t.add(t.foe,1000757);
    ASSERT_TRUE(t.play(1069525,shield)); EXPECT_FALSE(t.s.find(shield));
    auto hidden=t.add(t.foe,1069654);
    EXPECT_FALSE(t.play(1069525,hidden)); ASSERT_TRUE(t.play(1001093)); EXPECT_FALSE(t.s.find(hidden));
    t.add(t.foe,1000757);
    ASSERT_TRUE(t.play(1069635)); EXPECT_TRUE(t.foe.board.empty()); EXPECT_TRUE(t.me.board.empty());
    EXPECT_EQ(t.me.hand.size(),1); EXPECT_TRUE(t.foe.hand.empty());
}
TEST(Starters, SecretOrderAndPrivacy) {
    Table t(2);
    ASSERT_TRUE(t.play(1069607)); EXPECT_FALSE(t.play(1069607));
    ASSERT_TRUE(t.play(1069608));
    auto mine=project(t.s,t.b,0,t.events),theirs=project(t.s,t.b,1,t.events);
    ASSERT_EQ(mine.players(0).secrets_size(),2); EXPECT_EQ(mine.players(0).secrets(0),1069607);
    EXPECT_TRUE(theirs.players(0).secrets().empty()); EXPECT_EQ(theirs.players(0).secret_count(),2);
    ASSERT_EQ(theirs.events_size(),1); EXPECT_EQ(theirs.events(0).value(),0);
    ASSERT_TRUE(t.act({Move::End}));
    ASSERT_TRUE(t.act({Move::Power,0,1})); EXPECT_EQ(t.me.hp,29);
    t.foe.hand={t.foe.fresh(1000648),t.foe.fresh(1069501)};
    ASSERT_TRUE(t.act({Move::Play,0,0,0,t.foe.hand.front().instance}));
    EXPECT_EQ(t.me.secrets.size(),2);
    ASSERT_TRUE(t.act({Move::Play,0,1,0,t.foe.hand.front().instance}));
    EXPECT_EQ(t.me.hp,29); EXPECT_EQ(t.foe.mana,3); EXPECT_EQ(t.me.secrets,Deck{1069608});
    ASSERT_TRUE(t.act({Move::Attack,t.foe.board.front().id,1}));
    EXPECT_EQ(t.me.armor,7); EXPECT_TRUE(t.me.secrets.empty());
}
TEST(Starters, ExplosiveTrapMayCancelAttack) {
    Table t;
    t.foe.secrets={1069603,1069608};
    auto id=t.add(t.me,1000289); auto survivor=t.add(t.me,1000090);
    ASSERT_TRUE(t.act({Move::Attack,id,2}));
    EXPECT_FALSE(t.s.find(id)); EXPECT_EQ(t.s.find(survivor)->hp,3);
    EXPECT_EQ(t.me.hp,28); EXPECT_EQ(t.foe.hp,30); EXPECT_EQ(t.foe.secrets,Deck{1069608});
    ASSERT_TRUE(t.act({Move::Attack,survivor,2})); EXPECT_EQ(t.foe.armor,4);
    t.foe.secrets={1069608,1069603};
    auto other=t.add(t.me,1000289);
    ASSERT_TRUE(t.act({Move::Attack,other,2}));
    EXPECT_EQ(t.foe.armor,12); EXPECT_TRUE(t.foe.secrets.empty());
    EXPECT_FALSE(t.s.find(other)); EXPECT_EQ(t.me.hp,26);
}
TEST(Starters, LocationOccupiesSlotAndHasSeparateActivation) {
    Table t;
    ASSERT_TRUE(t.play(1111459)); ASSERT_EQ(t.me.board.size(),1);
    auto id=t.me.board[0].id;
    EXPECT_TRUE(t.s.find(id)->location());
    EXPECT_FALSE(t.act({Move::Activate,id,id})); EXPECT_FALSE(t.play(1069501,id));
    auto ally=t.add(t.me,1000045);
    ASSERT_TRUE(t.act({Move::Activate,id,ally})); EXPECT_EQ(t.s.power(t.b,ally),7);
    ASSERT_EQ(t.s.find(id)->hp,2); EXPECT_FALSE(t.act({Move::Activate,id,ally}));
    auto v=project(t.s,t.b,1,{}); EXPECT_TRUE(v.players(0).board(0).location());
    EXPECT_EQ(v.players(0).board(0).cooldown(),2);
    for(int use=2;use<=3;++use) {
        auto target=t.add(t.foe,1000090);
        for(int i=0;i<2;++i) {
            ASSERT_TRUE(t.act({Move::End})); EXPECT_FALSE(t.act({Move::Attack,target,id}));
            ASSERT_TRUE(t.act({Move::End}));
            if(!i) EXPECT_FALSE(t.act({Move::Activate,id,target}));
        }
        ASSERT_TRUE(t.act({Move::Activate,id,target}));
        EXPECT_EQ(t.s.power(t.b,target),6); EXPECT_EQ(t.s.find(target)->hp,4);
    }
    EXPECT_FALSE(t.s.find(id));
    ASSERT_TRUE(t.play(1111459));
    ASSERT_TRUE(t.play(1057847)); ASSERT_EQ(t.me.board.size(),1);
    EXPECT_TRUE(t.me.board.front().location());
    ASSERT_TRUE(t.play(1069635)); EXPECT_TRUE(t.me.board.empty());
    for(int i=0;i<fieldCap;++i) t.add(t.me,9001);
    EXPECT_FALSE(t.play(1111459));
}
TEST(Starters, EveryPresetCardIsPlayable) {
    std::set<Id> distinct;
    for(const auto& [hero,def]:library().roster.heroes) for(Id id:def.deck) {
        if(!distinct.insert(id).second) continue;
        Table t(hero);
        const auto& card=t.b.cards.at(id);
        SCOPED_TRACE(card.name);
        t.add(t.me,1000090); t.add(t.foe,1000090); t.foe.board.front().hp=3;
        t.foe.hand={t.foe.fresh(1000090)};
        t.me.hand={t.me.fresh(id)};
        auto moves=legal(t.s,t.b,0);
        ASSERT_EQ(moves.front().kind,Move::Play);
        ASSERT_TRUE(t.act(moves.front()));
        EXPECT_EQ(t.me.mana,manaCap-card.cost);
        if(t.s.prompt()) ASSERT_TRUE(t.act(legal(t.s,t.b,0).front()));
        EXPECT_EQ(hash(restore(snapshot(t.s))),hash(t.s));
    }
    EXPECT_EQ(distinct.size(),116);
}
TEST(Starters, TokensCannotEnterAConstructedDeck) {
    const auto& data=library();
    auto decks=data.presets(1,2);
    decks[0][0]=9008;
    EXPECT_FALSE(data.roster.valid(1,decks[0],false));
    EXPECT_FALSE(data.valid(1,decks[0]));
    EXPECT_THROW((void)create(data,1,{1,2},decks),std::invalid_argument);
}
