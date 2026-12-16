#include "production.hpp"
using namespace ember;
using namespace ember::production;

TEST(Production, DirectDamageAndHealing) {
    for(auto [card,n]:std::vector<std::pair<Id,int>>{{1000339,1},{1000413,2},{1069516,4},{1120523,3},
            {1111373,5},{1102790,4},{1000971,2},{1001365,6}}) {
        Table t; t.add(t.me,1000672); t.foe.armor=1; t.me.hp=12;
        EXPECT_FALSE(t.play(card,t.add(t.foe,1069654)));
        ASSERT_TRUE(t.play(card,2)); EXPECT_EQ(t.foe.hp,31-n); EXPECT_EQ(t.foe.armor,0);
        EXPECT_EQ(t.me.hp,card==1111373 || card==1001365?17:12);
        EXPECT_EQ(t.foe.frozen,card==1000971); EXPECT_EQ(t.me.hand.size(),card==1102790?1:0);
    }
    Table t; t.me.hp=19;
    EXPECT_FALSE(t.play(1069735,2));
    ASSERT_TRUE(t.play(1069735,t.add(t.foe,1000757))); EXPECT_EQ(t.me.hp,19);
    ASSERT_TRUE(t.play(1069735,t.add(t.foe))); EXPECT_EQ(t.me.hp,22);
    for(auto [card,n]:std::vector<std::pair<Id,int>>{{1054865,5},{1000424,4},{1001068,6},
            {1001651,3},{1069547,2},{1000594,8},{1076306,4}}) {
        t.me.hp=10;
        ASSERT_TRUE(t.play(card,t.b.cards.at(card).target=="none"?0:1));
        EXPECT_EQ(t.me.hp,10+n); EXPECT_EQ(t.me.hand.size(),card==1000594?3:card==1076306?1:0);
    }
    t.me.hp=29; ASSERT_TRUE(t.play(1054865)); EXPECT_EQ(t.me.hp,30);
}

TEST(Production, BattlecryDoesNotRunOnSummonAndDeathCanBeMuted) {
    for(auto [card,n]:std::vector<std::pair<Id,int>>{{1076320,3},{1000670,3},{1000658,2},{1113182,3},
            {1000783,5},{1117060,2},{1001109,4},{1086552,3},{1076323,3},{1120577,8}}) {
        Table t; t.me.hp=18;
        const auto& c=t.b.cards.at(card);
        t.one(Summon{0,card,0,false}); EXPECT_EQ(t.me.hp,18); EXPECT_EQ(t.foe.hp,30);
        EXPECT_EQ(t.me.board.front().hp,c.health);
        t.one(Status{t.me.board.front().id,Muted});
        t.one(Damage{{{t.me.board.front().id,50}}}); EXPECT_EQ(t.foe.hp,30); EXPECT_EQ(t.me.armor,0);
        ASSERT_TRUE(t.play(card));
        if(c.trigger=="death") {
            EXPECT_EQ(t.foe.hp,30); EXPECT_EQ(t.me.armor,0);
            t.one(Damage{{{t.me.board.front().id,50}}});
        }
        if(c.effect=="armor") EXPECT_EQ(t.me.armor,n);
        else if(c.effect=="source") EXPECT_EQ(t.me.board.front().hp,c.health-n);
        else if(c.effect=="self") EXPECT_EQ(t.me.hp,18-n);
        else EXPECT_EQ(t.foe.hp,30-n);
        if(card==1076320) EXPECT_EQ(t.me.hp,21);
    }
    Table t;
    ASSERT_TRUE(t.play(1000825)); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1069655)); EXPECT_TRUE(t.me.hand.empty());
    ASSERT_TRUE(t.play(1095732)); t.add(t.foe,1069654);
    t.one(Damage{{{t.me.board[1].id,1},{t.me.board[2].id,20}}});
    EXPECT_TRUE(t.foe.board.empty()); EXPECT_EQ(t.me.hand.size(),1);
}

TEST(Production, FriendlyBattlecriesAndImprovements) {
    for(auto [card,hp]:std::vector<std::pair<Id,int>>{{1000608,1},{1001364,3},{1060068,2},
            {1076318,2},{1060067,6},{1102197,1},{1120786,2},{1000022,-1},{1000285,-1}}) {
        Table t; auto id=t.add(t.me);
        if(t.b.cards.at(card).target=="ally") EXPECT_FALSE(t.play(card,t.add(t.foe)));
        ASSERT_TRUE(t.play(card,id)); EXPECT_EQ(t.s.find(id)->hp,5+hp);
        EXPECT_EQ(t.s.power(id),card==1000608?5:card==1060067 || card==1102197 || hp<0?6:4);
        EXPECT_EQ(t.me.hand.size(),card==1102197 || card==1120786?1:0);
    }
    for(auto id:{1000186,1000415}) {
        Table t; ASSERT_TRUE(t.play(id)); auto target=t.add(t.me);
        ASSERT_TRUE(t.play(id,target)); EXPECT_FALSE(t.s.find(target));
        ASSERT_EQ(t.me.hand.size(),1); EXPECT_EQ(t.me.hand.front().card,1000090);
    }
    Table t; auto ally=t.add(t.me); t.me.board.front().hp=1;
    ASSERT_TRUE(t.play(1000149,ally)); EXPECT_EQ(t.s.find(ally)->hp,5); EXPECT_TRUE(t.s.find(ally)->flags&Guard);
    ASSERT_TRUE(t.play(1000727,ally)); EXPECT_TRUE(t.s.find(ally)->flags&Shield);
    ASSERT_TRUE(t.play(1000178,ally)); EXPECT_TRUE(t.s.find(ally)->flags&Windfury);
    for(auto card:{1001189,1000290,1000754,1103100}) {
        t.one(Status{ally,Shield}); ASSERT_TRUE(t.play(card,ally));
        EXPECT_EQ(t.s.find(ally)->flags,Muted); EXPECT_EQ(t.s.find(ally)->hp,card==1103100?8:5);
    }
    EXPECT_FALSE(t.play(1102227,1)); ASSERT_TRUE(t.play(1102227,2)); EXPECT_TRUE(t.foe.frozen);
    ASSERT_TRUE(t.play(1000512,ally)); EXPECT_TRUE(t.s.find(ally)->flags&Frozen);
}

TEST(Production, HeroAttackExpiresAndArmorPersists) {
    Table t;
    for(auto card:{1056806,1001007,1001050,1000577}) ASSERT_TRUE(t.play(card));
    EXPECT_EQ(t.me.armor,6); EXPECT_EQ(t.s.power(1),11);
    ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.me.armor,6); EXPECT_EQ(t.me.bonusAttack,0);
}
