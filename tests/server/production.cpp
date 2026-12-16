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

TEST(Production, DynamicTargetRules) {
    Table t; auto guy=t.add(t.me),hidden=t.add(t.foe,1069654),site=t.add(t.foe,1111459);
    EXPECT_FALSE(t.play(1001363,guy)); EXPECT_FALSE(t.play(1001367,guy));
    EXPECT_FALSE(t.play(1001367,hidden)); EXPECT_FALSE(t.play(1001367,site));
    auto wolf=t.add(t.me,1069668);
    ASSERT_TRUE(t.play(1001363,guy)); EXPECT_FALSE(t.s.find(guy));
    t.one(Status{wolf,Muted}); EXPECT_FALSE(t.play(1001003,hidden));
    ASSERT_TRUE(t.play(1001003,wolf)); EXPECT_EQ(t.s.power(wolf),4); EXPECT_TRUE(t.s.find(wolf)->flags&Guard);
    EXPECT_FALSE(t.play(1001108,wolf)); t.one(Damage{{{wolf,1}}});
    ASSERT_TRUE(t.play(1001108,wolf)); EXPECT_EQ(t.s.find(wolf)->hp,6);
    auto mummy=t.add(t.me,1102228);
    EXPECT_FALSE(t.play(1086190,wolf)); ASSERT_TRUE(t.play(1086190,mummy)); EXPECT_EQ(t.s.power(mummy),3);
    ASSERT_TRUE(t.play(1000443,mummy)); EXPECT_FALSE(t.s.find(mummy));
    EXPECT_EQ(t.me.board.back().attack,t.b.cards.at(1000443).attack+2);
    ASSERT_TRUE(t.play(1001367,t.me.board[t.me.board.size()-2].id));
    Table z; auto small=z.add(z.foe,1000648);
    ASSERT_TRUE(z.play(1000272,small)); EXPECT_EQ(z.me.board.back().id,small);
    for(int i=0;i<4;++i) z.add(z.me);
    small=z.add(z.foe,1000648); EXPECT_FALSE(z.play(1000272,small)); ASSERT_TRUE(z.play(1000272));
    EXPECT_EQ(z.foe.board.size(),1);
}

TEST(Production, ConditionalDamageAndLiveResources) {
    Table t; auto id=t.add(t.foe);
    ASSERT_TRUE(t.play(1000172,id)); EXPECT_EQ(t.s.find(id)->hp,5);
    ASSERT_TRUE(t.play(1052255,id)); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1000172,id)); EXPECT_FALSE(t.s.find(id));
    ASSERT_TRUE(t.play(1000172,2)); ASSERT_TRUE(t.play(1000172,2)); EXPECT_EQ(t.foe.hp,26);
    t.me.hp=13; ASSERT_TRUE(t.play(1000804,2)); EXPECT_EQ(t.foe.hp,22);
    t.me.hp=12; ASSERT_TRUE(t.play(1000804,2)); EXPECT_EQ(t.foe.hp,16);
    t.me.armor=3; t.me.bonusAttack=1; id=t.add(t.foe);
    ASSERT_TRUE(t.play(1000546,id)); EXPECT_EQ(t.me.armor,3); EXPECT_EQ(t.s.find(id)->hp,2);
    ASSERT_TRUE(t.play(1000481,id)); EXPECT_EQ(t.s.find(id)->hp,1);
    ASSERT_TRUE(t.play(1126889,id)); EXPECT_FALSE(t.s.find(id));
    EXPECT_FALSE(t.play(1058494,2)); ASSERT_TRUE(t.play(1058494));
    ASSERT_TRUE(t.act({Move::Attack,1,2})); ASSERT_TRUE(t.play(1058494,2)); EXPECT_EQ(t.foe.hp,11);
    EXPECT_FALSE(t.play(1066854,2)); t.one(Gain{0,Resource::Equip,9002});
    ASSERT_TRUE(t.play(1066854,2)); EXPECT_EQ(t.foe.hp,9);
    ASSERT_TRUE(t.play(1069677)); EXPECT_EQ(t.me.board.back().attack,t.b.cards.at(1069677).attack+1);
    ASSERT_TRUE(t.play(1113183,1)); EXPECT_EQ(t.me.hp,20);
    ASSERT_TRUE(t.play(1113183,2)); EXPECT_EQ(t.foe.hp,1);
}

TEST(Production, SetSwapAndScale) {
    Table t; auto id=t.add(t.foe); t.foe.board.front().hp=3;
    ASSERT_TRUE(t.play(1001361,id)); EXPECT_EQ(t.s.find(id)->hp,6); EXPECT_EQ(t.s.find(id)->maxHp,8);
    ASSERT_TRUE(t.play(1000376,id)); EXPECT_EQ(t.s.power(id),6);
    ASSERT_TRUE(t.play(1001522,id)); EXPECT_EQ(t.s.power(id),12);
    ASSERT_TRUE(t.play(1069661,id)); EXPECT_EQ(t.s.find(id)->hp,12); EXPECT_EQ(t.s.power(id),6);
    ASSERT_TRUE(t.play(1000141,id)); EXPECT_EQ(t.s.find(id)->maxHp,1);
    ASSERT_TRUE(t.play(1001167,id)); EXPECT_EQ(t.s.power(id),1);
    auto ally=t.add(t.me);
    EXPECT_FALSE(t.play(1001167,ally)); ASSERT_TRUE(t.play(1000854,ally)); EXPECT_EQ(t.s.power(ally),1);
    t.me.armor=4; EXPECT_FALSE(t.play(1000581,ally)); ASSERT_TRUE(t.play(1000581,1));
    EXPECT_EQ(t.me.hp,15); EXPECT_EQ(t.me.armor,4);
    ASSERT_TRUE(t.play(1069661,t.add(t.foe,9004))); EXPECT_EQ(t.foe.board.size(),1);
    ASSERT_TRUE(t.play(1000090)); ally=t.me.board.back().id;
    EXPECT_FALSE(t.act({Move::Attack,ally,2})); ASSERT_TRUE(t.play(1000344,ally));
    ASSERT_TRUE(t.act({Move::Attack,ally,2})); EXPECT_EQ(t.foe.hp,24);
    ASSERT_TRUE(t.play(1000344,ally)); EXPECT_FALSE(t.act({Move::Attack,ally,2}));
}

TEST(Production, ConditionalBuffsAndSacrifice) {
    Table t(11); auto demon=t.add(t.me,1000048),other=t.add(t.foe,1000048);
    ASSERT_TRUE(t.play(1000268,demon)); EXPECT_EQ(t.s.power(demon),3);
    ASSERT_TRUE(t.play(1000268,demon)); EXPECT_EQ(t.s.power(demon),7);
    ASSERT_TRUE(t.play(1001142,demon)); EXPECT_EQ(t.s.find(demon)->hp,5);
    ASSERT_TRUE(t.play(1001142,other)); EXPECT_EQ(t.s.find(other)->hp,1);
    t.me.hp=10; EXPECT_FALSE(t.play(1000163,other)); ASSERT_TRUE(t.play(1000163,demon));
    EXPECT_EQ(t.me.hp,15); EXPECT_EQ(t.me.corpses,1);
    ASSERT_TRUE(t.play(1113189)); EXPECT_EQ(t.me.corpses,0); EXPECT_EQ(t.me.board.back().hp,t.b.cards.at(1113189).health+2);
    ASSERT_TRUE(t.play(1113189)); EXPECT_EQ(t.me.board.back().hp,t.b.cards.at(1113189).health);
    t.add(t.me,1111459); ASSERT_TRUE(t.play(1000496)); EXPECT_EQ(t.me.board.back().attack,t.b.cards.at(1000496).attack+2);
    ASSERT_TRUE(t.play(1076325,0,-1,{9001,9001})); EXPECT_EQ(t.me.board.back().hp,t.b.cards.at(1076325).health+2);
    ASSERT_TRUE(t.play(1069617,other)); EXPECT_EQ(t.me.board.back().hp,t.b.cards.at(1069617).health+1);
    ASSERT_TRUE(t.play(1129221,t.add(t.foe))); EXPECT_EQ(t.me.hp,10);
    ASSERT_TRUE(t.play(1069634,t.me.board.front().id)); EXPECT_EQ(t.me.hp,13);
    ASSERT_TRUE(t.play(1113196,t.add(t.foe))); EXPECT_EQ(t.me.hp,10);
}
