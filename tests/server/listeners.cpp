#include "production.hpp"
using namespace ember;
using namespace ember::production;

TEST(Listeners, DamageIncludesLethalButNotBlockedHits) {
    Table t; auto armorer=t.add(t.me,1000596),acolyte=t.add(t.me,1076316),shield=t.add(t.me,1000757);
    auto berserker=t.add(t.foe,1069645),gurubashi=t.add(t.foe,1000768);
    const int old=t.s.power(berserker),base=t.s.power(gurubashi);
    t.one(Damage{{{shield,5},{acolyte,30},{armorer,1},{gurubashi,1}}});
    EXPECT_EQ(t.me.armor,2); EXPECT_EQ(t.me.hand.size(),1); EXPECT_FALSE(t.s.find(acolyte));
    EXPECT_EQ(t.s.power(berserker),old+3); EXPECT_EQ(t.s.power(gurubashi),base+3);
    t.one(Status{armorer,Muted}); t.one(Damage{{{shield,1}}}); EXPECT_EQ(t.me.armor,2);
}

TEST(Listeners, CohortIsGoneBeforeSurvivorsReact) {
    Table t; auto ghoul=t.add(t.me,1000397),hyena=t.add(t.me,1001281);
    t.add(t.me,1000811); t.add(t.me,1111318); auto lost=t.add(t.me,1000811);
    auto undead=t.add(t.me,1102228),beast=t.add(t.me,1000648),enemy=t.add(t.foe,1000648);
    const int old=t.s.power(ghoul),hp=t.s.find(hyena)->hp,attack=t.s.power(hyena);
    t.one(Damage{{{undead,1},{enemy,1},{beast,1},{lost,30}}});
    EXPECT_EQ(t.s.power(ghoul),old+4); EXPECT_EQ(t.s.power(hyena),attack+2); EXPECT_EQ(t.s.find(hyena)->hp,hp+1);
    EXPECT_EQ(t.me.hand.size(),4); EXPECT_EQ(t.count("death"),4); EXPECT_EQ(t.count("summon"),1);
}

TEST(Listeners, EffectiveHealingAndOverflowAreIndependent) {
    Table t; auto cleric=t.add(t.me,1089147),warden=t.add(t.me,1001655); t.add(t.foe,1001650);
    const int old=t.s.power(warden);
    t.one(Heal{cleric,2}); EXPECT_EQ(t.me.hand.size(),1); EXPECT_TRUE(t.foe.hand.empty()); EXPECT_EQ(t.s.power(warden),old);
    t.one(Damage{{{cleric,1}}}); t.one(Heal{cleric,2});
    EXPECT_EQ(t.me.hand.size(),2); EXPECT_EQ(t.foe.hand.size(),1); EXPECT_EQ(t.s.power(warden),old+2);
    t.me.hp=29; t.one(Heal{1,1}); EXPECT_EQ(t.foe.hand.size(),1); EXPECT_EQ(t.s.power(warden),old+4);
    t.one(Status{cleric,Muted}); t.one(Heal{cleric,2}); EXPECT_EQ(t.me.hand.size(),2);
}

TEST(Listeners, CastWindowsAndSecretPrivacy) {
    Table t; auto a=t.add(t.me,1000405),b=t.add(t.me,1054837);
    t.add(t.me,1000932); t.add(t.me,1001029); t.add(t.me,1076321); t.add(t.me,1120426);
    auto initial=t.s.power(a),other=t.s.power(b);
    t.foe.secrets={1069607}; ASSERT_TRUE(t.play(1069501,2));
    EXPECT_EQ(t.s.power(a),initial); EXPECT_TRUE(t.me.hand.empty()); EXPECT_EQ(t.foe.hp,30);
    ASSERT_TRUE(t.play(1069501,2)); EXPECT_EQ(t.s.power(a),initial+1); EXPECT_EQ(t.s.power(b),other+2);
    EXPECT_EQ(t.count("summon"),1); EXPECT_EQ(t.count("death"),1); EXPECT_EQ(t.me.board.size(),6);
    ASSERT_EQ(t.me.hand.size(),2); EXPECT_EQ(t.me.hand.back().card,1069501);
    Table z; auto observer=z.add(z.foe,1000158); z.add(z.me,1130580); z.add(z.me,1117027);
    ASSERT_TRUE(z.play(1069607)); EXPECT_EQ(z.s.power(observer),2); EXPECT_EQ(z.foe.hp,29);
    auto v=project(z.s,z.b,1,z.events); EXPECT_EQ(v.players(0).secret_count(),1);
    EXPECT_TRUE(v.players(0).secrets().empty());
    for(auto& e:v.events()) EXPECT_NE(e.value(),1069607);
    ASSERT_TRUE(z.play(1000727,z.me.board.front().id)); EXPECT_EQ(z.me.board.back().card,9251);
    EXPECT_EQ(z.foe.hp,28); EXPECT_EQ(z.s.find(observer)->hp,1);
}

TEST(Listeners, PlayingAndSummoningHaveDistinctWindows) {
    Table t; ASSERT_TRUE(t.play(1000791)); auto quest=t.me.board.front().id; EXPECT_EQ(t.s.power(quest),2);
    auto elemental=t.add(t.me,1000774),steam=t.add(t.me,1120881); t.add(t.me,1000556);
    auto attack=t.s.power(elemental); t.one(Summon{0,1000512,0,false}); EXPECT_EQ(t.s.power(steam),1);
    ASSERT_TRUE(t.play(1000512,2)); EXPECT_EQ(t.s.power(quest),3); EXPECT_EQ(t.s.power(steam),2);
    EXPECT_EQ(t.me.board.back().card,9252); ASSERT_TRUE(t.play(1000299)); EXPECT_EQ(t.s.power(elemental),attack+1);
    Table z; z.add(z.me,1001009); z.add(z.me,1001073); z.add(z.me,1001241); auto tide=z.add(z.me,1069675);
    auto original=z.s.power(tide); z.one(Summon{0,1069668,0,false});
    EXPECT_EQ(z.me.hand.size(),1); EXPECT_TRUE(z.me.board.back().flags&Charge); EXPECT_EQ(z.foe.hp,29);
    ASSERT_TRUE(z.play(1102228)); EXPECT_EQ(z.s.power(tide),original+2); EXPECT_EQ(z.foe.hp,28);
    ASSERT_TRUE(z.play(1000090)); EXPECT_FALSE(z.me.board.back().flags&Charge); EXPECT_EQ(z.foe.hp,27);
    Table w; w.add(w.me,1127589); w.add(w.me,1001073); ASSERT_TRUE(w.play(1000825));
    EXPECT_EQ(w.me.board.back().card,9253); EXPECT_EQ(w.foe.hp,28);
}

TEST(Listeners, HeroActionsAndTurnBoundaries) {
    Table t; t.add(t.me,1058489); auto dog=t.add(t.me,1069586),thug=t.add(t.me,1097343);
    const auto first=t.s.power(dog),second=t.s.power(thug);
    t.add(t.me,1120574); t.add(t.me,1102191); t.me.bonusAttack=1;
    ASSERT_TRUE(t.act({Move::Attack,1,2})); EXPECT_EQ(t.me.armor,4); EXPECT_EQ(t.me.hand.size(),1);
    EXPECT_EQ(t.s.power(dog),first+1); EXPECT_EQ(t.s.power(thug),second+1); EXPECT_EQ(t.me.board.back().card,9254);
    ASSERT_TRUE(t.act({Move::Power})); EXPECT_EQ(t.foe.hp,24);
    Table z(11); auto a=z.add(z.me,1000526),b=z.add(z.me,1130823);
    const int attack=z.s.power(a),start=z.s.power(b);
    z.add(z.me,1078353); z.me.corpses=1; z.add(z.foe,1120581);
    ASSERT_TRUE(z.act({Move::End})); EXPECT_EQ(z.foe.board.size(),7);
    EXPECT_EQ(z.me.corpses,0); EXPECT_EQ(z.me.board.back().card,9236);
    ASSERT_TRUE(z.act({Move::End})); EXPECT_EQ(z.s.power(a),attack+2); EXPECT_EQ(z.s.power(b),start+2);
    for(auto card:{1000351,1000469,1001634,1095746}) {
        Table w; w.add(w.me,card); auto ally=w.add(w.me); ASSERT_TRUE(w.act({Move::End}));
        EXPECT_EQ(w.s.power(ally),card==1000351 || card==1095746?5:4);
        EXPECT_EQ(w.s.find(ally)->hp,card==1000351?5:6);
    }
    Table w; w.me.hp=24; w.add(w.me,1000797); auto mage=w.add(w.me,1001737); w.me.secrets={1069607};
    int power=w.s.power(mage); ASSERT_TRUE(w.act({Move::End})); ASSERT_TRUE(w.act({Move::End}));
    EXPECT_EQ(w.me.hp,27); EXPECT_EQ(w.s.power(mage),power+2);
}
