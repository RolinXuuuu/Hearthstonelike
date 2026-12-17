#include "production.hpp"
#include "battle/program.hpp"
#include <memory>
#include <map>

namespace ember::production {
namespace {
// Run the same command against a control bundle. Only the selected program is
// suppressed. A cast event or a random draw alone does not prove a game effect.
struct WithoutEffect final: SkillProgram {
    const Id card;
    const std::shared_ptr<const SkillProgram> original;
    WithoutEffect(Id id,std::shared_ptr<const SkillProgram> program):card(id),original(std::move(program)) {}
    void expand(EffectContext& ctx) const override {
        if(ctx.skill.card!=card) original->expand(ctx);
    }
};

struct Scenario {
    State state;
    Command cmd;
};
Scenario scenario(const Card& c,bool enabled) {
    Table t;
    const auto& window=c.trigger;
    auto play=[&](int seat,Id id,Id target=0) {
        t.s.active=seat;
        auto& p=t.s.players[seat];
        p.hand={p.fresh(id)};
        return Command{Move::Play,0,target,0,p.hand.front().instance,0};
    };
    // The positive and control runs use identical input states, including
    // attacks and legal targets. Muting a listener suppresses its registration.
    Command cmd{Move::End};
    if(c.kind=="secret") {
        t.me.secrets={c.id};
        t.s.active=1;
        const auto& e=c.effect;
        if(window=="counter" || e=="reflect")
            cmd=enabled?play(1,1069501,1):play(1,1000090);
        else if(e=="prevent_lethal") {
            t.me.hp=enabled?5:hpCap;
            cmd=play(1,1069501,1);
        } else if(e=="pressure") {
            if(enabled) t.add(t.foe);
            cmd=play(1,1069501,1);
        } else if(e=="redirect_spell" || e=="redemption") {
            const auto victim=t.add(t.me);
            cmd=play(1,1069501,enabled?victim:leader(0));
        } else if(e=="third_card") {
            if(enabled) t.foe.plays.entries={{1000090},{1000090}};
            cmd=play(1,1000090);
        } else if(e=="mirror" || e=="repentance" || e=="snipe" || e=="runes")
            cmd=enabled?play(1,1000090):play(1,1069501,1);
        else if(e=="reckoning") {
            const auto attacker=t.add(t.foe,enabled?1000090:1000648);
            cmd={Move::Attack,attacker,leader(0)};
        } else if(e=="return_attacker" || e=="defender") {
            auto attacker=t.add(t.foe);
            cmd=enabled?Command{Move::Attack,attacker,leader(0)}:Command{Move::Power,0,leader(0)};
        } else if(window=="defend" || e=="vaporize" || e=="misdirect" || e=="snake_trap" || e=="oasis") {
            auto ally=t.add(t.me);
            auto attacker=t.add(t.foe);
            const bool protectsUnit=e=="snake_trap" || e=="oasis";
            cmd={Move::Attack,attacker,enabled==protectsUnit?ally:leader(0)};
        } else throw std::logic_error("uncovered secret "+e);
    } else if(window=="draw") {
        t.s.active=1;
        if(enabled) t.me.insert(int(t.me.deck.size()),c.id);
    } else {
        const auto listener=t.add(t.me,c.id);
        auto& u=t.me.board.front();
        if(!enabled) u.flags|=Muted;
        if(window=="end" || window=="start" || window=="eachStart" || window=="eachEnd") {
            t.s.active=window=="start" || window=="eachEnd"?1:0;
            t.me.hp=17;
            t.foe.hp=16;
            t.me.corpses=6;
            t.me.hand={t.me.fresh(1000090)};
            if(c.effect=="secret") t.me.secrets={1069607};
            t.add(t.me);
            t.me.board.back().hp=1;
            t.add(t.foe);
            t.foe.board.front().hp=1;
        } else if(window=="death" || window=="enterDeath") {
            u.hp=1;
            u.flags&=~Shield;
            if(c.effect=="discard_prison") u.mods.add(UnitMod::ReturnOnDeath,{0,c.id,u.id},{},{.card=1000090});
            t.me.deck.front()=1111326; // frost tutor
            t.me.hand={t.me.fresh(1066870)}; // dragon in hand
            t.me.hp=15;
            t.me.corpses=6;
            t.add(t.me); t.add(t.foe);
            cmd=play(1,1069501,listener);
        } else if(window=="heroAttack") {
            t.me.bonusAttack=1;
            cmd={Move::Attack,1,2};
        } else if(window=="powerUsed") cmd={Move::Power};
        else if(window=="hurt") {
            t.s.active=1;
            cmd={Move::Power,0,listener};
        } else if(window=="restored" || window=="overheal") {
            t.me.faction=5;
            if(window=="restored") --u.hp;
            cmd={Move::Power,0,listener};
        } else if(window=="fallen") {
            const auto victim=t.add(t.me,c.effect=="race:UNDEAD"?1102228:1000648);
            cmd=play(1,1069501,victim);
        } else if(window=="played") {
            t.add(t.foe);
            cmd=c.effect=="overload"?play(0,1000299):play(0,1000395);
        } else if(window=="summoned") cmd=play(0,c.effect=="race:MURLOC"?1102228:1069668);
        else if(window=="secretPlayed") cmd=play(0,1069607);
        else if(window=="drew") cmd=play(0,1000825);
        else if(window=="castSpell" || window=="afterSpell") cmd=play(0,1000727,listener);
        else throw std::logic_error("uncovered listener window "+window);
    }
    return {std::move(t.s),cmd};
}

void verifyWindow(const Bundle& b,const Card& c) {
    Bundle control=b;
    if(c.script!="none")
        control.scripts.at(c.script)=std::make_shared<WithoutEffect>(c.id,b.scripts.at(c.script));
    for(bool enabled:{false,true}) {
        SCOPED_TRACE(enabled?"trigger":"suppressed");
        auto [s,cmd]=scenario(c,enabled);
        check(s,b);
        bool verified=false;
        // A chance-based trigger can legitimately miss. Try fixed seeds and
        // require an actual gameplay difference for at least one of them.
        for(uint64_t seed=1;seed<=16 && !verified;++seed) {
            s.seed=seed;
            const auto input=snapshot(s);
            const auto real=step(s,b,s.actor(),cmd);
            const auto repeated=step(restore(input),b,s.actor(),cmd);
            ASSERT_TRUE(real);
            ASSERT_EQ(snapshot(s),input);
            ASSERT_TRUE(repeated);
            ASSERT_EQ(real->state,repeated->state);
            ASSERT_EQ(real->events,repeated->events);
            check(real->state,b);
            for(int seat:{0,1}) {
                EXPECT_EQ(legal(real->state,b,seat),legal(repeated->state,b,seat));
                EXPECT_EQ(project(real->state,b,seat,real->events).SerializeAsString(),
                          project(repeated->state,b,seat,repeated->events).SerializeAsString());
            }
            const auto kind=c.kind=="secret"?EventKind::Reveal:EventKind::Cast;
            const auto count=std::ranges::count_if(real->events,[&](const Event& e){
                return e.type==kind && e.value==c.id;
            });
            ASSERT_EQ(count,enabled?1:0);
            if(c.kind=="secret") {
                EXPECT_EQ(real->state.players[0].secrets.empty(),enabled);
                auto without=s;
                without.players[0].secrets.clear();
                const auto baseline=step(without,b,s.actor(),cmd);
                ASSERT_TRUE(baseline);
                auto visible=real->state.players;
                visible[0].secrets.clear();
                // Revealing a trap without applying its actual effect cannot pass.
                EXPECT_EQ(visible!=baseline->state.players,enabled);
                verified=true;
                continue;
            }
            const auto blank=step(s,control,s.actor(),cmd);
            ASSERT_TRUE(blank);
            if(!enabled) {
                EXPECT_EQ(*real,*blank);
                verified=true;
            } else {
                verified=real->state.players!=blank->state.players || real->state.pending!=blank->state.pending;
            }
        }
        ASSERT_TRUE(verified)<<"No effect on either player or the pending choice";
    }
}
}

TEST(Contracts, ACancelledTurnTriggerDoesNotPublishAPhantomCast) {
    Table t;
    t.add(t.me,1000336); // kills other characters before the queued draw
    const auto removed=t.add(t.me,1000513);
    t.me.board.back().hp=1;
    ASSERT_TRUE(t.act({Move::End}));
    ASSERT_FALSE(t.s.find(removed));
    EXPECT_TRUE(t.me.hand.empty());
    EXPECT_FALSE(std::ranges::any_of(t.events,[&](const Event& event) {
        return event.type==EventKind::Cast && event.source==removed;
    }));
}

TEST(Contracts, EveryDeferredWindowChangesPlayOnlyWhenEnabledAndSurvivesRestore) {
    const auto& b=library();
    // Reviewed expectations. A silent move to a different window (or to play)
    // must also change this test, even if the new configuration is legal.
    const std::map<std::string,Deck> expected{
        {"afterSpell",{1076321,1117027,1130580}},
        {"castSpell",{1000012,1000405,1000932,1001029,1054837,1120426}},
        {"death",{9225,9245,1000440,1000658,1000778,1000962,1001261,1001721,1066856,1069613,
            1069655,1069665,1069667,1076323,1081972,1095732,1109169,1113180,1113182,1113194,
            1117030,1117038,1117061,1120393,1120524,1120575,1120577,1120787,1120971,1126893,
            1129343,1130286,1130593}},
        {"draw",{9341,9343}},
        {"drew",{1127589}},
        {"eachEnd",{1000526,1120581}},
        {"eachStart",{1130823}},
        {"end",{9005,9360,9361,1000336,1000351,1000374,1000469,1000513,1000640,1000926,
            1001186,1001634,1001737,1078353,1080819,1095746,1120876,1120878,1121240,1129169,
            1129170,1130822}},
        {"enterDeath",{1080647,1086731,1103102,1120429,1129171}},
        {"fallen",{1000397,1000811,1001281,1111318}},
        {"heroAttack",{1058489,1069586,1097343,1120574}},
        {"hurt",{1000596,1000768,1069645,1076316}},
        {"overheal",{1089147}},
        {"played",{1000556,1000774,1000791,1120881}},
        {"powerUsed",{1102191}},
        {"restored",{1001650,1001655}},
        {"secret",{1000140,1000192,1000195,1000232,1000286,1000366,1000455,1000462,1000584,1000814,
            1001091,1069603,1069604,1069607,1069608,1086235,1104221,1111363,1120392,1126890}},
        {"secretPlayed",{1000158}},
        {"start",{9362,9363,1000797,1000979,1001147,1001658,1076317}},
        {"summoned",{1001009,1001073,1001241,1069675}},
    };
    std::map<std::string,Deck> actual;
    for(const auto& [id,card]:b.cards) {
        auto window=card.kind=="secret"?std::string("secret"):card.trigger;
        if(window=="play" || window=="enter" || window=="battlecry") continue;
        actual[window].push_back(id);
        SCOPED_TRACE(std::to_string(id)+" "+card.name+" "+card.trigger+" "+card.script+"/"+card.effect);
        verifyWindow(b,card);
    }
    EXPECT_EQ(actual,expected);
}
}
