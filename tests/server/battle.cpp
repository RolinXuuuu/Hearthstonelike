#include "battle/core/game.hpp"
#include "battle/content/paths.hpp"
#include "ai/search.hpp"
#include "projection/projection.hpp"
#include "replay/record.hpp"
#include <gtest/gtest.h>
#include <algorithm>
using namespace ember;
static const auto dataSet=Bundle::load("tests/server/fixtures");
static const Bundle& rules=*dataSet;
static State start(uint64_t seed=42) {
    State s=create(rules,seed,{1,2},rules.presets(1,2));
    for(int side:{0,1}) if(!apply(s,rules,side,{Move::Keep})) throw std::logic_error("keep");
    return s;
}
TEST(Core, Repeatable) {
    for(unsigned i=1;i<=12;i++) {
        auto s=start(i);
        int n=0;
        while(s.phase!=Phase::Finished && ++n<600) {
            auto a=s.actor(); auto options=legal(s,rules,a);
            ASSERT_FALSE(options.empty());
            State other=restore(snapshot(s));
            ASSERT_TRUE(apply(s,rules,a,options.front()));
            ASSERT_TRUE(apply(other,rules,a,options.front()));
            EXPECT_EQ(hash(s),hash(other));
            check(s,rules);
        }
        EXPECT_EQ(s.phase,Phase::Finished);
    }
}
TEST(Core, AllCards) {
    int tested=0;
    for(auto& [id,card]:rules.cards) if(id>=10001) {
        SCOPED_TRACE(card.name);
        auto s=start(); s.active=card.faction==2?1:0;
        const int side=s.active;
        auto& p=s.players[side]; p.mana=10; p.hand={p.fresh(id)};
        for(auto& field:s.players) field.board.push_back({s.nextId++,9001,1,1,1});
        auto opts=legal(s,rules,side);
        ASSERT_EQ(opts.front().kind,Move::Play);
        auto before=hash(s);
        EXPECT_FALSE(apply(s,rules,side,{Move::Play,0,999,0,p.hand[0].instance}));
        EXPECT_EQ(before,hash(s));
        auto full=s;
        if(card.kind=="unit") {
            while(full.players[side].board.size()<fieldCap) full.players[side].board.push_back({full.nextId++,9001,1,1,1});
        } else if(card.kind=="secret") full.players[side].secrets={id};
        else full.players[side].mana=0;
        if(card.cost) EXPECT_FALSE(apply(full,rules,side,opts.front()));
        else {
            auto empty=full; empty.players[side].board.clear();
            EXPECT_FALSE(apply(empty,rules,side,opts.front()));
            EXPECT_TRUE(apply(full,rules,side,opts.front()));
            EXPECT_EQ(full.players[side].mana,0);
        }
        ASSERT_TRUE(apply(s,rules,side,opts.front()));
        while(s.prompt()) {
            auto copy=restore(snapshot(s));
            auto c=legal(s,rules,s.actor()).front();
            ASSERT_TRUE(apply(s,rules,s.actor(),c)); ASSERT_TRUE(apply(copy,rules,copy.actor(),c));
            ASSERT_EQ(hash(copy),hash(s));
        }
        check(s,rules);
        ++tested;
    }
    EXPECT_EQ(tested,60);
}
TEST(Core, CardEffectsAtTheirActualTrigger) {
    for(const auto& [id,c]:rules.cards) if(id>=10001) {
        SCOPED_TRACE(c.name);
        auto s=start();
        const int me=s.active=c.faction==2?1:0, other=1-me;
        auto& p=s.players[me]; auto& foe=s.players[other];
        p.hp=10; p.mana=10; p.hand={p.fresh(id)};
        p.board={{3,10007,3,6,6,Guard},{4,9001,1,1,1}};
        foe.board={{5,10007,3,6,6,Guard},{6,9001,1,1,1}};
        s.nextId=7;
        auto choice=legal(s,rules,me).at(0);
        ASSERT_EQ(choice.kind,Move::Play);
        ASSERT_TRUE(apply(s,rules,me,choice));
        ASSERT_EQ(p.mana,10-c.cost);
        if(c.kind=="unit") {ASSERT_NE(s.find(7),nullptr);EXPECT_EQ(s.find(7)->card,id);}
        if(c.kind=="relic") EXPECT_EQ(p.relic,id);
        if(c.trigger=="death") {
            s.queue.push_back({Damage{{{7,100}}},0});
            Events ev; resolve(s,rules,ev); ASSERT_EQ(s.find(7),nullptr);
        } else if(c.trigger=="start" || c.trigger=="end") {
            ASSERT_TRUE(apply(s,rules,me,{Move::End}));
            if(c.trigger=="start") ASSERT_TRUE(apply(s,rules,other,{Move::End}));
        } else if(c.trigger=="ambush") {
            ASSERT_EQ(p.secrets,Deck{id});
            ASSERT_TRUE(apply(s,rules,me,{Move::End}));
            foe.hand={foe.fresh(10007)}; foe.mana=10;
            ASSERT_TRUE(apply(s,rules,other,{Move::Play,0,0,0,foe.hand[0].instance}));
            EXPECT_TRUE(p.secrets.empty()); ASSERT_NE(s.find(7),nullptr);
        }
        const auto& effect=c.script;
        if(effect=="guard") EXPECT_EQ(s.find(7)->flags,Guard);
        else if(effect=="shield") EXPECT_EQ(s.find(7)->flags,Shield);
        else if(effect=="hide") EXPECT_EQ(s.find(7)->flags,Hidden);
        else if(effect=="protect") EXPECT_EQ(s.find(3)->flags,Guard|Shield);
        else if(effect=="silence") EXPECT_EQ(s.find(3)->flags,Muted);
        else if(effect=="freeze") EXPECT_TRUE(s.find(c.kind=="secret"?7:5)->flags&Frozen);
        else if(effect=="mend") EXPECT_EQ(p.hp,10+c.value);
        else if(effect=="draw") EXPECT_EQ(p.hand.size(),c.value+int(c.trigger=="start"));
        else if(effect=="aura") {EXPECT_EQ(s.power(3),3+c.value); EXPECT_EQ(s.power(7),c.attack);}
        else if(effect=="buff") EXPECT_EQ(s.power(3),3+c.value);
        else if(effect=="rally" || effect=="random_friendly_buff") {
            EXPECT_EQ(s.power(3),3+c.value); EXPECT_EQ(s.power(4),1+c.value);
            if(s.find(7)) EXPECT_EQ(s.power(7),c.attack);
        } else if(effect=="pulse" || effect=="hit") {
            if(effect=="hit" && c.kind=="secret") EXPECT_EQ(s.find(7)->hp,6-c.value);
            else EXPECT_EQ(foe.hp,hpCap-c.value);
        } else if(effect=="wave") {
            ASSERT_NE(s.find(5),nullptr);EXPECT_EQ(s.find(5)->hp,6-c.value);EXPECT_EQ(s.find(6),nullptr);
        } else if(effect=="spawn") {
            EXPECT_EQ(std::ranges::count(p.board,c.value,&Unit::card),1+c.count);
        } else if(effect=="copy") {
            ASSERT_NE(s.find(7),nullptr);EXPECT_EQ(s.find(7)->card,10007);EXPECT_EQ(s.find(7)->flags,Guard);
        } else if(effect=="transform" || effect=="mist") {
            auto u=s.find(choice.target);ASSERT_NE(u,nullptr);EXPECT_EQ(u->card,9001);
            EXPECT_EQ(u->flags,0);EXPECT_EQ(u->hp,1);EXPECT_EQ(p.hand.size(),effect=="mist"?1:0);
        } else if(effect=="discover" || effect=="fork" || effect=="blessing") {
            ASSERT_NE(s.prompt(),nullptr);
            auto options=legal(s,rules,me);
            ASSERT_EQ(options.size(),effect=="discover"?3:2);
            if(effect=="fork") {
                auto alternate=s; ASSERT_TRUE(apply(alternate,rules,me,options.back()));
                EXPECT_EQ(alternate.players[me].hp,10+c.value);
            }
            ASSERT_TRUE(apply(s,rules,me,options.front()));
            if(effect=="discover") { ASSERT_EQ(p.hand.size(),1); EXPECT_EQ(p.hand[0].card,options.front().target); }
            else if(effect=="fork") EXPECT_EQ(p.hand.size(),1);
            else {
                ASSERT_NE(s.prompt(),nullptr);
                ASSERT_TRUE(apply(s,rules,me,legal(s,rules,me).at(0)));
                EXPECT_EQ(s.power(3),3+c.value);
            }
        } else FAIL()<<"missing effect assertion: "<<effect;
        check(s,rules);
    }
}
TEST(Search, OrderBuffOrRemoveGuardBeforeAttack) {
    for(bool guard:{false,true}) {
        State s=start(); s.active=0;
        auto& p=s.players[0];auto& foe=s.players[1];
        p.mana=1; p.board={{3,10007,3,6,6,0,0,true}};
        p.hand={p.fresh(guard?10015:10035)}; foe.hp=guard?3:4;
        if(guard) foe.board={{4,10002,1,2,3,Guard}};
        s.nextId=5;
        auto choose=[&]{return ai::search(ai::observe(s,rules,0,93),rules).command;};
        const auto first=choose();
        ASSERT_EQ(first.kind,Move::Play);
        EXPECT_EQ(first.target,guard?4:3);
        ASSERT_TRUE(apply(s,rules,0,first));
        ASSERT_TRUE(apply(s,rules,0,choose()));
        EXPECT_EQ(s.winner,0);
    }
}
TEST(Search, HiddenCardsAndRealRngNeverInfluenceDecision) {
    auto s=start();
    auto& foe=s.players[1-s.active]; foe.secrets={10021};
    auto old=hash(s);
    auto a=ai::observe(s,rules,s.active,987);
    auto first=ai::search(a,rules);
    EXPECT_EQ(old,hash(s));
    std::ranges::reverse(s.players[s.active].deck);
    std::ranges::reverse(foe.deck); foe.hand[0]=foe.fresh(10005); foe.secrets={10041}; s.seed=43; s.cursor=743;
    auto z=ai::observe(s,rules,s.active,987);
    EXPECT_EQ(hash(a.sample),hash(z.sample));
    EXPECT_EQ(first.command,ai::search(z,rules).command);
}
TEST(Search, TwoStepLethal) {
    auto s=start();
    auto& p=s.players[s.active]; p.mana=2; p.hand={p.fresh(10015),p.fresh(10015),p.fresh(10004)};
    s.players[1-s.active].hp=4;
    for(int i=0;i<2;i++) {
        auto d=ai::search(ai::observe(s,rules,s.active,42),rules);
        ASSERT_TRUE(apply(s,rules,s.active,d.command));
    }
    EXPECT_EQ(s.winner,s.active);
}
TEST(Core, CohortDeathsShieldAndAura) {
    auto s=start(); s.active=0;
    s.players[0].board={{3,10012,2,1,5,0,1},{4,10008,3,1,2},{5,10002,1,2,3,Shield}};
    s.players[1].board={{6,10008,3,1,2}}; s.nextId=7;
    EXPECT_EQ(s.power(5),2);
    s.queue.push_back({Damage{{{6,4},{3,4},{4,4},{5,5}}},0});
    Events ev;resolve(s,rules,ev);
    ASSERT_NE(s.find(5),nullptr); EXPECT_EQ(s.find(5)->hp,2); EXPECT_EQ(s.find(5)->flags,0);
    EXPECT_EQ(s.power(5),1);
    Deck gone;
    for(auto& e:ev) if(e.type=="death") gone.push_back(e.source);
    EXPECT_EQ(gone,(Deck{3,4,6}));
    Deck draws;
    for(auto& e:ev) if(e.type=="draw") draws.push_back(e.source);
    EXPECT_EQ(draws,(Deck{1,2}));
}
TEST(Core, PublicEffectChain) {
    auto s=start();s.active=0;
    s.players[0].board={{3,10026,2,2,2,0,0,true}};
    s.players[1].board={{4,10047,2,4,4,Shield}};s.nextId=5;
    Events ev;
    ASSERT_TRUE(apply(s,rules,0,{Move::Attack,3,4},&ev));
    auto v=project(s,rules,1,ev);
    ASSERT_EQ(v.events_size(),7);
    std::vector<std::string> chain;
    for(auto& e:v.events()) chain.push_back(e.type());
    EXPECT_EQ(chain,(std::vector<std::string>{"attack","block","status_remove","damage","death","cast","summon"}));
    EXPECT_EQ(v.events(1).batch_id(),v.events(3).batch_id());
    EXPECT_EQ(v.events(5).cause_id(),v.events(6).cause_id());
    EXPECT_NE(v.events(5).cause_id(),v.events(0).cause_id());
    EXPECT_EQ(v.events(6).origin_id(),3);EXPECT_EQ(v.events(6).cause_card_id(),10026);
    EXPECT_EQ(v.events(6).value(),9001);
    auto& owner=s.players[0];owner.hand={owner.fresh(10021)};owner.mana=10;
    ASSERT_TRUE(apply(s,rules,0,{Move::Play,0,0,0,owner.hand[0].instance},&ev));
    v=project(s,rules,1,ev);
    ASSERT_EQ(v.events_size(),1);EXPECT_EQ(v.events(0).type(),"secret");
    EXPECT_EQ(v.events(0).cause_card_id(),0);EXPECT_EQ(v.events(0).value(),0);
}
TEST(Core, ChoiceResumesBeforeSibling) {
    auto s=start(); s.active=0;
    s.players[0].board={{3,9001,1,1,1}}; s.nextId=4;
    s.queue={{Damage{{{2,2}}},0},{Skill{0,10024},0}};
    Events ev;resolve(s,rules,ev);
    ASSERT_NE(s.prompt(),nullptr); EXPECT_EQ(s.players[1].hp,hpCap);
    auto q=legal(s,rules,0).at(1);
    s=restore(snapshot(s));
    ASSERT_TRUE(apply(s,rules,0,q));
    EXPECT_FALSE(apply(s,rules,0,q));
    EXPECT_NE(s.prompt(),nullptr);
    s=restore(snapshot(s));
    ASSERT_TRUE(apply(s,rules,0,legal(s,rules,0).at(0)));
    EXPECT_EQ(s.find(3)->hp,4);EXPECT_EQ(s.players[1].hp,hpCap-2);
}
TEST(Core, IllegalTargetsGuardAndStealth) {
    auto s=start();s.active=0;
    s.players[0].board={{3,9001,1,1,1,0,0,true}};
    s.players[1].board={{4,10002,1,3,3,Guard},{5,10005,3,1,1,Hidden}};
    s.nextId=6;
    EXPECT_FALSE(apply(s,rules,0,{Move::Attack,3,2}));
    EXPECT_FALSE(apply(s,rules,0,{Move::Attack,3,5}));
    EXPECT_TRUE(apply(s,rules,0,{Move::Attack,3,4}));
    EXPECT_EQ(s.find(4)->hp,2);
}
TEST(Core, CapacityFatigueAndDraw) {
    auto s=start();s.active=0;
    auto& p=s.players[0]; while(p.hand.size()<handCap) p.hand.push_back(p.fresh(10002)); p.deck={10005};
    s.queue={{Draw{0},0},{Draw{0},0}};Events ev;resolve(s,rules,ev);
    EXPECT_EQ(p.hand.size(),handCap); EXPECT_TRUE(p.deck.empty()); EXPECT_EQ(p.hp,hpCap-1);
    s.queue.push_back({Damage{{{1,30},{2,30}}},0}); resolve(s,rules,ev);
    EXPECT_EQ(s.winner,2); EXPECT_TRUE(legal(s,rules,0).empty());
}
TEST(Core, ScriptLimitsAreTransactional) {
    for(const std::string body:{"while true do end", "local x='0000' for i=1,25 do x=x..x end", "os.execute('no')", "error('stop')"}) {
        Bundle copy=rules;
        copy.scripts["hit"]="return {resolve=function(ctx) ctx:damage(ctx.target,1) "+body+" end}";
        copy.hash=digest(body);
        auto s=start();s.content=copy.hash;auto& p=s.players[s.active];p.hand={p.fresh(10015)};
        const auto before=hash(s);
        EXPECT_THROW(apply(s,copy,s.active,{Move::Play,0,leader(1-s.active),0,p.hand[0].instance}),std::exception);
        EXPECT_EQ(before,hash(s));
    }
}
TEST(Core, RoomViewRedactsHiddenChoices) {
    auto s=start(); s.active=0;s.players[0].secrets={10021};
    s.queue.push_back({Skill{0,10018},0});Events ev;resolve(s,rules,ev);
    auto other=project(s,rules,1,ev);
    EXPECT_TRUE(other.players(0).hand().empty()); EXPECT_EQ(other.players(0).secret_count(),1);
    EXPECT_TRUE(other.players(0).secrets().empty());EXPECT_EQ(other.skill(),0); EXPECT_TRUE(other.legal().empty());
    EXPECT_EQ(project(s,rules,0,ev).legal_size(),3);
}
TEST(Core, BundleIsolationAndReplayMismatch) {
    auto b=rules;b.cards.at(10015).value=8;b.hash="patch";
    auto old=start();auto& p=old.players[old.active];p.hand={p.fresh(10015)};
    State fresh=old; fresh.content=b.hash;
    Command c{Move::Play,0,leader(1-old.active),0,p.hand[0].instance};
    EXPECT_FALSE(apply(old,b,old.active,c));
    EXPECT_TRUE(apply(old,rules,old.active,c));EXPECT_TRUE(apply(fresh,b,fresh.active,c));
    EXPECT_EQ(old.players[1-old.active].hp,hpCap-2);EXPECT_EQ(fresh.players[1-fresh.active].hp,hpCap-8);
    auto s=create(rules,1,{1,2},rules.presets(1,2));
    Record r{1,{1,2},rules.presets(1,2),rules.hash,s.active};
    ASSERT_TRUE(apply(s,rules,0,{Move::Keep}));r.append(s,0,{Move::Keep},"human");
    EXPECT_EQ(hash(r.play(rules)),hash(s));r.steps[0].after="bad";
    EXPECT_THROW(r.play(rules),std::runtime_error);
}
TEST(Core, LocateFirstDivergenceAfterDeathChain) {
    for(uint64_t seed=1;seed<=64;++seed) {
        auto s=create(rules,seed,{1,2},rules.presets(1,2));
        Record log{seed,{1,2},rules.presets(1,2),rules.hash,s.active};
        while(s.phase!=Phase::Finished && s.version<600) {
            int side=s.actor();
            auto cmd=legal(s,rules,side).at(0);
            Events events;
            ASSERT_TRUE(apply(s,rules,side,cmd,&events));
            log.append(s,side,cmd,"fixture");
            auto death=std::ranges::find_if(events,[](auto& e){
                return e.type=="death" && (e.value==10026 || e.value==10043);
            });
            if(death==events.end()) continue;
            auto effect=std::find_if(death+1,events.end(),[&](auto& e){
                return death->value==10026 ? (e.type=="summon" && e.value==9001) : e.type=="draw";
            });
            if(effect==events.end()) continue;
            SCOPED_TRACE("seed="+std::to_string(seed)+" step="+std::to_string(s.version));
            ASSERT_EQ(hash(s),hash(log.play(rules)));
            log.steps.back().after=digest("injected divergence");
            try { log.play(rules); FAIL()<<"missed divergence"; }
            catch(const std::runtime_error& e) {
                EXPECT_TRUE(std::string(e.what()).starts_with("first mismatch step "+std::to_string(s.version)+" "));
            }
            auto prior=restore(snapshot(log.play(rules,s.version-1)));
            ASSERT_TRUE(apply(prior,rules,side,cmd));
            EXPECT_EQ(hash(prior),hash(s));
            RecordProperty("chain_seed",int(seed));
            RecordProperty("chain_step",s.version);
            RecordProperty("death_card",death->value);
            return;
        }
    }
    FAIL()<<"no triggered death in deterministic corpus";
}
