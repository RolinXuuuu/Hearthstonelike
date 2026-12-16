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
