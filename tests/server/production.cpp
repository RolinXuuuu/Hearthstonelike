#include "production.hpp"
using namespace ember;
using namespace ember::production;

TEST(Production, PrivateHandBonusMatchesSummonAfterSnapshot) {
    Table table;
    table.me.hand={table.me.fresh(1000090)};
    auto& slot=table.me.hand.front();
    slot.inherited=3;
    auto view=project(table.s,table.b,0,{});
    const auto bonus=view.players(0).hand(0).inherited_spell_power();
    ASSERT_EQ(bonus,6);
    EXPECT_EQ(project(table.s,table.b,1,{}).players(0).hand_size(),0);
    ASSERT_TRUE(table.act({Move::Play,0,0,0,slot.instance,0}));
    ASSERT_EQ(table.me.board.size(),1);
    EXPECT_EQ(table.me.board[0].spellBonus,bonus);
}

TEST(Production, VendorOnlyTriggersAtEndWhilePresentAndActive) {
    for(int scenario:{0,1,2}) {
        Table t;
        ASSERT_TRUE(t.play(1130822));
        ASSERT_EQ(t.foe.deck.size(),12);
        if(scenario==1) t.me.board.front().flags|=Muted;
        if(scenario==2) t.me.board.clear();
        const State before=t.s;
        ASSERT_TRUE(t.act({Move::End}));
        ASSERT_EQ(t.foe.hand.size(),1);
        if(scenario==0) {
            // The inserted top card was just drawn on the opponent's turn.
            EXPECT_EQ(t.foe.deck.size(),12);
            const auto& card=t.b.cards.at(t.foe.hand.front().card);
            EXPECT_TRUE(card.kind=="spell" || card.kind=="secret");
        } else {
            EXPECT_EQ(t.foe.deck.size(),11);
            EXPECT_EQ(t.foe.hand.front().card,1000090);
        }
        auto repeated=step(restore(snapshot(before)),t.b,0,{Move::End});
        ASSERT_TRUE(repeated);
        EXPECT_EQ(repeated->state,t.s);
        EXPECT_EQ(repeated->events,t.events);
    }
}

TEST(Production, RevealPathsConsumeOneSecretAndGrantOneDurability) {
    for(bool byWindow:{true,false}) {
        Table t;
        t.me.weapon=1001662;
        t.me.durability=2;
        t.me.secrets={1000195};
        auto trigger=[&] {
            if(byWindow) return reveal(t.s,t.b,0,t.b.cards.at(1000195).trigger,2,t.events)!=0;
            return expose(t.s,t.b,0,1000195,2,t.events);
        };
        EXPECT_TRUE(trigger());
        EXPECT_FALSE(trigger());
        EXPECT_EQ(t.me.durability,3);
        EXPECT_TRUE(t.me.secrets.empty());
        EXPECT_EQ(t.count(EventKind::Reveal),1);
    }
}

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
        EXPECT_EQ(t.s.power(t.b,id),card==1000608?5:card==1060067 || card==1102197 || hp<0?6:4);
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
    EXPECT_EQ(t.me.armor,6); EXPECT_EQ(t.s.power(t.b,1),11);
    ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.me.armor,6); EXPECT_EQ(t.me.bonusAttack,0);
}

TEST(Production, DynamicTargetRules) {
    Table t; auto guy=t.add(t.me),hidden=t.add(t.foe,1069654),site=t.add(t.foe,1111459);
    EXPECT_FALSE(t.play(1001363,guy)); EXPECT_FALSE(t.play(1001367,guy));
    EXPECT_FALSE(t.play(1001367,hidden)); EXPECT_FALSE(t.play(1001367,site));
    auto wolf=t.add(t.me,1069668);
    ASSERT_TRUE(t.play(1001363,guy)); EXPECT_FALSE(t.s.find(guy));
    t.one(Status{wolf,Muted}); EXPECT_FALSE(t.play(1001003,hidden));
    ASSERT_TRUE(t.play(1001003,wolf)); EXPECT_EQ(t.s.power(t.b,wolf),4); EXPECT_TRUE(t.s.find(wolf)->flags&Guard);
    EXPECT_FALSE(t.play(1001108,wolf)); t.one(Damage{{{wolf,1}}});
    ASSERT_TRUE(t.play(1001108,wolf)); EXPECT_EQ(t.s.find(wolf)->hp,6);
    auto mummy=t.add(t.me,1102228);
    EXPECT_FALSE(t.play(1086190,wolf)); ASSERT_TRUE(t.play(1086190,mummy)); EXPECT_EQ(t.s.power(t.b,mummy),3);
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
    ASSERT_TRUE(t.play(1000376,id)); EXPECT_EQ(t.s.power(t.b,id),6);
    ASSERT_TRUE(t.play(1001522,id)); EXPECT_EQ(t.s.power(t.b,id),12);
    ASSERT_TRUE(t.play(1069661,id)); EXPECT_EQ(t.s.find(id)->hp,12); EXPECT_EQ(t.s.power(t.b,id),6);
    ASSERT_TRUE(t.play(1000141,id)); EXPECT_EQ(t.s.find(id)->maxHp,1);
    ASSERT_TRUE(t.play(1001167,id)); EXPECT_EQ(t.s.power(t.b,id),1);
    auto ally=t.add(t.me);
    EXPECT_FALSE(t.play(1001167,ally)); ASSERT_TRUE(t.play(1000854,ally)); EXPECT_EQ(t.s.power(t.b,ally),1);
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
    ASSERT_TRUE(t.play(1000268,demon)); EXPECT_EQ(t.s.power(t.b,demon),3);
    ASSERT_TRUE(t.play(1000268,demon)); EXPECT_EQ(t.s.power(t.b,demon),7);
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

TEST(Production, SplashLocksTargetsBeforeDeaths) {
    Table t; t.add(t.me,1000672);
    auto l=t.add(t.foe),c=t.add(t.foe),r=t.add(t.foe,1000757),x=t.add(t.foe);
    ASSERT_TRUE(t.play(1000394,c)); EXPECT_EQ(t.s.find(l)->hp,2); EXPECT_FALSE(t.s.find(c));
    EXPECT_EQ(t.s.find(r)->flags,0); EXPECT_EQ(t.s.find(x)->hp,5);
    ASSERT_TRUE(t.play(1000064,x)); EXPECT_EQ(t.foe.hp,28); EXPECT_TRUE(t.foe.board.empty());
    auto a=t.add(t.foe),site=t.add(t.foe,1111459),b=t.add(t.foe),d=t.add(t.foe);
    ASSERT_TRUE(t.play(1000430,b)); EXPECT_FALSE(t.s.find(a)->flags&Frozen); EXPECT_FALSE(t.s.find(site)->flags&Frozen);
    for(Id id:{b,d}) {EXPECT_EQ(t.s.find(id)->hp,3); EXPECT_TRUE(t.s.find(id)->flags&Frozen);}
    ASSERT_TRUE(t.play(1102212,a)); EXPECT_EQ(t.me.hp,25); EXPECT_FALSE(t.s.find(a));
    ASSERT_TRUE(t.play(1121787,2)); EXPECT_EQ(t.me.hp,23); EXPECT_EQ(t.foe.hp,26);
    ASSERT_TRUE(t.play(1000064,2)); EXPECT_EQ(t.foe.hp,21); EXPECT_EQ(t.s.find(b)->hp,1);
    ASSERT_TRUE(t.play(1000636)); ASSERT_EQ(t.foe.board.size(),1); EXPECT_TRUE(t.me.board.empty());
    EXPECT_EQ(t.foe.board.front().id,site); EXPECT_EQ(t.count(EventKind::Death),4);
}

TEST(Production, SampleIsDistinctAndPulsesRetarget) {
    for(auto card:{1000292,1000299,1000940,1057732}) {
        for(int seed=1;seed<=8;++seed) {
            Table t(7,seed); t.me.hp=12; t.add(t.me,1000672);
            t.add(t.foe,1111459); t.add(t.foe); t.add(t.foe); t.add(t.foe);
            ASSERT_TRUE(t.play(card)); EXPECT_EQ(t.count(EventKind::Damage),2);
            EXPECT_EQ(std::ranges::count(t.foe.board,card==1000292?1:2,&Unit::hp),2);
            EXPECT_EQ(t.me.hp,card==1057732?18:12); EXPECT_EQ(t.me.overload,card==1000299?2:0);
        }
    }
    Table t; t.add(t.me,1000672);
    ASSERT_TRUE(t.play(1000564)); EXPECT_EQ(t.count(EventKind::Damage),4);
    ASSERT_TRUE(t.play(1001174)); EXPECT_EQ(t.foe.hp,17);
    auto cursor=t.s.cursor; ASSERT_TRUE(t.play(1130582)); EXPECT_EQ(t.s.cursor,cursor);
    t.me.hp=12; t.add(t.foe,1102228); ASSERT_TRUE(t.play(1130582)); EXPECT_EQ(t.me.hp,14);
    EXPECT_EQ(t.count(EventKind::Death),2); EXPECT_TRUE(t.foe.board.empty());
    ASSERT_TRUE(t.play(1069662)); EXPECT_EQ(t.count(EventKind::Damage),3);
    EXPECT_EQ(t.me.board.back().hp,t.b.cards.at(1069662).health);
    Table z; z.me.hp=28; z.add(z.me); z.me.board.front().hp=1;
    ASSERT_TRUE(z.play(1127471)); EXPECT_EQ(z.count(EventKind::Heal),6); EXPECT_EQ(z.s.cursor,6);
    EXPECT_EQ(z.me.hp,30); EXPECT_EQ(z.me.board.front().hp,5);
    z.me.corpses=7; ASSERT_TRUE(z.play(1111323)); EXPECT_EQ(z.foe.hp,20); EXPECT_EQ(z.me.corpses,2);
}

TEST(Production, BoardShapesAndTurnTriggers) {
    Table t;
    ASSERT_TRUE(t.play(1001019)); EXPECT_EQ(t.foe.hp,29); EXPECT_EQ(t.me.hp,29);
    ASSERT_TRUE(t.play(1076327)); EXPECT_EQ(t.me.board.front().hp,t.b.cards.at(1001019).health-2);
    ASSERT_TRUE(t.play(1120573)); EXPECT_EQ(t.me.board[1].hp,t.b.cards.at(1076327).health-1);
    EXPECT_EQ(t.me.board.back().hp,t.b.cards.at(1120573).health);
    auto death=t.add(t.me,1000440); t.one(Damage{{{death,8}}}); EXPECT_EQ(t.foe.hp,27);
    Table z; ASSERT_TRUE(z.play(1086731)); EXPECT_EQ(z.foe.hp,28);
    z.one(Damage{{{z.me.board.front().id,8}}}); EXPECT_EQ(z.foe.hp,26);
    ASSERT_TRUE(z.play(1000979)); ASSERT_TRUE(z.play(1120878)); ASSERT_TRUE(z.play(1000336));
    ASSERT_TRUE(z.act({Move::End})); EXPECT_EQ(z.foe.hp,16); EXPECT_EQ(z.me.hp,28);
    ASSERT_TRUE(z.act({Move::End})); EXPECT_EQ(z.foe.hp,14);
    Table w; w.add(w.foe,1069654); ASSERT_TRUE(w.play(1121240));
    ASSERT_TRUE(w.act({Move::End})); EXPECT_TRUE(w.foe.board.empty());
}

TEST(Production, FormationEffectsIgnoreSitesAndUseRealPositions) {
    Table t; auto a=t.add(t.me),b=t.add(t.me,9004),c=t.add(t.me,1102228);
    ASSERT_TRUE(t.play(1000763,0,1)); EXPECT_EQ(t.s.power(t.b,a),5); EXPECT_EQ(t.s.power(t.b,b),1); EXPECT_EQ(t.s.power(t.b,c),1);
    ASSERT_TRUE(t.play(1120578,0,3)); EXPECT_TRUE(t.s.find(c)->flags&Guard);
    ASSERT_TRUE(t.play(1000830)); EXPECT_EQ(t.s.find(b)->hp,5);
    ASSERT_TRUE(t.play(1069666)); EXPECT_EQ(t.s.find(c)->hp,3); EXPECT_EQ(t.me.board.back().hp,3);
    ASSERT_TRUE(t.play(1054833)); ASSERT_TRUE(t.play(1054834));
    for(const auto& u:t.me.board) {EXPECT_TRUE(u.flags&Shield); EXPECT_TRUE(u.flags&Guard);}
    t.me.corpses=4; ASSERT_TRUE(t.play(1080645)); EXPECT_EQ(t.s.power(t.b,c),4); EXPECT_EQ(t.me.corpses,4);
    t.me.corpses=5; ASSERT_TRUE(t.play(1080645)); EXPECT_EQ(t.s.power(t.b,c),7); EXPECT_EQ(t.me.corpses,0);
    auto site=t.add(t.foe,1111459),foe=t.add(t.foe); t.add(t.foe,1069654);
    ASSERT_TRUE(t.play(1000587)); EXPECT_TRUE(t.foe.board.back().flags&Frozen);
    ASSERT_TRUE(t.play(1001366)); EXPECT_EQ(t.foe.board.back().flags,Muted); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1076273)); EXPECT_TRUE(t.s.find(foe)->flags&Frozen); EXPECT_EQ(t.s.find(foe)->hp,3);
    ASSERT_TRUE(t.play(1102745)); EXPECT_EQ(t.s.find(foe)->hp,2); EXPECT_EQ(t.me.hand.size(),1);
    t.me.hp=10; t.me.board.front().hp=1; ASSERT_TRUE(t.play(1001362));
    EXPECT_EQ(t.s.find(foe)->hp,5); EXPECT_EQ(t.s.find(a)->hp,5); EXPECT_EQ(t.me.hp,10);
    ASSERT_TRUE(t.play(1000582)); EXPECT_EQ(t.me.hp,12); EXPECT_EQ(t.s.find(a)->hp,7);
    ASSERT_TRUE(t.play(1069614)); EXPECT_EQ(t.s.find(a)->hp,1); EXPECT_EQ(t.s.find(foe)->hp,1);
    EXPECT_EQ(t.s.find(site)->hp,3); EXPECT_EQ(t.s.find(site)->flags,Location);
    Table z; z.me.hp=15; z.add(z.me); z.me.board.front().hp=1;
    z.one(Damage{{{z.add(z.me,1120787),20}}}); EXPECT_EQ(z.me.hp,23); EXPECT_EQ(z.me.board.front().hp,5);
}

TEST(Production, RewardUsesActualOutcomeNotProjectedDamage) {
    Table t; auto shield=t.add(t.foe,1000757);
    ASSERT_TRUE(t.play(1069553,shield)); EXPECT_TRUE(t.me.hand.empty());
    ASSERT_TRUE(t.play(1069638,shield)); EXPECT_TRUE(t.me.hand.empty());
    ASSERT_TRUE(t.play(1069638,t.add(t.foe,1000757))); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1069553,t.add(t.foe,1102228))); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1127410)); EXPECT_EQ(t.me.hand.size(),2); EXPECT_TRUE(t.foe.board.empty());
    ASSERT_TRUE(t.play(1129848,t.add(t.foe))); EXPECT_TRUE(t.me.board.empty());
    ASSERT_TRUE(t.play(1129848,t.foe.board.front().id)); ASSERT_EQ(t.me.board.size(),1);
    EXPECT_EQ(t.me.board.front().hp,5); EXPECT_EQ(t.me.board.front().card,1000090);
    ASSERT_TRUE(t.play(1000767,t.add(t.foe,1000757))); EXPECT_TRUE(t.foe.board.empty());
    auto mage=t.add(t.me,1000672); ASSERT_TRUE(t.play(1000767,mage)); EXPECT_EQ(t.s.find(mage)->hp,1);
    auto victim=t.add(t.foe); EXPECT_FALSE(t.play(1000147,victim));
    ASSERT_TRUE(t.play(1000147,t.me.board.front().id)); EXPECT_EQ(t.s.find(victim)->hp,1);
}

TEST(Production, GroupRemovalKeepsSitesAndSeparatesCosts) {
    for(auto card:{1000075,1069616,1076317,1000834,1120579,1069635}) {
        Table t; auto site=t.add(t.me,1111459); auto small=t.add(t.foe,1069654);
        t.add(t.me); t.me.board.back().attack=5;
        ASSERT_TRUE(t.play(card,0,-1,{9001,9001,9001}));
        if(card==1076317) { ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End})); }
        EXPECT_EQ(t.s.find(site)!=nullptr,card!=1069635);
        int survivors=int(t.me.board.size()+t.foe.board.size())-int(card!=1069635);
        EXPECT_EQ(survivors,card==1076317 || card==1069635?0:1);
        if(card==1069616) EXPECT_TRUE(t.s.find(small));
        if(card==1000834 || card==1120579) {
            EXPECT_EQ(t.me.board.back().card,card); EXPECT_EQ(t.me.hand.size(),card==1000834?0:1);
        }
    }
}

TEST(Production, IndirectSelectionAndEnemyReturn) {
    Table t; auto large=t.add(t.foe),small=t.add(t.foe,1069654);
    EXPECT_FALSE(t.play(1000461,small)); ASSERT_TRUE(t.play(1001371)); EXPECT_FALSE(t.s.find(small));
    t.add(t.foe,1000648); ASSERT_TRUE(t.play(1111317)); EXPECT_FALSE(t.s.find(large));
    t.foe.board.front().attack=10; ASSERT_TRUE(t.play(1000461,t.foe.board.front().id));
    EXPECT_TRUE(t.foe.board.empty()); ASSERT_EQ(t.foe.hand.size(),1); EXPECT_EQ(t.foe.hand.front().attack,0);
    t.add(t.foe,1069654); t.one(Damage{{{t.add(t.me,1129343),30}}});
    EXPECT_EQ(t.foe.hand.size(),2); EXPECT_TRUE(t.foe.board.empty());
    for(int i=0;i<3;++i) t.add(t.foe);
    ASSERT_TRUE(t.play(1000734)); EXPECT_EQ(t.foe.board.size(),3);
    t.add(t.foe); ASSERT_TRUE(t.play(1000734)); EXPECT_EQ(t.foe.board.size(),3);
    t.one(Damage{{{t.add(t.me,1001721),30}}}); EXPECT_EQ(t.foe.board.size(),2);
    while(t.foe.hand.size()<handCap) t.foe.hand.push_back(t.foe.fresh(9001));
    ASSERT_TRUE(t.play(1000461,t.foe.board.front().id)); EXPECT_EQ(t.count(EventKind::Death),1); EXPECT_EQ(t.foe.hand.size(),handCap);
}

TEST(Production, TransformResetsTextButNotAttackBudget) {
    Table t; auto id=t.add(t.me,1000641);
    ASSERT_TRUE(t.act({Move::Attack,id,2})); ASSERT_TRUE(t.play(1000077,id));
    ASSERT_NE(t.s.find(id),nullptr); EXPECT_EQ(t.s.find(id)->card,9201); EXPECT_EQ(t.s.find(id)->flags,Beast);
    EXPECT_FALSE(t.act({Move::Attack,id,2}));
    auto death=t.add(t.foe,1000658); t.one(Modify{death,2,2});
    ASSERT_TRUE(t.play(1069551,death)); EXPECT_EQ(t.s.power(t.b,death),0); EXPECT_EQ(t.s.find(death)->hp,1);
    EXPECT_TRUE(t.s.find(death)->flags&Guard); t.one(Damage{{{death,1}}}); EXPECT_EQ(t.me.hp,30);
    ASSERT_TRUE(t.play(1000570)); EXPECT_TRUE(t.s.find(id)->card==9239 || t.s.find(id)->card==9240);
}

TEST(Production, RushIsNotCharge) {
    for(auto card:{1072250,1089150,1113350}) {
        Table t; auto foe=t.add(t.foe);
        ASSERT_TRUE(t.play(card)); auto id=t.me.board.front().id;
        EXPECT_FALSE(t.act({Move::Attack,id,2})); ASSERT_TRUE(t.act({Move::Attack,id,foe}));
    }
    Table t; ASSERT_TRUE(t.play(1056792)); EXPECT_EQ(t.me.board.size(),3);
    auto id=t.me.board.front().id; EXPECT_FALSE(t.act({Move::Attack,id,2}));
    ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::Attack,id,2}));
    t.add(t.foe); t.add(t.foe,1111459); ASSERT_TRUE(t.play(1001243)); EXPECT_EQ(t.me.board.size(),4);
    ASSERT_TRUE(t.act({Move::Attack,t.me.board.back().id,2}));
    ASSERT_TRUE(t.play(1106323)); EXPECT_EQ(t.me.overload,1); EXPECT_EQ(t.me.board.size(),6);
    ASSERT_TRUE(t.play(1000238)); EXPECT_EQ(t.me.overload,2); EXPECT_EQ(t.me.board.size(),7);
    EXPECT_TRUE(t.me.board.back().flags&Guard);
}

TEST(Production, SummonOrderAndGeneratedCardContract) {
    Table t; auto left=t.add(t.me),first=t.add(t.me,1001261),second=t.add(t.me,1000778),right=t.add(t.me);
    t.one(Damage{{{second,10},{first,10}}}); ASSERT_EQ(t.me.board.size(),5);
    EXPECT_EQ(t.me.board[0].id,left); EXPECT_EQ(t.me.board[1].card,9214); EXPECT_EQ(t.me.board[2].card,9214);
    EXPECT_EQ(t.me.board[3].card,9210); EXPECT_EQ(t.me.board.back().id,right);
    for(auto [card,token]:std::vector<std::pair<Id,Id>>{{1000069,9203},{1000257,9205},{1000523,9208},
            {1069557,9216},{1113186,9222},{1113195,9225}}) {
        Table x; auto end=x.add(x.me); ASSERT_TRUE(x.play(card,0,0));
        EXPECT_EQ(x.me.board.back().id,end); EXPECT_EQ(x.me.board[1].card,token);
        EXPECT_EQ(x.me.board.size(),2+x.b.cards.at(card).count);
        if(token==9225) {x.one(Damage{{{x.me.board[1].id,1}}}); EXPECT_EQ(x.foe.hp,28);}
    }
    for(auto [card,token]:std::vector<std::pair<Id,Id>>{{1069667,9218},{1117038,9233},{1126893,1000048}}) {
        Table x; x.one(Damage{{{x.add(x.me,card),30}}});
        ASSERT_EQ(x.me.board.size(),x.b.cards.at(card).count); EXPECT_EQ(x.me.board.front().card,token);
    }
    for(Id token=9201;token<=9242;++token) {
        EXPECT_TRUE(t.b.cards.contains(token)); EXPECT_FALSE(t.b.roster.cards.contains(token));
        EXPECT_TRUE(t.b.roster.cards.contains(std::stoi(t.b.cards.at(token).art)));
    }
    Table z; ASSERT_TRUE(z.play(1000363)); EXPECT_EQ(z.me.board.size(),fieldCap);
    EXPECT_EQ(std::ranges::count(z.me.board,9206,&Unit::card),6);
    Table w; ASSERT_TRUE(w.play(1000559)); EXPECT_EQ(w.foe.board.size(),2);
    w.one(Damage{{{w.add(w.me,1000962),50}}}); EXPECT_EQ(w.foe.board.back().card,9211);
    ASSERT_TRUE(w.play(1000640)); ASSERT_TRUE(w.play(1000926)); ASSERT_TRUE(w.act({Move::End}));
    EXPECT_EQ(w.me.board[3].card,9209); EXPECT_EQ(w.me.board.back().card,9242);
}

TEST(Production, SummonsRespectCorpsesAndCurrentBoard) {
    Table t(11); t.me.corpses=3;
    ASSERT_TRUE(t.play(1117028)); EXPECT_EQ(t.me.corpses,3); EXPECT_EQ(t.me.board.back().card,9229);
    t.me.corpses=4; ASSERT_TRUE(t.play(1117028)); EXPECT_EQ(t.me.corpses,0); EXPECT_TRUE(t.me.board.back().flags&Reborn);
    t.me.corpses=7; ASSERT_TRUE(t.play(1128334)); EXPECT_EQ(t.me.corpses,5); EXPECT_EQ(t.me.board.size(),fieldCap);
    Table z(11); z.me.corpses=2; z.one(Damage{{{z.add(z.me,1113194),20}}});
    EXPECT_EQ(z.me.corpses,0); EXPECT_EQ(z.me.board.back().card,9224);
    z.me.corpses=7; ASSERT_TRUE(z.play(1078352)); EXPECT_EQ(z.me.corpses,2); EXPECT_EQ(z.me.board.size(),6);
    ASSERT_TRUE(z.play(1089144,z.me.board.front().id)); EXPECT_EQ(z.me.board.back().card,9241);
    Table w; ASSERT_TRUE(w.play(1120571)); EXPECT_EQ(w.me.board.size(),1);
    ASSERT_TRUE(w.play(1120571)); EXPECT_EQ(w.me.board.back().card,9235);
    ASSERT_TRUE(w.play(1116713)); ASSERT_EQ(w.me.board.size(),6);
    for(int i=0;i<3;++i) EXPECT_EQ(w.me.board[i+3].card,9226+i);
    Table y; y.add(y.foe); ASSERT_TRUE(y.play(1111326,2)); EXPECT_EQ(y.foe.hp,25);
    EXPECT_TRUE(y.foe.board.front().flags&Frozen); EXPECT_EQ(y.me.board.back().card,9221);
    ASSERT_TRUE(y.play(1117039,2)); EXPECT_EQ(y.foe.hp,24); EXPECT_EQ(y.me.board.back().card,9234);
    ASSERT_TRUE(y.play(1117062,2)); EXPECT_EQ(y.foe.hp,21); EXPECT_EQ(y.me.board.back().card,1000048);
    for(auto card:{1000493,1001084,1113191}) {
        Table x; ASSERT_TRUE(x.play(card)); EXPECT_EQ(x.me.board.size(),x.b.cards.at(card).count);
        EXPECT_EQ(x.me.board.front().card,x.b.cards.at(card).summons.front());
    }
}

TEST(Production, BranchesResumeExactlyOnce) {
    for(auto card:{1000036,1069593,1117037,1076288,1000151}) for(int answer:{1,2}) {
        Table t; auto ally=t.add(t.me);
        ASSERT_TRUE(t.play(card,t.b.cards.at(card).target=="unit"?ally:0));
        ASSERT_NE(t.s.prompt(),nullptr); EXPECT_EQ(t.s.prompt()->labels.size(),2);
        auto request=t.s.prompt()->id;
        EXPECT_FALSE(t.act({Move::Choose,0,answer,request+1}));
        ASSERT_TRUE(t.act({Move::Choose,0,answer,request})); EXPECT_FALSE(t.s.prompt());
        EXPECT_FALSE(t.act({Move::Choose,0,answer,request}));
        if(card==1000151) {EXPECT_EQ(t.s.power(t.b,ally),answer==1?8:4); EXPECT_EQ(t.s.find(ally)->hp,answer==1?5:9);}
        else if(card==1076288) {EXPECT_EQ(t.s.find(ally)->hp,answer==1?2:4); EXPECT_EQ(t.me.hand.size(),answer-1);}
        else if(card==1117037) EXPECT_EQ(t.me.board.size(),answer==1?2:7);
        else if(answer==1) EXPECT_EQ(t.s.power(t.b,ally),card==1000036?6:5);
        else EXPECT_EQ(t.me.board.back().card,card==1000036?9238:9217);
    }
}

TEST(Production, DrawAndCopyHaveSeparatePrivateInstances) {
    Table t; t.foe.deck={1000090,1000090};
    ASSERT_TRUE(t.play(1000030)); ASSERT_EQ(t.me.hand.size(),2); EXPECT_EQ(t.foe.deck.size(),2);
    EXPECT_NE(t.me.hand.front().instance,t.me.hand.back().instance);
    auto view=project(t.s,t.b,1,t.events); EXPECT_TRUE(view.players(0).hand().empty());
    for(auto& e:view.events()) if(e.type()==wire::EVENT_TYPE_COPY) EXPECT_EQ(e.value(),0);
    ASSERT_TRUE(t.play(1069566)); EXPECT_EQ(t.me.hand.size(),1); EXPECT_EQ(t.foe.deck.size(),2);
    ASSERT_TRUE(t.play(1095710)); EXPECT_EQ(t.foe.deck.size(),1); EXPECT_EQ(t.foe.fatigue,0);
    ASSERT_TRUE(t.play(1000233,t.add(t.me))); EXPECT_EQ(t.foe.hand.size(),1); EXPECT_EQ(t.foe.fatigue,1);
    ASSERT_TRUE(t.play(1001016)); EXPECT_EQ(t.me.hand.size(),2); EXPECT_EQ(t.foe.fatigue,3);
    t.foe.deck=Deck(5,1000090); ASSERT_TRUE(t.play(1120429)); EXPECT_EQ(t.foe.hand.size(),2);
    t.one(Damage{{{t.me.board.back().id,20}}}); EXPECT_EQ(t.me.hand.size(),2); EXPECT_EQ(t.foe.hand.size(),3);
    ASSERT_TRUE(t.play(1000679)); EXPECT_EQ(t.me.hand.size(),3);
    t.me.hp=18; t.me.board.front().hp=1; ASSERT_TRUE(t.play(1000400)); EXPECT_EQ(t.me.hand.size(),2);
    t.me.deck={1000090}; ASSERT_TRUE(t.play(1076293)); EXPECT_EQ(t.s.price(t.b,0,0).amount,1);
    t.foe.deck=Deck(4,9001); while(t.foe.hand.size()<handCap) t.foe.hand.push_back(t.foe.fresh(9001));
    ASSERT_TRUE(t.play(1001016)); EXPECT_EQ(t.count(EventKind::Burn),2); EXPECT_EQ(t.me.fatigue,2);
}

TEST(Production, TutorChoosesOnlyMatchingDeckEntries) {
    Table t(11); t.me.deck={1000090,1000048,1000048,1066854,1000401,1000172,1069501,1000834};
    ASSERT_TRUE(t.play(1000860)); EXPECT_EQ(t.me.hand.size(),2); EXPECT_EQ(t.me.deck.size(),6);
    ASSERT_TRUE(t.play(1000530)); ASSERT_EQ(t.me.hand.size(),1); EXPECT_EQ(t.me.hand.front().card,1066854);
    t.me.corpses=1; ASSERT_TRUE(t.play(1113188)); EXPECT_EQ(t.me.corpses,0);
    ASSERT_EQ(t.me.hand.size(),1); EXPECT_EQ(t.me.hand.front().card,1000401); EXPECT_EQ(t.me.hand.front().discount,1);
    t.me.corpses=1; ASSERT_TRUE(t.play(1113188)); EXPECT_EQ(t.me.corpses,1); EXPECT_TRUE(t.me.hand.empty());
    t.one(Damage{{{t.add(t.me,1081972),20}}}); ASSERT_EQ(t.me.hand.size(),1); EXPECT_EQ(t.me.hand.back().card,1000172);
    auto taelan=t.add(t.me,1066856); t.one(Damage{{{taelan,1}}}); t.one(Damage{{{taelan,30}}});
    EXPECT_EQ(t.me.hand.back().card,1000834);
    t.me.deck={1000648,1000825,1102228,1069607,1069501};
    ASSERT_TRUE(t.play(1120180)); EXPECT_EQ(t.me.hand.size(),3); EXPECT_EQ(t.me.deck.size(),2);
    ASSERT_TRUE(t.play(1120580,0,-1,Deck(9,9001))); EXPECT_EQ(t.me.hand.size(),10); EXPECT_EQ(t.me.deck.size(),1);
    t.me.deck.clear(); ASSERT_TRUE(t.play(1000860)); EXPECT_EQ(t.me.fatigue,0);
}

TEST(Production, RecruitingIsNotPlaying) {
    Table t; t.me.deck={1000834,1000339,1069501}; t.foe.deck={1069501,1000339};
    ASSERT_TRUE(t.play(1111355)); EXPECT_EQ(t.me.armor,6); EXPECT_EQ(t.me.deck.size(),2);
    ASSERT_TRUE(t.play(1000145)); EXPECT_EQ(t.me.board.size(),2); EXPECT_EQ(t.foe.deck.size(),2);
    EXPECT_EQ(t.foe.hp,30); EXPECT_EQ(t.me.hp,30);
    t.foe.hand={t.foe.fresh(1000783),t.foe.fresh(1069501)}; t.foe.hand.front().attack=2;
    ASSERT_TRUE(t.play(1102225)); ASSERT_EQ(t.foe.board.size(),1); EXPECT_EQ(t.foe.hp,30);
    EXPECT_EQ(t.foe.board.front().attack,t.b.cards.at(1000783).attack+2);
    t.foe.hand.push_back(t.foe.fresh(1000090)); ASSERT_TRUE(t.play(1113199));
    EXPECT_EQ(t.foe.hand.size(),1); EXPECT_EQ(t.foe.deck,Deck{1069501}); EXPECT_TRUE(t.foe.board.empty());
    while(t.me.board.size()<fieldCap) t.add(t.me);
    t.me.deck={1000090}; ASSERT_TRUE(t.play(1111355)); EXPECT_EQ(t.me.deck.size(),1); EXPECT_EQ(t.me.armor,12);
}

TEST(Production, HandGainsAndCostOfDiscard) {
    Table t; Deck extras{1000090,1000048,1069501};
    ASSERT_TRUE(t.play(1102196,0,-1,extras)); EXPECT_EQ(t.me.hand[0].attack,1); EXPECT_EQ(t.me.hand[2].health,0);
    ASSERT_TRUE(t.play(1127469,0,-1,extras)); EXPECT_EQ(t.me.hand[0].attack,0); EXPECT_EQ(t.me.hand[1].health,2);
    ASSERT_TRUE(t.play(1000592,0,-1,extras)); EXPECT_EQ(t.count(EventKind::Discard),1);
    ASSERT_TRUE(t.play(1111457,0,-1,extras)); EXPECT_EQ(t.count(EventKind::Discard),2); EXPECT_EQ(t.me.hand.size(),1);
    ASSERT_TRUE(t.play(1111469)); ASSERT_EQ(t.me.hand.size(),1); EXPECT_EQ(t.me.hand.front().card,9243);
    ASSERT_TRUE(t.play(1126891,0,-1,extras)); EXPECT_EQ(t.me.hand.size(),10); EXPECT_EQ(t.me.hand.back().card,9244);
    ASSERT_TRUE(t.play(1129166,0,-1,{1069553})); EXPECT_EQ(t.me.board.back().attack,t.b.cards.at(1129166).attack+1);
    Table z; z.me.hand={z.me.fresh(1000825)}; auto id=z.add(z.me);
    z.one(Damage{{{z.add(z.me,1120524),30}}}); EXPECT_EQ(z.s.find(id)->hp,2);
    z.one(Damage{{{z.add(z.me,1120971),30}}}); EXPECT_EQ(z.me.hand.back().card,1000564);
    ASSERT_TRUE(z.play(1000513)); ASSERT_TRUE(z.play(1129170)); ASSERT_TRUE(z.act({Move::End})); EXPECT_EQ(z.me.hand.size(),2);
}

TEST(Production, RandomGenerationOnlyReturnsEligibleCollectibles) {
    for(auto card:{1052262,1052263,1052264,1069672,1069742,1089145,1097376,1117307,1127088,1127470,1130790,1111364}) {
        for(int seed=0;seed<12;++seed) {
            Table t(6,seed); SCOPED_TRACE(t.b.cards.at(card).name);
            ASSERT_TRUE(t.play(card));
            if(card==1111364) {ASSERT_EQ(t.me.board.size(),3); t.one(Damage{{{t.me.board.front().id,3}}});}
            ASSERT_EQ(t.me.hand.size(),card==1089145?3:card==1111364?1:t.b.cards.at(card).count);
            const auto view=project(t.s,t.b,1,t.events); EXPECT_TRUE(view.players(0).hand().empty());
            for(auto& event:view.events()) if(event.type()==wire::EVENT_TYPE_GENERATE) EXPECT_EQ(event.value(),0);
            for(const auto& slot:t.me.hand) {
                const auto& c=t.b.cards.at(slot.card); EXPECT_TRUE(t.b.roster.cards.contains(c.id));
                if(card==1052262 || card==1117307 || card==1130790) {
                    EXPECT_EQ(c.faction,card==1130790?7:2); EXPECT_TRUE(c.kind=="spell" || c.kind=="secret");
                } else if(card==1052263) EXPECT_TRUE(c.isRace("DEMON"));
                else if(card==1069672) EXPECT_EQ(c.rarity,"LEGENDARY");
                else if(card==1089145) EXPECT_EQ(c.faction,1);
                else if(card==1097376 || card==1111364) EXPECT_TRUE(c.isRace("BEAST"));
                else if(card==1127088) EXPECT_TRUE(c.isRace("PIRATE"));
                else {EXPECT_FALSE(t.b.roster.cards.at(c.id).allows(6)); if(card==1127470) EXPECT_GE(c.cost,5);}
            }
        }
    }
}

TEST(Production, EveryCollectibleCanBePlayedAndRestored) {
    const auto& b=library();
    int playable=0;
    for(const auto& [id,rule]:b.roster.cards) {
        const auto& def=b.cards.at(id);
        SCOPED_TRACE(id);
        SCOPED_TRACE(def.name);
        Table t(def.faction?def.faction:1);
        t.add(t.me,1102228); t.add(t.me,1000048); t.add(t.me,1000648); t.add(t.me);
        t.add(t.foe); t.foe.board.back().attack=6; t.foe.board.back().hp=4;
        t.add(t.foe,1000648); t.add(t.foe,1069654); t.add(t.foe,1111459);
        t.me.hand={t.me.fresh(id)};
        if(def.effect=="flurry" || def.effect=="poison_blade") t.one(Gain{0,Resource::Equip,9002});
        if(def.effect=="hand_price") for(int i=0;i<3;++i) t.me.hand.push_back(t.me.fresh(9001));
        if(def.effect=="health_price") t.me.hp=15;
        t.me.corpses=t.me.faction==11?6:0;
        t.foe.hand={t.foe.fresh(1000090)};
        auto moves=legal(t.s,b,0);
        auto move=std::ranges::find(moves,Move::Play,&Command::kind);
        ASSERT_TRUE(b.scripts.contains(def.script));
        ++playable;
        ASSERT_NE(move,moves.end());
        auto invalid=*move; invalid.target=999999; EXPECT_FALSE(t.act(invalid));
        if(auto cost=t.s.price(b,0,0).amount) {
            t.me.mana=cost-1; EXPECT_FALSE(t.act(*move)); t.me.mana=manaCap;
        }
        ASSERT_TRUE(t.act(*move));
        EXPECT_FALSE(t.act(*move));
        for(int i=0;t.s.prompt() && i<12;++i) {
            auto choices=legal(t.s,b,t.s.actor()); ASSERT_FALSE(choices.empty());
            ASSERT_TRUE(t.act(choices.front()));
        }
        EXPECT_FALSE(t.s.prompt());
    }
    EXPECT_EQ(playable,673);
}
