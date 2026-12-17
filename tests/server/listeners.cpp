#include "production.hpp"
using namespace ember;
using namespace ember::production;

TEST(Listeners, DamageIncludesLethalButNotBlockedHits) {
    Table t; auto armorer=t.add(t.me,1000596),acolyte=t.add(t.me,1076316),shield=t.add(t.me,1000757);
    auto berserker=t.add(t.foe,1069645),gurubashi=t.add(t.foe,1000768);
    const int old=t.s.power(t.b,berserker),base=t.s.power(t.b,gurubashi);
    t.one(Damage{{{shield,5},{acolyte,30},{armorer,1},{gurubashi,1}}});
    EXPECT_EQ(t.me.armor,2); EXPECT_EQ(t.me.hand.size(),1); EXPECT_FALSE(t.s.find(acolyte));
    EXPECT_EQ(t.s.power(t.b,berserker),old+3); EXPECT_EQ(t.s.power(t.b,gurubashi),base+3);
    t.one(Status{armorer,Muted}); t.one(Damage{{{shield,1}}}); EXPECT_EQ(t.me.armor,2);
}

TEST(Listeners, CohortIsGoneBeforeSurvivorsReact) {
    Table t; auto ghoul=t.add(t.me,1000397),hyena=t.add(t.me,1001281);
    t.add(t.me,1000811); t.add(t.me,1111318); auto lost=t.add(t.me,1000811);
    auto undead=t.add(t.me,1102228),beast=t.add(t.me,1000648),enemy=t.add(t.foe,1000648);
    const int old=t.s.power(t.b,ghoul),hp=t.s.find(hyena)->hp,attack=t.s.power(t.b,hyena);
    t.one(Damage{{{undead,1},{enemy,1},{beast,1},{lost,30}}});
    EXPECT_EQ(t.s.power(t.b,ghoul),old+4); EXPECT_EQ(t.s.power(t.b,hyena),attack+2); EXPECT_EQ(t.s.find(hyena)->hp,hp+1);
    // Three friendly deaths. Both the mummy and the fallen cult leader are undead.
    EXPECT_EQ(t.me.hand.size(),5); EXPECT_EQ(t.count(EventKind::Death),4); EXPECT_EQ(t.count(EventKind::Summon),1);
    Table isolated; isolated.add(isolated.me,1111318);
    auto friendly=isolated.add(isolated.me,1000811),opponent=isolated.add(isolated.foe,1102228);
    isolated.one(Damage{{{friendly,20},{opponent,1}}}); EXPECT_EQ(isolated.me.hand.size(),1);
}

TEST(Listeners, EffectiveHealingAndOverflowAreIndependent) {
    Table t; auto cleric=t.add(t.me,1089147),warden=t.add(t.me,1001655); t.add(t.foe,1001650);
    const int old=t.s.power(t.b,warden);
    t.one(Heal{cleric,2}); EXPECT_EQ(t.me.hand.size(),1); EXPECT_TRUE(t.foe.hand.empty()); EXPECT_EQ(t.s.power(t.b,warden),old);
    t.one(Damage{{{cleric,1}}}); t.one(Heal{cleric,2});
    EXPECT_EQ(t.me.hand.size(),2); EXPECT_EQ(t.foe.hand.size(),1); EXPECT_EQ(t.s.power(t.b,warden),old+2);
    t.me.hp=29; t.one(Heal{1,1}); EXPECT_EQ(t.foe.hand.size(),1); EXPECT_EQ(t.s.power(t.b,warden),old+4);
    t.one(Status{cleric,Muted}); t.one(Heal{cleric,2}); EXPECT_EQ(t.me.hand.size(),2);
}

TEST(Listeners, CastWindowsAndSecretPrivacy) {
    Table t; auto a=t.add(t.me,1000405),b=t.add(t.me,1054837);
    t.add(t.me,1000932); t.add(t.me,1001029); t.add(t.me,1076321); t.add(t.me,1120426);
    auto initial=t.s.power(t.b,a),other=t.s.power(t.b,b);
    t.foe.secrets={1069607}; ASSERT_TRUE(t.play(1069501,2));
    EXPECT_EQ(t.s.power(t.b,a),initial); EXPECT_TRUE(t.me.hand.empty()); EXPECT_EQ(t.foe.hp,30);
    ASSERT_TRUE(t.play(1069501,2)); EXPECT_EQ(t.s.power(t.b,a),initial+1); EXPECT_EQ(t.s.power(t.b,b),other+2);
    EXPECT_EQ(t.count(EventKind::Summon),1); EXPECT_EQ(t.count(EventKind::Death),1); EXPECT_EQ(t.me.board.size(),6);
    ASSERT_EQ(t.me.hand.size(),2); EXPECT_EQ(t.me.hand.back().card,1069501);
    Table z; auto observer=z.add(z.foe,1000158); z.add(z.me,1130580); z.add(z.me,1117027);
    ASSERT_TRUE(z.play(1069607)); EXPECT_EQ(z.s.power(z.b,observer),2); EXPECT_EQ(z.foe.hp,29);
    auto v=project(z.s,z.b,1,z.events); EXPECT_EQ(v.players(0).secret_count(),1);
    EXPECT_TRUE(v.players(0).secrets().empty());
    for(auto& e:v.events()) EXPECT_NE(e.value(),1069607);
    ASSERT_TRUE(z.play(1000727,z.me.board.front().id)); EXPECT_EQ(z.me.board.back().card,9251);
    EXPECT_EQ(z.foe.hp,28); EXPECT_EQ(z.s.find(observer)->hp,1);
}

TEST(Listeners, PlayingAndSummoningHaveDistinctWindows) {
    Table t; ASSERT_TRUE(t.play(1000791)); auto quest=t.me.board.front().id; EXPECT_EQ(t.s.power(t.b,quest),2);
    auto elemental=t.add(t.me,1000774),steam=t.add(t.me,1120881); t.add(t.me,1000556);
    auto attack=t.s.power(t.b,elemental); t.one(Summon{0,1000512,0,false}); EXPECT_EQ(t.s.power(t.b,steam),1);
    ASSERT_TRUE(t.play(1000512,2)); EXPECT_EQ(t.s.power(t.b,quest),3); EXPECT_EQ(t.s.power(t.b,steam),2);
    EXPECT_EQ(t.me.board.back().card,9252); ASSERT_TRUE(t.play(1000299)); EXPECT_EQ(t.s.power(t.b,elemental),attack+1);
    Table z; z.add(z.me,1001009); z.add(z.me,1001073); z.add(z.me,1001241); auto tide=z.add(z.me,1069675);
    auto original=z.s.power(z.b,tide); z.one(Summon{0,1069668,0,false});
    EXPECT_EQ(z.me.hand.size(),1); EXPECT_TRUE(z.me.board.back().flags&Charge); EXPECT_EQ(z.foe.hp,29);
    ASSERT_TRUE(z.play(1102228)); EXPECT_EQ(z.s.power(z.b,tide),original+2); EXPECT_EQ(z.foe.hp,28);
    ASSERT_TRUE(z.play(1000090)); EXPECT_FALSE(z.me.board.back().flags&Charge); EXPECT_EQ(z.foe.hp,27);
    Table w; w.add(w.me,1127589); w.add(w.me,1001073); ASSERT_TRUE(w.play(1000825));
    EXPECT_EQ(w.me.board.back().card,9253); EXPECT_EQ(w.foe.hp,28);
}

TEST(Listeners, HeroActionsAndTurnBoundaries) {
    Table t; t.add(t.me,1058489); auto dog=t.add(t.me,1069586),thug=t.add(t.me,1097343);
    const auto first=t.s.power(t.b,dog),second=t.s.power(t.b,thug);
    t.add(t.me,1120574); t.add(t.me,1102191); t.me.bonusAttack=1;
    ASSERT_TRUE(t.act({Move::Attack,1,2})); EXPECT_EQ(t.me.armor,4); EXPECT_EQ(t.me.hand.size(),1);
    EXPECT_EQ(t.s.power(t.b,dog),first+1); EXPECT_EQ(t.s.power(t.b,thug),second+1); EXPECT_EQ(t.me.board.back().card,9254);
    ASSERT_TRUE(t.act({Move::Power})); EXPECT_EQ(t.foe.hp,24);
    Table z(11); auto a=z.add(z.me,1000526),b=z.add(z.me,1130823);
    const int attack=z.s.power(z.b,a),start=z.s.power(z.b,b);
    z.add(z.me,1078353); z.me.corpses=1; z.add(z.foe,1120581);
    ASSERT_TRUE(z.act({Move::End})); EXPECT_EQ(z.foe.board.size(),7);
    EXPECT_EQ(z.me.corpses,0); EXPECT_EQ(z.me.board.back().card,9236);
    ASSERT_TRUE(z.act({Move::End})); EXPECT_EQ(z.s.power(z.b,a),attack+2); EXPECT_EQ(z.s.power(z.b,b),start+2);
    for(auto card:{1000351,1000469,1001634,1095746}) {
        Table w; w.add(w.me,card); auto ally=w.add(w.me); ASSERT_TRUE(w.act({Move::End}));
        EXPECT_EQ(w.s.power(w.b,ally),card==1000351 || card==1095746?5:4);
        EXPECT_EQ(w.s.find(ally)->hp,card==1000351?5:6);
    }
    Table w; w.me.hp=24; w.add(w.me,1000797); auto mage=w.add(w.me,1001737); w.me.secrets={1069607};
    int power=w.s.power(w.b,mage); ASSERT_TRUE(w.act({Move::End})); ASSERT_TRUE(w.act({Move::End}));
    EXPECT_EQ(w.me.hp,27); EXPECT_EQ(w.s.power(w.b,mage),power+2);
}

TEST(Listeners, TemporaryAttackExpiresOnBothSides) {
    Table t; auto addict=t.add(t.me,1000012),enemy=t.add(t.foe),friendId=t.add(t.me);
    auto initial=t.s.power(t.b,addict);
    ASSERT_TRUE(t.play(1000239,1)); ASSERT_TRUE(t.play(1000239,friendId));
    ASSERT_TRUE(t.play(1000348,enemy)); ASSERT_TRUE(t.play(1069649,enemy));
    ASSERT_TRUE(t.play(1000742)); ASSERT_TRUE(t.play(1001171));
    EXPECT_EQ(t.s.power(t.b,addict),initial+13); EXPECT_EQ(t.s.power(t.b,friendId),12);
    EXPECT_EQ(t.s.power(t.b,enemy),8); EXPECT_EQ(t.s.power(t.b,1),5);
    ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.s.power(t.b,addict),initial);
    EXPECT_EQ(t.s.power(t.b,friendId),4); EXPECT_EQ(t.s.power(t.b,enemy),4); EXPECT_EQ(t.s.power(t.b,1),0);
}

TEST(Listeners, ProtectionAndConcealmentExpireAtDifferentTimes) {
    Table t; auto beast=t.add(t.me,1000648),ally=t.add(t.me),hidden=t.add(t.me,1069654);
    ASSERT_TRUE(t.play(1000903,beast)); ASSERT_TRUE(t.play(1001026)); ASSERT_TRUE(t.play(1000990));
    t.one(Damage{{{beast,5},{ally,9}}}); EXPECT_EQ(t.count(EventKind::Damage),1); EXPECT_EQ(t.s.find(ally)->hp,1);
    ASSERT_TRUE(t.act({Move::End})); EXPECT_FALSE(t.me.mods.has(PlayerMod::DamageFloor)); EXPECT_FALSE(t.s.find(beast)->flags&Immune);
    EXPECT_TRUE(t.s.find(beast)->flags&Hidden); ASSERT_TRUE(t.act({Move::End})); EXPECT_FALSE(t.s.find(beast)->flags&Hidden);
    EXPECT_TRUE(t.s.find(hidden)->flags&Hidden); ASSERT_TRUE(t.play(1000887,ally));
    t.foe.secrets={1069608}; ASSERT_TRUE(t.play(1000896)); EXPECT_TRUE(t.foe.secrets.empty());
    EXPECT_FALSE(t.s.find(ally)->flags&Hidden); EXPECT_FALSE(t.s.find(hidden)->flags&Hidden); EXPECT_EQ(t.me.hand.size(),1);
}

TEST(Listeners, DelayedDestructionAndTemporaryControl) {
    Table t; auto target=t.add(t.foe),saved=t.add(t.foe),temp=t.add(t.me),small=t.add(t.foe,1000648);
    ASSERT_TRUE(t.play(1000982,target)); ASSERT_TRUE(t.play(1000982,saved)); ASSERT_TRUE(t.play(1001189,saved));
    ASSERT_TRUE(t.play(1000846,temp)); EXPECT_EQ(t.s.power(t.b,temp),8);
    EXPECT_FALSE(t.play(1000220,target)); ASSERT_TRUE(t.play(1000220,small)); ASSERT_TRUE(t.act({Move::Attack,small,2}));
    ASSERT_TRUE(t.act({Move::End})); EXPECT_FALSE(t.s.find(temp)); EXPECT_TRUE(t.s.find(target));
    EXPECT_EQ(t.foe.board.back().id,small); ASSERT_TRUE(t.act({Move::End}));
    EXPECT_FALSE(t.s.find(target)); EXPECT_TRUE(t.s.find(saved));
    Table z; auto borrowed=z.add(z.foe,1000648); ASSERT_TRUE(z.play(1000220,borrowed));
    while(z.foe.board.size()<fieldCap) z.add(z.foe);
    ASSERT_TRUE(z.act({Move::End})); EXPECT_FALSE(z.s.find(borrowed)); EXPECT_EQ(z.foe.board.size(),fieldCap);
}

TEST(Listeners, AddedDeathEffectsBelongToTheInstance) {
    Table t; auto id=t.add(t.me),right=t.add(t.me);
    ASSERT_TRUE(t.play(1000381)); ASSERT_TRUE(t.play(1000404,id)); ASSERT_TRUE(t.play(1111369,id));
    EXPECT_EQ(t.s.find(id)->hp,11); EXPECT_TRUE(t.s.find(id)->flags&Guard);
    ASSERT_TRUE(t.play(1001189,right)); t.one(Damage{{{id,20},{right,20}}});
    ASSERT_EQ(t.me.board.size(),3); EXPECT_EQ(t.me.board[0].card,9207); EXPECT_EQ(t.me.board[1].card,1000090);
    EXPECT_EQ(t.me.board[2].card,9255); EXPECT_TRUE(!t.me.board[1].mods.has(UnitMod::SummonOnDeath));
    auto x=t.me.board[1].id; ASSERT_TRUE(t.play(1000404,x)); ASSERT_TRUE(t.play(1000077,x));
    t.one(Damage{{{x,1}}}); EXPECT_EQ(t.me.board.size(),2);
    ASSERT_TRUE(t.play(1000404,t.me.board.front().id)); ASSERT_TRUE(t.play(1000415,t.me.board.front().id));
    EXPECT_EQ(t.count(EventKind::Death),0); EXPECT_EQ(t.me.hand.front().card,9207);
}

TEST(Listeners, CombatKeywordsRequireActualHits) {
    for(auto card:{1001098,1001133,1000395}) {
        Table t; auto id=t.add(t.me,card),defender=t.add(t.foe); t.one(Modify{id,0,10});
        t.one(Status{defender,Shield}); ASSERT_TRUE(t.act({Move::Attack,id,defender}));
        ASSERT_TRUE(t.s.find(defender)); EXPECT_EQ(t.s.find(defender)->hp,5); EXPECT_FALSE(t.s.find(defender)->flags&Frozen);
        ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::Attack,defender,id}));
        if(card==1000395) {ASSERT_TRUE(t.s.find(defender)); EXPECT_TRUE(t.s.find(defender)->flags&Frozen);}
        else EXPECT_FALSE(t.s.find(defender));
    }
    Table t; auto ally=t.add(t.me),undead=t.add(t.me,1102228);
    EXPECT_FALSE(t.play(1117308,ally)); ASSERT_TRUE(t.play(1117308,undead)); EXPECT_TRUE(t.s.find(undead)->flags&Poison);
    ASSERT_TRUE(t.play(1054863,ally)); EXPECT_TRUE(t.s.find(ally)->flags&Poison);
    ASSERT_TRUE(t.play(1126976,2)); EXPECT_TRUE(t.foe.frozen); EXPECT_EQ(t.me.board.back().card,1000395);
    for(auto card:{1089148,1129176}) {
        Table z; auto id=z.add(z.me,card); z.add(z.foe); auto center=z.add(z.foe); z.add(z.foe);
        ASSERT_TRUE(z.act({Move::Attack,id,center})); EXPECT_EQ(z.count(EventKind::Damage),4);
    }
}

TEST(Listeners, TargetRestrictionsAndAttackBudget) {
    Table t(2); auto fairy=t.add(t.foe,1076329); t.add(t.foe,1112925);
    EXPECT_FALSE(t.play(1069501,fairy)); EXPECT_FALSE(t.act({Move::Power,0,fairy}));
    ASSERT_TRUE(t.play(1000339,fairy)); EXPECT_EQ(t.s.find(fairy)->hp,t.b.cards.at(1076329).health-1);
    ASSERT_TRUE(t.play(1078342)); EXPECT_TRUE(t.me.board.front().flags&Elusive);
    EXPECT_FALSE(t.play(1000727,t.me.board.front().id));
    auto watcher=t.add(t.me,1000605); EXPECT_FALSE(t.act({Move::Attack,watcher,2}));
    t.one(Status{watcher,Muted}); t.add(t.foe,1000048); EXPECT_FALSE(t.act({Move::Attack,watcher,2}));
    t.add(t.me,1102184); ASSERT_TRUE(t.act({Move::Attack,watcher,2}));
    Table z; auto fire=z.add(z.me,1000374); EXPECT_FALSE(z.act({Move::Attack,fire,2}));
    ASSERT_TRUE(z.act({Move::End})); EXPECT_EQ(z.foe.hp,22);
    Table w; auto wolf=w.add(w.me,1001155); auto enemy=w.add(w.foe,1000648);
    ASSERT_TRUE(w.act({Move::Attack,wolf,enemy})); EXPECT_EQ(w.s.power(w.b,wolf),4);
    EXPECT_TRUE(project(w.s,w.b,0,{}).players(0).board(0).ready());
    w.one(Heal{wolf,1}); EXPECT_FALSE(w.act({Move::Attack,wolf,2}));
    w.one(Damage{{{wolf,1}}}); ASSERT_TRUE(w.act({Move::Attack,wolf,2})); EXPECT_FALSE(w.act({Move::Attack,wolf,2}));
}

TEST(Listeners, AurasTrackBothTribesAndRemoval) {
    Table t; auto a=t.add(t.me,1000736); t.add(t.me,1076270); t.add(t.me,1000510); auto foe=t.add(t.foe,1102228);
    EXPECT_EQ(t.s.power(t.b,a),8); t.one(Status{a,Muted}); EXPECT_EQ(t.s.power(t.b,a),5);
    t.one(Damage{{{foe,1}}}); EXPECT_EQ(t.s.power(t.b,a),5);
    auto beast=t.add(t.me,1000606); auto far=t.add(t.me,1000648); t.add(t.me,1001008); auto team=t.add(t.me,1069537);
    EXPECT_EQ(t.s.power(t.b,far),5); EXPECT_EQ(t.s.power(t.b,team),t.b.cards.at(1069537).attack+2);
    t.one(Status{beast,Muted}); EXPECT_EQ(t.s.power(t.b,far),4);
    Table z; auto demon=z.add(z.me,1000048); z.add(z.me,1054835); EXPECT_EQ(z.s.power(z.b,demon),2);
    ASSERT_TRUE(z.play(1000606)); auto summoned=z.me.board.back().id;
    EXPECT_FALSE(z.act({Move::Attack,summoned,2})); ASSERT_TRUE(z.play(1000699));
    auto rhino=z.me.board.back().id; EXPECT_TRUE(z.s.canAct(0,z.me.board[2]));
    z.one(Status{rhino,Muted}); EXPECT_FALSE(z.act({Move::Attack,summoned,2}));
    z.add(z.me,1000699); ASSERT_TRUE(z.act({Move::Attack,summoned,2}));
}

TEST(Listeners, ConditionalPowerAndSpellPowerStack) {
    for(auto [card,delta]:std::vector<std::pair<Id,int>>{{1000790,3},{1076303,3},{1001688,5},{1069643,6}}) {
        Table t; auto id=t.add(t.me,card); int before=t.s.power(t.b,id); t.one(Modify{id,0,2});
        t.one(Damage{{{id,1}}}); EXPECT_EQ(t.s.power(t.b,id),before+delta); t.one(Heal{id,1}); EXPECT_EQ(t.s.power(t.b,id),before);
    }
    Table t; auto self=t.add(t.me,1000886); t.one(Damage{{{self,1}}}); EXPECT_EQ(t.s.power(t.b,self),t.s.find(self)->hp);
    auto tar=t.add(t.me,1076319); ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.s.power(t.b,tar),3);
    Table z; auto mage=z.add(z.me,1000436); ASSERT_TRUE(z.play(1062442)); ASSERT_TRUE(z.play(1000915,0,1));
    EXPECT_EQ(z.s.spellPower(0),8); ASSERT_TRUE(z.play(1069501,2)); EXPECT_EQ(z.foe.hp,16);
    z.one(Status{mage,Muted}); EXPECT_EQ(z.s.spellPower(0),2); ASSERT_TRUE(z.play(1000618)); EXPECT_EQ(z.me.overload,3);
    z.me.hp=15; auto blocker=z.add(z.foe,1113197); z.one(Heal{1,3}); EXPECT_EQ(z.me.hp,15);
    z.one(Status{blocker,Muted}); z.one(Heal{1,3}); EXPECT_EQ(z.me.hp,18);
    Table w; auto smith=w.add(w.me,1000061),pirate=w.add(w.me,1127089); ASSERT_TRUE(w.play(1000724));
    auto deckhand=w.me.board.back().id; EXPECT_FALSE(w.act({Move::Attack,deckhand,2}));
    w.one(Gain{0,Resource::Equip,9002}); w.one(Damage{{{smith,1}}}); EXPECT_EQ(w.s.weaponPower(w.b,0),3);
    EXPECT_EQ(w.s.power(w.b,pirate),w.b.cards.at(1127089).attack+2); ASSERT_TRUE(w.act({Move::Attack,deckhand,2}));
}

TEST(Prices, HandEdgesAndChangingBoard) {
    Table t(10); t.me.hand={t.me.fresh(1069740),t.me.fresh(1069740),t.me.fresh(1069740)};
    t.me.mana=2; auto id=t.add(t.foe); t.me.hp=20;
    const auto v=project(t.s,t.b,0,{});
    EXPECT_EQ(v.players(0).hand(0).cost(),1); EXPECT_EQ(v.players(0).hand(1).cost(),3); EXPECT_EQ(v.players(0).hand(2).cost(),1);
    EXPECT_FALSE(t.act({Move::Play,1,id,0,t.me.hand[1].instance}));
    ASSERT_TRUE(t.act({Move::Play,0,id,0,t.me.hand.front().instance})); EXPECT_EQ(t.me.hp,23); EXPECT_EQ(t.me.mana,1);
    ASSERT_TRUE(t.act({Move::Play,0,id,0,t.me.hand.front().instance})); EXPECT_EQ(t.me.mana,0);
    Table w(11); w.me.hp=17; w.me.corpses=5;
    w.me.hand={w.me.fresh(1000211),w.me.fresh(1000993),w.me.fresh(1001372),w.me.fresh(1130583),w.me.fresh(1102230)};
    w.add(w.foe); w.add(w.me,1111459); w.add(w.me); w.one(Gain{0,Resource::Equip,1000304});
    w.one(Gain{0,Resource::Corpses,-4});
    const auto view=project(w.s,w.b,0,{});
    const int expected[]={8,8,7,5,0};
    for(int i=0;i<5;++i) EXPECT_EQ(view.players(0).hand(i).cost(),expected[i]);
    ASSERT_TRUE(w.act({Move::Play,3,0,0,w.me.hand[3].instance})); EXPECT_EQ(w.me.mana,5);
    EXPECT_EQ(w.s.price(w.b,0,0).amount,7); EXPECT_EQ(w.s.price(w.b,0,1).amount,9);
}

TEST(Modifiers, TransformInheritsTheNewDefinitionAndOnlyKeepsAttackBudget) {
    for(Id destination:{1113180,1127593,1000048}) {
        SCOPED_TRACE(destination);
        Table t;
        auto source=t.add(t.me);
        ASSERT_TRUE(t.act({Move::Attack,source,2}));
        t.one(Modify{source,3,1});
        t.one(ZoneChange{0,ZoneOp::Temporary,source,4});
        t.one(ZoneChange{0,ZoneOp::Legacy,source,1000090});
        t.one(Transform{source,destination});
        t.one(Summon{0,destination,0,false});
        ASSERT_EQ(t.me.board.size(),2);
        const auto& fresh=t.me.board.back();
        auto expected=fresh;
        expected.id=source;
        expected.fresh=false;
        expected.attacks=1;
        expected.ready=false;
        EXPECT_EQ(t.me.board.front(),expected);
        EXPECT_FALSE(t.act({Move::Attack,source,2}));
        EXPECT_EQ(restore(snapshot(t.s)),t.s);
    }
}

TEST(Modifiers, RebirthDropsOldInstanceChangesAndReappliesOnlyLiveAuras) {
    Table t;
    auto aura=t.add(t.me,1069544);
    auto old=t.add(t.me,1102228);
    t.one(Modify{old,2,3});
    t.one(ZoneChange{0,ZoneOp::Temporary,old,4});
    t.one(ZoneChange{0,ZoneOp::Temporary,old,2});
    t.one(Status{old,SpellPower});
    EXPECT_EQ(t.s.power(t.b,old),10);
    EXPECT_EQ(t.s.spellPower(0),1);
    t.one(Damage{{{old,30}}});
    ASSERT_FALSE(t.s.find(old));
    ASSERT_EQ(t.me.board.size(),2);
    auto current=t.me.board.back().id;
    EXPECT_NE(current,old);
    EXPECT_EQ(t.s.power(t.b,current),2);
    EXPECT_EQ(t.s.find(current)->hp,2);
    EXPECT_EQ(t.s.find(current)->flags&Reborn,0);
    EXPECT_EQ(t.s.spellPower(0),0);
    t.one(Status{aura,Muted});
    EXPECT_EQ(t.s.power(t.b,current),1);
    EXPECT_EQ(t.s.find(current)->hp,1);
    ASSERT_TRUE(t.act({Move::End}));
    EXPECT_EQ(t.s.power(t.b,current),1);
}

TEST(Prices, ProjectionLegalityAndDebitUseTheSamePayment) {
    // A mana payment may spend the last crystal. A life payment cannot be lethal.
    for(bool healed:{false,true}) for(bool returned:{false,true}) for(int discount:{0,1,9}) {
        SCOPED_TRACE("healed="+std::to_string(healed)+" returned="+std::to_string(returned)+
                     " discount="+std::to_string(discount));
        Table t;
        t.me.heroHealed=healed;
        const Id id=returned?1130593:1117395;
        auto slot=t.me.fresh(id);
        slot.blood=returned;
        slot.discount=discount;
        t.me.hand.push_back(slot);
        auto amount=std::max(0,(returned?5:3)-discount);
        const bool life=healed || returned;
        const auto payment=t.s.price(t.b,0,0);
        EXPECT_EQ(payment,(CardPrice{amount,life}));
        const auto view=project(t.s,t.b,0,{});
        ASSERT_EQ(view.players(0).hand_size(),1);
        EXPECT_EQ(view.players(0).hand(0).cost(),amount);
        EXPECT_EQ(view.players(0).hand(0).life_cost(),life);
        EXPECT_EQ(project(t.s,t.b,1,{}).players(0).hand_size(),0);

        const Command play{Move::Play,0,0,0,slot.instance};
        if(amount) {
            t.me.hp=life?amount:hpCap;
            t.me.mana=life?manaCap:amount-1;
            EXPECT_FALSE(payment.affordable(t.me));
            EXPECT_FALSE(std::ranges::any_of(legal(t.s,t.b,0),[&](const auto& move){return move==play;}));
            EXPECT_FALSE(t.act(play));
        }
        t.me.hp=life?amount+1:hpCap;
        t.me.mana=life?0:amount;
        EXPECT_TRUE(payment.affordable(t.me));
        EXPECT_TRUE(std::ranges::any_of(legal(t.s,t.b,0),[&](const auto& move){return move==play;}));
        ASSERT_TRUE(t.act(play));
        EXPECT_EQ(t.me.mana,0);
        EXPECT_EQ(t.me.hp,life?1:hpCap);
        EXPECT_EQ(t.count(EventKind::LifeCost),life?1:0);
        EXPECT_FALSE(t.act(play));
    }
}

TEST(Prices, AuraFloorsAndFirstPlay) {
    Table t; auto portal=t.add(t.me,1000969); t.add(t.me,1000614); t.add(t.me,1000037);
    t.me.hand={t.me.fresh(1000090),t.me.fresh(1000090),t.me.fresh(1000727),t.me.fresh(1069623)};
    EXPECT_EQ(t.s.price(t.b,0,0).amount,1); EXPECT_EQ(t.s.price(t.b,0,2).amount,1); EXPECT_EQ(t.s.price(t.b,0,3).amount,0);
    ASSERT_TRUE(t.act({Move::Play,0,0,0,t.me.hand.front().instance})); EXPECT_EQ(t.me.mana,9);
    EXPECT_EQ(t.s.price(t.b,0,0).amount,2); t.one(Status{portal,Muted}); EXPECT_EQ(t.s.price(t.b,0,0).amount,4);
    t.add(t.foe,1000715); t.add(t.me,1001122); EXPECT_EQ(t.s.price(t.b,0,0).amount,8);
    t.foe.hand={t.foe.fresh(1000090)}; EXPECT_EQ(t.s.price(t.b,1,0).amount,5);
}

TEST(Prices, DiscountsConsumeOnlyEligibleCards) {
    Table t; ASSERT_TRUE(t.play(1069623)); ASSERT_TRUE(t.play(1000090));
    t.foe.secrets={1069607}; ASSERT_TRUE(t.play(1069501,2)); EXPECT_EQ(t.me.mana,8); EXPECT_EQ(t.foe.hp,30);
    ASSERT_TRUE(t.play(1069501,2)); EXPECT_EQ(t.me.mana,6);
    ASSERT_TRUE(t.play(1089146)); ASSERT_TRUE(t.play(1069501,2)); EXPECT_EQ(t.me.mana,9);
    ASSERT_TRUE(t.play(1000748)); ASSERT_TRUE(t.play(1069608)); EXPECT_EQ(t.me.mana,10);
    ASSERT_TRUE(t.play(1120460)); ASSERT_TRUE(t.play(1000904,2)); EXPECT_EQ(t.me.mana,10);
    Table w; ASSERT_TRUE(w.play(1069588)); ASSERT_TRUE(w.play(1103098)); ASSERT_TRUE(w.play(1069623));
    ASSERT_TRUE(w.act({Move::End})); ASSERT_TRUE(w.act({Move::End}));
    ASSERT_TRUE(w.play(1069501,2)); EXPECT_EQ(w.me.mana,6);
    ASSERT_TRUE(w.play(1000048)); EXPECT_EQ(w.me.mana,10);
    ASSERT_TRUE(w.play(1000401)); EXPECT_EQ(w.me.mana,9);
}

TEST(Prices, OpponentTaxCountsOpponentTurnsOnly) {
    Table t; t.foe.hand={t.foe.fresh(1069501)};
    ASSERT_TRUE(t.play(1102224)); ASSERT_TRUE(t.play(1098053));
    ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.s.price(t.b,1,0).amount,6);
    ASSERT_TRUE(t.act({Move::End})); ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.s.price(t.b,1,0).amount,5);
    ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.s.price(t.b,1,0).amount,4);
    ASSERT_TRUE(t.play(1000855)); ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.s.price(t.b,1,0).amount,0);
    ASSERT_TRUE(t.act({Move::End})); EXPECT_EQ(t.s.price(t.b,1,0).amount,4);
}

TEST(Listeners, ChoiceRestoresDeferredReactionsExactlyOnce) {
    Table t(9); auto pyro=t.add(t.me,1076321),quest=t.add(t.me,1000791),victim=t.add(t.foe);
    auto hp=t.s.find(pyro)->hp,atk=t.s.power(t.b,quest);
    ASSERT_TRUE(t.play(1076288,victim)); ASSERT_NE(t.s.prompt(),nullptr);
    EXPECT_FALSE(t.s.queue.empty()); EXPECT_EQ(t.s.find(pyro)->hp,hp); EXPECT_EQ(t.s.power(t.b,quest),atk);
    const auto v=project(t.s,t.b,1,t.events);
    EXPECT_TRUE(v.option_labels().empty()); EXPECT_TRUE(v.legal().empty()); EXPECT_EQ(v.skill(),0);
    Command resume{Move::Choose,0,2,t.s.prompt()->id};
    t.s=restore(snapshot(t.s)); ASSERT_TRUE(t.act(resume));
    EXPECT_EQ(t.s.find(victim)->hp,3); EXPECT_EQ(t.s.find(pyro)->hp,hp-1); EXPECT_EQ(t.s.power(t.b,quest),atk+1);
    EXPECT_EQ(t.me.hand.size(),1); EXPECT_TRUE(t.s.queue.empty()); EXPECT_FALSE(t.act(resume));
}
