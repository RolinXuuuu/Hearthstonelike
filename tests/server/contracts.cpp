#include "production.hpp"
#include "replay/record.hpp"
#include "support/digest.hpp"
#include <set>

namespace ember::production {
namespace {
// Re-evaluate every command from its immutable input and from its snapshot.
// Neither branch is allowed to observe any of the other branch's effects.
struct Trace {
    const Bundle& rules;
    Record record;
    State current;

    Trace(const Bundle& b,uint64_t seed,const std::array<Deck,2>& decks)
        :rules(b),record{seed,{1,2},decks,b.hash,b.roster.version,0},
         current(create(b,seed,record.factions,decks)) {
        record.first=current.active;
    }

    void submit(int side,Command cmd) {
        SCOPED_TRACE("step "+std::to_string(current.version+1));
        const auto before=snapshot(current);
        const auto restored=restore(before);
        const auto result=step(current,rules,side,cmd);
        const auto repeat=step(restored,rules,side,cmd);
        ASSERT_TRUE(result);
        ASSERT_TRUE(repeat);
        EXPECT_EQ(snapshot(current),before);
        EXPECT_EQ(result->events,repeat->events);
        current=result->state;
        check(current,rules);
        EXPECT_EQ(current.cursor,repeat->state.cursor);
        EXPECT_EQ(hash(current),hash(repeat->state));
        for(int seat:{0,1}) {
            EXPECT_EQ(legal(current,rules,seat),legal(repeat->state,rules,seat));
            const auto a=project(current,rules,seat,result->events);
            const auto b=project(repeat->state,rules,seat,repeat->events);
            EXPECT_EQ(a.SerializeAsString(),b.SerializeAsString());
            EXPECT_EQ(a.players(1-seat).hand_size(),0);
            EXPECT_EQ(a.players(1-seat).secrets_size(),0);
        }
        record.append(current,side,cmd,"human",result->events);
        EXPECT_EQ(record.play(rules),current);
    }

    void play(Id card,int position) {
        const auto& hand=current.players[0].hand;
        auto item=std::ranges::find(hand,card,&HandCard::card);
        ASSERT_NE(item,hand.end());
        submit(0,{Move::Play,int(item-hand.begin()),0,0,item->instance,position});
    }

    void choose(Id target) {
        ASSERT_TRUE(current.prompt());
        auto choices=legal(current,rules,0);
        auto choice=std::ranges::find(choices,target,&Command::target);
        ASSERT_NE(choice,choices.end());
        const auto other=project(current,rules,1,{});
        EXPECT_EQ(other.phase(),wire::VIEW_PHASE_MAIN);
        EXPECT_EQ(other.legal_size(),0);
        EXPECT_EQ(other.option_labels_size(),0);
        EXPECT_EQ(other.skill(),0);
        submit(0,*choice);
    }
};
}

TEST(Contracts, AttackRewardsTrapSummonsAndCandidatePoolsFollowThePinnedRules) {
    auto rules=library();
    rules.cards.at(1127407).offers={1069501};
    rules.cards.at(1120392).summons={1000090};
    rules.cards.at(1102657).pools={{1000090,1000757},{1000401,1000028}};
    rules.cards.at(1103654).pools=std::vector<Deck>(4,Deck{1069501,1069501,1000090});
    rules.hash=digest("replaced-references-"+rules.hash);

    Table t(1,47,rules);
    auto source=t.add(t.me,1127407);
    auto victim=t.add(t.foe);
    t.foe.secrets={1120392};
    ASSERT_TRUE(t.act({Move::Attack,source,victim}));
    ASSERT_EQ(t.me.hand.size(),1);
    EXPECT_EQ(t.me.hand.front().card,1069501);
    ASSERT_TRUE(t.foe.secrets.empty());
    ASSERT_FALSE(t.foe.board.empty());
    EXPECT_EQ(t.foe.board.back().card,1000090);
    EXPECT_NE(t.foe.board.back().id,victim);

    for(int option:{1,2}) {
        Table choice(1,47,rules);
        ASSERT_TRUE(choice.play(1102657));
        ASSERT_TRUE(choice.s.prompt());
        ASSERT_TRUE(choice.act({Move::Choose,0,option,choice.s.prompt()->id}));
        Deck drawn;
        for(const auto& slot:choice.me.hand) {
            EXPECT_EQ(slot.discount,2);
            drawn.push_back(slot.card);
        }
        EXPECT_TRUE(std::ranges::is_permutation(drawn,rules.cards.at(1102657).pools.at(option-1)));
    }

    Table signature(1,47,rules);
    ASSERT_TRUE(signature.play(1103654));
    Deck granted;
    for(const auto& slot:signature.me.hand) granted.push_back(slot.card);
    EXPECT_EQ(granted,rules.cards.at(1103654).pools.front());
}

TEST(Contracts, CastWhenDrawnRunsTheDeclaredProgramBeforeTheReplacementDraw) {
    auto rules=library();
    auto& trigger=rules.cards.at(9343);
    trigger.summons={1000395};
    trigger.count=2;
    rules.hash=digest("draw-program-"+rules.hash);
    Table t(1,47,rules);
    t.me.insert(int(t.me.deck.size()),trigger.id);
    t.one(Draw{0});
    ASSERT_EQ(t.me.board.size(),2);
    EXPECT_EQ(t.me.board.front().card,1000395);
    EXPECT_EQ(t.me.board.back().card,1000395);
    ASSERT_EQ(t.me.hand.size(),1);
    EXPECT_EQ(t.me.hand.front().card,1000090);
    EXPECT_EQ(t.count(EventKind::Cast),1);
    EXPECT_EQ(t.count(EventKind::Draw),1);
    ASSERT_FALSE(t.events.empty());
    EXPECT_EQ(t.events.back().type,EventKind::Draw);
}

TEST(Contracts, SequenceAndEnemySummonsUseExplicitNonconsecutiveOutputs) {
    auto rules=library();
    const Deck expected{1000395,1000090,1000048};
    rules.cards.at(1116713).summons=expected;
    rules.cards.at(1000559).enemySummons={1000395};
    rules.hash=digest("nonconsecutive-summons-"+rules.hash);
    Table t(1,47,rules);
    ASSERT_TRUE(t.play(1116713));
    Deck summoned;
    for(const auto& u:t.me.board) summoned.push_back(u.card);
    EXPECT_EQ(summoned,expected);
    ASSERT_TRUE(t.play(1000559));
    ASSERT_EQ(t.foe.board.size(),2);
    for(const auto& u:t.foe.board) EXPECT_EQ(u.card,1000395);
}

TEST(Contracts, TurnPolicyComesFromBothDecksOrALivePermanent) {
    const auto& b=library();
    auto decks=b.presets(1,2);
    decks[0].front()=1066870;
    EXPECT_FALSE(create(b,17,{1,2},decks).fastTurn(b));
    decks[1].front()=1066870;
    auto fast=create(b,17,{1,2},decks);
    EXPECT_TRUE(fast.fastMatch);
    ASSERT_TRUE(apply(fast,b,0,{Move::Keep}));
    ASSERT_TRUE(apply(fast,b,1,{Move::Keep}));
    ASSERT_TRUE(apply(fast,b,fast.active,{Move::End}));
    EXPECT_TRUE(restore(snapshot(fast)).fastTurn(b));

    Table t;
    EXPECT_FALSE(t.s.fastTurn(b));
    auto first=t.add(t.me,1000411);
    EXPECT_TRUE(t.s.fastTurn(b));
    t.one(Status{first,Muted});
    EXPECT_FALSE(t.s.fastTurn(b));
    auto second=t.add(t.foe,1000411);
    ASSERT_TRUE(t.act({Move::End}));
    EXPECT_TRUE(restore(snapshot(t.s)).fastTurn(b));
    t.one(Damage{{{second,50}}});
    EXPECT_FALSE(t.s.find(second));
    EXPECT_FALSE(t.s.fastTurn(b));
}

TEST(Contracts, CombinedChoicesRespectOwnerAndSilenceAcrossResume) {
    for(int mode:{0,1,2,3}) {
        SCOPED_TRACE(mode);
        Table t;
        if(mode) {
            auto source=t.add(mode==3?t.foe:t.me,1076287);
            if(mode==2) t.one(Status{source,Muted});
        }
        ASSERT_TRUE(t.play(1076289));
        if(mode!=1) {
            ASSERT_TRUE(std::holds_alternative<ChooseOption>(t.s.pending));
            ASSERT_TRUE(t.act({Move::Choose,0,1,t.s.prompt()->id}));
        }
        ASSERT_TRUE(std::holds_alternative<ChooseTarget>(t.s.pending));
        auto choice=Command{Move::Choose,0,leader(1),t.s.prompt()->id};
        ASSERT_TRUE(t.act(choice));
        EXPECT_FALSE(t.act(choice));
        EXPECT_EQ(t.foe.hp,28);
        EXPECT_EQ(t.me.board.size(),mode==1?3u:mode==2?1u:0u);
        EXPECT_FALSE(t.s.prompt());
    }
}

TEST(Contracts, UnseenCardIdsComposeThroughDeferredAuraAndResumableEffects) {
    auto rules=library();
    auto decks=rules.presets(1,2);
    // Locate three distinct opening slots without relying on a shuffle implementation.
    Deck opening;
    uint64_t seed=0;
    while(++seed<=100) {
        auto start=create(rules,seed,{1,2},decks);
        if(start.active!=0)continue;
        opening.clear();
        for(const auto& slot:start.players[0].hand) opening.push_back(slot.card);
        if(std::set<Id>(opening.begin(),opening.end()).size()==3)break;
    }
    ASSERT_LE(seed,100u);
    constexpr Id delayed=7000001, aura=7000002, choice=7000003;
    auto add=[&](int index,Id id,Id prototype) {
        auto card=rules.cards.at(prototype);
        card.id=id;
        card.name="test-"+std::to_string(id);
        card.cost=0;
        card.faction=1;
        rules.cards.emplace(id,std::move(card));
        rules.roster.cards.emplace(id,DeckRule{{1},2,{}});
        std::ranges::replace(decks[0],opening.at(index),id);
    };
    add(0,delayed,1130822);
    add(1,aura,1069537);
    add(2,choice,1000920);
    rules.hash=digest("three-test-programs-"+rules.hash);
    rules.roster.version=digest("three-test-rules-"+rules.roster.version);
    Trace trace(rules,seed,decks);
    const auto& state=trace.current;
    ASSERT_NO_FATAL_FAILURE(trace.submit(0,{Move::Keep}));
    ASSERT_NO_FATAL_FAILURE(trace.submit(1,{Move::Keep}));
    ASSERT_NO_FATAL_FAILURE(trace.play(delayed,0));
    const auto vendor=state.players[0].board.at(0).id;
    const auto base=state.power(rules,vendor);
    ASSERT_NO_FATAL_FAILURE(trace.play(aura,0));
    EXPECT_EQ(state.power(rules,vendor),base+1);
    ASSERT_NO_FATAL_FAILURE(trace.play(choice,1));
    ASSERT_TRUE(state.prompt());
    ASSERT_EQ(state.prompt()->resume.card,choice);
    ASSERT_NO_FATAL_FAILURE(trace.choose(2));
    ASSERT_TRUE(state.prompt());
    auto stale=trace.record.steps.back().cmd;
    EXPECT_FALSE(step(state,rules,0,stale));
    ASSERT_NO_FATAL_FAILURE(trace.choose(leader(0)));
    ASSERT_FALSE(state.prompt());
    const auto deckSize=state.players[1].deck.size();
    const auto cursor=state.cursor;
    ASSERT_NO_FATAL_FAILURE(trace.submit(0,{Move::End}));
    EXPECT_GT(state.cursor,cursor);
    const auto& foe=state.players[1];
    EXPECT_EQ(foe.deck.size(),deckSize);
    const auto& drawn=rules.cards.at(foe.hand.back().card);
    EXPECT_TRUE(drawn.kind=="spell" || drawn.kind=="secret");
    ASSERT_NO_FATAL_FAILURE(trace.submit(1,{Move::Concede}));
    EXPECT_EQ(state.phase,Phase::Finished);
    EXPECT_EQ(state.winner,0);
    auto bad=trace.record;
    bad.steps.at(6).cmd.target=-1;
    try {
        bad.play(rules);
        FAIL()<<"accepted an invalid target";
    } catch(const std::runtime_error& e) {
        EXPECT_EQ(std::string(e.what()),"illegal command at step 7");
    }
}
}
