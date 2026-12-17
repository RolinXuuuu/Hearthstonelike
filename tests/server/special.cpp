#include "production.hpp"

namespace ember::production {
namespace {
bool answer(Table& t,Id id) {
    auto* q=t.s.prompt();
    if(!q) return false;
    EXPECT_FALSE(t.act({Move::Choose,0,id,q->id+1}));
    return t.act({Move::Choose,0,id,q->id});
}
}
TEST(Special, EveryGiftIsPrivateTemporaryAndClassSpecific) {
    int gifts=0;
    for(auto& [id,c]:library().cards) if(c.effect=="gift") {
        ++gifts; SCOPED_TRACE(c.name);
        ASSERT_EQ(c.offers.size(),3);
        for(auto offer:c.offers) {
            Table t(c.faction); ASSERT_TRUE(t.play(id));
            ASSERT_TRUE(t.s.prompt()); EXPECT_EQ(t.s.prompt()->options,c.offers);
            auto opponent=project(t.s,t.b,1,t.events);
            EXPECT_EQ(opponent.skill(),0); EXPECT_EQ(opponent.legal_size(),0);
            ASSERT_TRUE(answer(t,offer)); ASSERT_EQ(t.me.hand.size(),1);
            EXPECT_EQ(t.me.hand.front().card,offer); EXPECT_TRUE(t.me.hand.front().temporary);
            ASSERT_TRUE(t.act({Move::End})); EXPECT_TRUE(t.me.hand.empty());
        }
    }
    EXPECT_EQ(gifts,11);
}
TEST(Special, RewindOnlyOnceAndKeepChosenBonus) {
    Table t; t.me.plays.entries={{1000067}}; t.me.plays.advance(); ASSERT_TRUE(t.play(1131356));
    ASSERT_TRUE(t.s.prompt()); EXPECT_EQ(t.s.prompt()->labels.size(),3);
    ASSERT_TRUE(answer(t,t.s.prompt()->options[0])); EXPECT_TRUE(t.me.hand.empty());
    ASSERT_TRUE(answer(t,2)); ASSERT_TRUE(t.s.prompt());
    auto id=t.s.prompt()->options[0]; ASSERT_TRUE(answer(t,id));
    ASSERT_FALSE(t.s.prompt()); ASSERT_EQ(t.me.hand.size(),1);
    auto h=t.me.hand[0]; EXPECT_EQ(h.card,id); EXPECT_EQ(h.discount,1); EXPECT_TRUE(h.attack==2 || h.flags);
}
TEST(Special, TradeChecksInstanceAndDrawsBeforeInsertion) {
    for(Id id:{1069652,1102217,1102221,1102222,1115971,1108357}) {
        Table t; t.me.deck={9001}; t.me.hand={t.me.fresh(id)};
        EXPECT_FALSE(t.act({Move::Trade,0,0,0,2}));
        ASSERT_TRUE(t.act({Move::Trade,0,0,0,1}));
        EXPECT_EQ(t.me.mana,9); EXPECT_EQ(t.me.played(),0); EXPECT_EQ(t.me.deck,Deck{id});
        EXPECT_EQ(t.me.hand[0].card,9001); EXPECT_FALSE(t.act({Move::Trade,0,0,0,1}));
    }
}
TEST(Special, WeaponDeathsWindfuryAndReplacement) {
    Table t(7); ASSERT_TRUE(t.play(1000352)); EXPECT_EQ(t.me.overload,2);
    ASSERT_TRUE(t.act({Move::Attack,1,2})); ASSERT_TRUE(t.act({Move::Attack,1,2}));
    EXPECT_FALSE(t.act({Move::Attack,1,2})); EXPECT_EQ(t.me.durability,6); EXPECT_EQ(t.foe.hp,26);
    Table z; ASSERT_TRUE(z.play(1111316)); z.me.durability=1;
    auto v=z.add(z.foe,9001); ASSERT_TRUE(z.act({Move::Attack,1,v}));
    ASSERT_EQ(z.me.board.size(),1); EXPECT_EQ(z.me.board[0].card,9001); EXPECT_EQ(z.me.weapon,0);
    ASSERT_TRUE(z.play(1126892)); ASSERT_TRUE(z.play(1000304)); EXPECT_EQ(z.me.board.back().card,9301);
}
TEST(Special, WeaponAttackAndDamageRestrictions) {
    Table t; t.me.armor=8; ASSERT_TRUE(t.play(1129222)); EXPECT_FALSE(t.act({Move::Attack,1,2}));
    EXPECT_EQ(t.s.power(t.b,1),8); ASSERT_TRUE(t.act({Move::Attack,1,t.add(t.foe)})); EXPECT_TRUE(t.foe.board.empty());
    Table z; ASSERT_TRUE(z.play(1116718)); z.one(Damage{{{1,12}}}); EXPECT_EQ(z.me.hp,30); EXPECT_EQ(z.me.durability,3);
    Table w; ASSERT_TRUE(w.play(1000810)); ASSERT_TRUE(w.act({Move::Attack,1,w.add(w.foe)}));
    EXPECT_EQ(w.me.durability,1); EXPECT_EQ(w.me.weaponAttack,6);
    Table y; ASSERT_TRUE(y.play(1000311)); ASSERT_TRUE(y.act({Move::Attack,1,y.add(y.foe)})); EXPECT_EQ(y.me.hp,30);
}
TEST(Special, HeroCardAndSkillTaxPersist) {
    Table t(8); t.me.usedPower=true; ASSERT_TRUE(t.play(1069637));
    EXPECT_EQ(t.me.armor,5); EXPECT_EQ(t.me.weapon,9305); EXPECT_EQ(t.me.durability,8);
    EXPECT_EQ(project(t.s,t.b,0,{}).players(0).power_id(),9306);
    ASSERT_TRUE(t.act({Move::Power})); ASSERT_EQ(t.me.board.size(),1); EXPECT_EQ(t.me.board.front().card,9308);
    Table z(5); ASSERT_TRUE(z.play(1001368)); z.me.mods.add(PlayerMod::PowerTax,{1,1120433,2},{},{2});
    EXPECT_EQ(project(z.s,z.b,1,{}).players(0).power_cost(),4);
    ASSERT_TRUE(z.act({Move::Power,0,2})); EXPECT_EQ(z.foe.hp,28); EXPECT_EQ(z.me.mods.sum(PlayerMod::PowerTax),0);
}
TEST(Special, TrapsRecheckTargetsAndDistinguishSummons) {
    Table t; t.foe.secrets={1000232,1086235,1000195};
    t.one(Summon{0,9001,0,false}); EXPECT_EQ(t.foe.secrets.size(),3);
    ASSERT_TRUE(t.play(1000090)); EXPECT_EQ(t.me.hp,25); EXPECT_EQ(t.foe.secrets,Deck{1000195});
    ASSERT_TRUE(t.play(1000090)); ASSERT_EQ(t.foe.board.size(),1); EXPECT_EQ(t.foe.board.back().card,1000090);
    Table z; z.foe.secrets={1069604,1000286};
    ASSERT_TRUE(z.act({Move::Attack,z.add(z.me),2})); ASSERT_EQ(z.me.hand.size(),1);
    EXPECT_EQ(z.me.hand[0].discount,-2); EXPECT_EQ(z.foe.secrets,Deck{1000286}); EXPECT_EQ(z.foe.hp,30);
    Table w; w.foe.secrets={1000584,1000286}; ASSERT_TRUE(w.act({Move::Attack,w.add(w.me),2}));
    EXPECT_EQ(w.foe.hp,30); EXPECT_EQ(w.foe.secrets,Deck{1000286});
}
TEST(Special, CounterAndSpellRedirectRespectOrder) {
    Table t; t.foe.secrets={1069607,1000366}; auto target=t.add(t.me);
    ASSERT_TRUE(t.play(1069501,target)); EXPECT_EQ(t.foe.secrets,Deck{1000366});
    ASSERT_TRUE(t.play(1069501,target)); EXPECT_TRUE(t.s.find(target)); EXPECT_TRUE(t.foe.board.empty());
    Table z; z.foe.secrets={1000366,1069607}; ASSERT_TRUE(z.play(1069501,z.add(z.me)));
    EXPECT_TRUE(z.foe.secrets.empty()); ASSERT_EQ(z.foe.board.size(),1); EXPECT_EQ(z.foe.board[0].card,9310);
}
TEST(Special, LethalProtectionAndRedemption) {
    Table t; t.foe.hp=4; t.foe.secrets={1000192};
    ASSERT_TRUE(t.play(1069501,2)); EXPECT_EQ(t.foe.hp,4); EXPECT_TRUE(t.foe.immune); EXPECT_FALSE(t.play(1069501,2));
    ASSERT_TRUE(t.act({Move::End})); EXPECT_FALSE(t.foe.immune);
    Table z; z.foe.secrets={1000140}; auto id=z.add(z.foe); z.one(Damage{{{id,99}}});
    ASSERT_EQ(z.foe.board.size(),1); EXPECT_NE(z.foe.board[0].id,id); EXPECT_EQ(z.foe.board[0].hp,1);
}
TEST(Special, ChoiceTargetSetsAndCombinedBranches) {
    Table t; auto a=t.add(t.foe),b=t.add(t.foe); ASSERT_TRUE(t.play(1109165));
    ASSERT_TRUE(answer(t,a)); EXPECT_FALSE(answer(t,a)); ASSERT_TRUE(answer(t,b)); ASSERT_TRUE(answer(t,2));
    EXPECT_EQ(t.foe.hp,27); EXPECT_FALSE(t.s.prompt());
    Table z; z.add(z.me,1076287); ASSERT_TRUE(z.play(1076289)); ASSERT_TRUE(answer(z,2));
    EXPECT_EQ(z.foe.hp,28); EXPECT_EQ(z.me.board.size(),3);
    ASSERT_TRUE(z.play(1000692)); EXPECT_EQ(z.me.board.back().card,9332);
    ASSERT_TRUE(z.play(1111464)); ASSERT_TRUE(answer(z,Rush)); EXPECT_FALSE(answer(z,Rush)); ASSERT_TRUE(answer(z,Guard));
    EXPECT_EQ(z.me.board.back().flags&(Guard|Rush),Guard|Rush);
}
TEST(Special, DeckOriginCastsAndResurrection) {
    Table t(11); t.me.deck={9001}; t.add(t.me,1118765); ASSERT_TRUE(t.play(1121788));
    EXPECT_EQ(t.me.corpses,8); EXPECT_EQ(t.me.inserted.size(),4); ASSERT_TRUE(t.play(1118163)); EXPECT_EQ(t.me.deck,Deck{9001});
    t.me.insert(1,9343); t.one(Draw{0}); EXPECT_EQ(t.me.board.back().card,9344); EXPECT_EQ(t.me.hand.back().card,9001);
    Table z; auto id=z.add(z.me); z.one(Damage{{{id,50}}}); ASSERT_TRUE(z.play(1054840)); EXPECT_EQ(z.me.board.size(),2);
    Table w; w.me.corpses=10; ASSERT_TRUE(w.play(1113201)); EXPECT_EQ(w.me.corpses,0); EXPECT_EQ(w.me.board.size(),7);
    int total=0; for(auto& u:w.me.board) if(u.card==9345) total+=u.attack; EXPECT_EQ(total,14);
}
TEST(Special, CorpseTutorDrawsSpendersNotGeneratorsOrDiscounts) {
    const Deck excluded{1118765,1130583,1080818,1113185,1121788};
    Table empty(11); empty.me.deck=excluded;
    ASSERT_TRUE(empty.play(1118765)); EXPECT_TRUE(empty.me.hand.empty()); EXPECT_EQ(empty.me.deck,excluded);
    for(Id id:{1078352,1078353,1080645,1111320,1111321,1111323,1113188,1113189,
               1113190,1113194,1113201,1117028,1120876,1127535,1128334}) {
        SCOPED_TRACE(id);
        Table t(11); t.me.deck=excluded; t.me.insert(2,id);
        ASSERT_TRUE(t.play(1118765)); ASSERT_EQ(t.me.hand.size(),1);
        EXPECT_EQ(t.me.hand[0].card,id); EXPECT_EQ(t.me.deck,excluded);
        EXPECT_TRUE(t.me.inserted.empty()); EXPECT_EQ(t.me.corpses,0);
    }
}
TEST(Special, LifePaymentAndInheritedSpellDamage) {
    Table t(11); auto id=t.add(t.me,1130593); t.one(Damage{{{id,99}}}); ASSERT_EQ(t.me.hand.size(),1);
    int n=t.s.price(t.b,0,0).amount; t.me.mana=0; t.me.hp=n; Command cmd{Move::Play,0,0,0,t.me.hand[0].instance};
    EXPECT_FALSE(t.act(cmd)); t.me.hp=n+1; ASSERT_TRUE(t.act(cmd)); EXPECT_EQ(t.me.hp,1);
    Table z; ASSERT_TRUE(z.play(1113180)); EXPECT_EQ(z.s.spellPower(0),2);
    z.one(Damage{{{z.me.board[0].id,99}}}); z.one(Draw{0}); ASSERT_EQ(z.me.hand.size(),1);
    ASSERT_TRUE(z.act({Move::Play,0,0,0,z.me.hand[0].instance})); EXPECT_EQ(z.s.spellPower(0),2);
}
TEST(Special, ForcedAttackAndTemporaryAuras) {
    Table t; auto enemy=t.add(t.foe,9001); ASSERT_TRUE(t.play(1127474,enemy)); EXPECT_FALSE(t.s.find(enemy));
    Table z; auto id=z.add(z.me,9001); z.add(z.me,1109166); auto target=z.add(z.foe);
    ASSERT_TRUE(z.play(1130586)); ASSERT_TRUE(z.act({Move::Attack,id,target})); ASSERT_TRUE(z.s.find(id));
    EXPECT_EQ(z.s.find(id)->hp,2); EXPECT_EQ(z.s.power(z.b,id),3);
    Table w; w.add(w.me,1000009); w.add(w.me,1000237); w.me.faction=5;
    ASSERT_TRUE(w.act({Move::Power,0,2})); EXPECT_EQ(w.foe.hp,26);
}
TEST(Special, DuelRunsPastFortyEightStrikesButStopsAtTheOriginalInstance) {
    Table t; auto defender=t.add(t.foe,1102228);
    auto& victim=t.foe.board[0]; victim.attack=0; victim.hp=victim.maxHp=80; victim.flags|=Shield;
    ASSERT_TRUE(t.play(1127474,defender)); EXPECT_EQ(t.count(EventKind::Attack),81);
    ASSERT_EQ(t.foe.board.size(),1); EXPECT_NE(t.foe.board.front().id,defender);
    EXPECT_EQ(t.foe.board.front().hp,1); EXPECT_FALSE(t.foe.board.front().flags&Reborn);
    EXPECT_TRUE(t.s.queue.empty()); EXPECT_EQ(t.me.board[0].hp,10);
    Table z; auto counter=z.add(z.foe); ASSERT_TRUE(z.play(1127474,counter));
    EXPECT_TRUE(z.me.board.empty()); EXPECT_EQ(z.count(EventKind::Attack),3); EXPECT_EQ(z.s.find(counter)->hp,2);
}
TEST(Special, ResumedEffectsUseTheSameMagicModifiersAsDirectCasts) {
    Table t; t.add(t.me,1000009); t.add(t.me,1069655);
    ASSERT_TRUE(t.play(1076289)); ASSERT_TRUE(answer(t,1)); ASSERT_TRUE(answer(t,2));
    EXPECT_EQ(t.foe.hp,24); // (2 + 1) x 2, once after both choices.
    ASSERT_TRUE(t.play(1069501,2)); EXPECT_EQ(t.foe.hp,10);
    auto target=t.add(t.foe,1126887); t.me.deck={1000090};
    ASSERT_TRUE(t.play(1000435,target)); EXPECT_FALSE(t.s.find(target));
    Table z; z.add(z.me,1000237); z.add(z.me,1000009);
    ASSERT_TRUE(z.play(1000920)); ASSERT_TRUE(answer(z,2)); ASSERT_TRUE(answer(z,2));
    EXPECT_EQ(z.foe.hp,23); // The minion's heal is inverted but not doubled.
    z.me.hp=29; ASSERT_TRUE(z.play(1127471)); EXPECT_EQ(z.me.hp,5);
    EXPECT_FALSE(z.me.healed); EXPECT_EQ(z.count(EventKind::Heal),0);
}
TEST(Special, DormantUnitCannotBeTargetedOrCleared) {
    Table t; ASSERT_TRUE(t.play(1127593)); const auto id=t.me.board[0].id;
    EXPECT_FALSE(t.play(1069501,id)); ASSERT_TRUE(t.play(1069635)); ASSERT_TRUE(t.s.find(id));
    for(int i=0;i<4;++i) ASSERT_TRUE(t.act({Move::End}));
    ASSERT_TRUE(t.s.find(id)); EXPECT_EQ(t.s.find(id)->sleep,0); EXPECT_FALSE(t.act({Move::Attack,id,2}));
    ASSERT_TRUE(t.act({Move::Attack,id,t.add(t.foe,9001)}));
}
TEST(Special, DormantSlotsAndImmuneHeroesStayOutOfFollowupChoices) {
    Table t; t.one(Summon{1,1127593,0,false}); const auto asleep=t.foe.board[0].id;
    auto aura=t.add(t.foe,1126887); t.add(t.foe,1111459);
    ASSERT_TRUE(t.play(1109165)); ASSERT_TRUE(t.s.prompt());
    EXPECT_EQ(t.s.prompt()->options,Deck{aura});
    EXPECT_FALSE(answer(t,2)); EXPECT_FALSE(answer(t,asleep)); ASSERT_TRUE(answer(t,aura));
    EXPECT_FALSE(t.s.prompt()); ASSERT_TRUE(t.play(1117723)); ASSERT_TRUE(answer(t,1));
    EXPECT_FALSE(t.s.find(asleep)->flags&Frozen); EXPECT_TRUE(t.s.find(aura)->flags&Frozen);
    ASSERT_TRUE(t.play(1117723)); ASSERT_TRUE(answer(t,2)); ASSERT_TRUE(t.s.prompt());
    EXPECT_EQ(t.s.prompt()->options,Deck{aura}); ASSERT_TRUE(answer(t,aura));
    EXPECT_FALSE(t.foe.invulnerable(t.b)); EXPECT_EQ(t.s.find(asleep)->sleep,2);
}
TEST(Special, DormantOnlyBoardDoesNotConsumeSecretsOrReduceGiantCost) {
    Table t; ASSERT_TRUE(t.play(1127593)); t.foe.secrets={1126890,1001091};
    ASSERT_TRUE(t.play(1000710)); EXPECT_EQ(t.foe.secrets.size(),2);
    t.me.hand={t.me.fresh(1000211)}; EXPECT_EQ(t.s.price(t.b,0,0).amount,10);
    t.me.bonusAttack=1; ASSERT_TRUE(t.act({Move::Attack,1,2}));
    EXPECT_EQ(t.foe.secrets.size(),2); EXPECT_EQ(t.foe.hp,26);
    t.add(t.me,9001); ASSERT_TRUE(t.play(1000710)); EXPECT_EQ(t.foe.secrets,Deck{1001091});
    ASSERT_EQ(t.me.board.size(),1); EXPECT_EQ(t.me.board.front().sleep,2);
}
TEST(Special, HealthResetFollowedByAuraRemovalKeepsBaseLife) {
    Table t; auto aura=t.add(t.me,1069544),id=t.add(t.me,1069655);
    t.one(Modify{id,0,0}); ASSERT_EQ(t.s.find(id)->auraLife,1);
    t.one(ZoneChange{0,ZoneOp::SetHealth,id,1}); EXPECT_EQ(t.s.find(id)->maxHp,2);
    t.one(ZoneChange{0,ZoneOp::Destroy,aura}); ASSERT_TRUE(t.s.find(id));
    EXPECT_EQ(t.s.find(id)->maxHp,1); EXPECT_EQ(t.s.find(id)->hp,1);
}
TEST(Special, GeneratedPacksFinishAcrossSelectionSuspension) {
    for(int seed=1;seed<=128;++seed) {
        SCOPED_TRACE(seed); Table t(3,seed); t.add(t.foe); t.add(t.me,9001);
        t.me.hand={t.me.fresh(1127595)};
        ASSERT_TRUE(t.act({Move::Play,0,0,0,1}));
        for(int step=0;t.s.prompt() && step<25;++step) ASSERT_TRUE(answer(t,t.s.prompt()->options.front()));
        EXPECT_FALSE(t.s.prompt()); EXPECT_TRUE(t.s.queue.empty());
    }
}
}
