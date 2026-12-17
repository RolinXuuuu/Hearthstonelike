#include "production.hpp"
using namespace ember;
using namespace ember::production;

TEST(Modifiers, IndependentAttackLayersSurviveControlChangesAndExpireInOrder) {
    Table t;
    const auto id=t.add(t.foe);
    t.one(Modify{id,3,0});
    ASSERT_TRUE(t.play(1060069,id));
    EXPECT_EQ(t.s.power(t.b,id),5);
    ASSERT_TRUE(t.act({Move::End}));
    t.one(ZoneChange{0,ZoneOp::Steal,id});
    t.one(Summon{1,1060069,id,true});
    const auto& layers=t.s.find(id)->mods.entries;
    ASSERT_EQ(layers.size(),2);
    EXPECT_EQ(layers[0].by.side,0); EXPECT_EQ(layers[0].until,turnStart(9));
    EXPECT_EQ(layers[1].by.side,1); EXPECT_EQ(layers[1].until,turnStart(10));
    EXPECT_NE(layers[0].by.entity,layers[1].by.entity);
    EXPECT_EQ(t.s.power(t.b,id),3);
    ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.s.power(t.b,id),5);
    ASSERT_EQ(t.s.find(id)->mods.entries.size(),1);
    ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.s.power(t.b,id),7);
    EXPECT_TRUE(t.s.find(id)->mods.entries.empty());
}

TEST(Modifiers, DiscardAndAttackEffectsRememberTheirOriginalBeneficiary) {
    Table t;
    t.foe.hand={t.foe.fresh(1000090)};
    ASSERT_TRUE(t.play(1103102));
    ASSERT_TRUE(t.foe.hand.empty());
    const auto id=t.me.board.front().id;
    ASSERT_TRUE(t.play(1001373,id));
    ASSERT_TRUE(t.play(1001373,id));
    t.one(ZoneChange{1,ZoneOp::Steal,id});
    ASSERT_TRUE(t.act({Move::End}));
    const auto size=t.foe.hand.size();
    ASSERT_TRUE(t.act({Move::Attack,id,1}));
    EXPECT_EQ(t.me.hand.size(),2);
    EXPECT_EQ(t.foe.hand.size(),size);
    t.one(Damage{{{id,12}}});
    EXPECT_EQ(t.me.hand.size(),2);
    ASSERT_EQ(t.foe.hand.size(),size+1);
    EXPECT_EQ(t.foe.hand.back().card,1000090);
    EXPECT_FALSE(t.s.find(id));
}

TEST(Modifiers, OnlyTheOriginalBorrowedEntityReturnsAtTurnEnd) {
    for(bool silence:{false,true}) {
        Table t;
        const auto id=t.add(t.foe,1000757);
        ASSERT_TRUE(t.play(1000220,id));
        ASSERT_EQ(t.me.board.size(),1);
        t.one(ZoneChange{0,ZoneOp::Temporary,id,2});
        t.one(ZoneChange{0,ZoneOp::Temporary,id,3});
        t.one(ZoneChange{0,ZoneOp::Conceal,id});
        t.one(ZoneChange{0,ZoneOp::Doom,id});
        EXPECT_EQ(t.s.power(t.b,id),6);
        if(silence) t.one(Status{id,Muted});
        else t.one(Transform{id,1000090});
        EXPECT_TRUE(t.s.find(id)->mods.entries.empty());
        EXPECT_FALSE(t.s.find(id)->flags&Hidden);
        EXPECT_EQ(t.s.power(t.b,id),silence?1:4);
        const auto card=t.s.find(id)->card;
        t.one(Summon{0,card,0,false,-1,false,false,0,0,0,id});
        ASSERT_EQ(t.me.board.size(),2);
        const auto copy=t.me.board.back().id;
        ASSERT_TRUE(t.act({Move::End}));
        ASSERT_EQ(t.me.board.size(),1);
        ASSERT_EQ(t.foe.board.size(),1);
        EXPECT_EQ(t.foe.board.front().id,id);
        EXPECT_EQ(t.me.board.front().id,copy);
        ASSERT_TRUE(t.act({Move::End}));
        EXPECT_NE(t.s.find(id),nullptr);
    }
}

TEST(Modifiers, StaggeredStrikeBonusesCountOnlyTheirOwnersEnds) {
    Table t;
    const auto id=t.add(t.me);
    ASSERT_TRUE(t.play(1130586));
    ASSERT_TRUE(t.act({Move::End}));
    ASSERT_TRUE(t.act({Move::End}));
    ASSERT_TRUE(t.play(1130586));
    for(int count:{2,2,1,0}) {
        EXPECT_EQ(t.me.mods.sum(PlayerMod::StrikeBuff),2*count);
        const int attack=t.s.power(t.b,id),hp=t.s.find(id)->hp;
        t.foe.hp=hpCap;
        ASSERT_TRUE(t.act({Move::Attack,id,2}));
        EXPECT_EQ(t.s.power(t.b,id),attack+2*count);
        EXPECT_EQ(t.s.find(id)->hp,hp+count);
        ASSERT_TRUE(t.act({Move::End}));
        ASSERT_TRUE(t.act({Move::End}));
    }
}

TEST(Modifiers, TaxRecordsSourceIndependentlyOfThePayingSeat) {
    Table t;
    ASSERT_TRUE(t.play(1102224));
    const Id source=t.me.board.back().id;
    ASSERT_TRUE(t.play(1098053));
    ASSERT_EQ(t.foe.mods.entries.size(),2);
    EXPECT_EQ(t.foe.mods.entries[0].by,(AppliedBy{0,1102224,source}));
    EXPECT_EQ(t.foe.mods.entries[1].by,(AppliedBy{0,1098053,leader(0)}));
    t.one(Status{source,Muted});
    t.one(Damage{{{source,5}}});
    ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.foe.mods.sum(PlayerMod::SpellTax),2);
    ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.foe.mods.sum(PlayerMod::SpellTax),1);
    ASSERT_TRUE(t.act({Move::End}));
    ASSERT_TRUE(t.act({Move::End}));
    EXPECT_FALSE(t.foe.mods.has(PlayerMod::SpellTax));
}

TEST(History, ACounteredPlayCountsButOnlyResolvedSpellsAreReturned) {
    Table t;
    t.foe.secrets={1069607};
    ASSERT_TRUE(t.play(1069501,2));
    ASSERT_TRUE(t.play(1000067));
    ASSERT_TRUE(t.play(1069501,2));
    ASSERT_EQ(t.me.played(),3);
    ASSERT_EQ(t.me.plays.current().size(),3);
    EXPECT_TRUE(t.me.plays.current()[0].countered);
    EXPECT_FALSE(t.me.plays.current()[2].countered);
    ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.me.played(),3);
    ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.me.played(),0);
    EXPECT_EQ(t.me.plays.previous().size(),3);
    ASSERT_TRUE(t.play(1087920));
    ASSERT_EQ(t.me.hand.size(),1);
    EXPECT_EQ(t.me.hand.back().card,1069501);
    ASSERT_TRUE(t.act({Move::End}));
    ASSERT_TRUE(t.act({Move::End}));
    ASSERT_TRUE(t.play(1087920));
    EXPECT_TRUE(t.me.hand.empty());
}

TEST(History, DeathWindowsAdvanceOnBothTurnsEvenWhenNothingDies) {
    for(int age:{0,1,2}) {
        Table t(11);
        const auto id=t.add(t.me,1000179);
        if(age<2) ASSERT_TRUE(t.act({Move::End}));
        if(age<1) ASSERT_TRUE(t.act({Move::End}));
        t.one(Damage{{{id,5}}});
        for(int n=0;n<age;++n) ASSERT_TRUE(t.act({Move::End}));
        EXPECT_EQ(t.me.grave.entries,Deck{1000179});
        EXPECT_EQ(t.me.grave.current().size(),age==0?1:0);
        EXPECT_EQ(t.me.grave.recent().size(),age<2?1:0);
        ASSERT_TRUE(t.play(1111328));
        EXPECT_EQ(t.s.prompt()!=nullptr,age<2);
    }
}

TEST(History, BadWindowsAndUnknownModifierLifetimesAreRejected) {
    Table t;
    t.me.plays.previousStart=1;
    EXPECT_THROW(check(t.s,t.b),std::logic_error);
    EXPECT_THROW(restore(snapshot(t.s)),std::runtime_error);
    t.me.plays={};
    t.me.mods.add(PlayerMod::SpellTax,{1,1098053,2},ownerEnds(0));
    EXPECT_THROW(check(t.s,t.b),std::logic_error);
    EXPECT_THROW(restore(snapshot(t.s)),std::runtime_error);
    t.me.mods.entries.clear();
    t.me.mods.add(PlayerMod::PowerTax,{2,1120433,3});
    EXPECT_THROW(check(t.s,t.b),std::logic_error);
    EXPECT_THROW(restore(snapshot(t.s)),std::runtime_error);
}

