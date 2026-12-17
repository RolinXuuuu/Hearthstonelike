#include "battle/engine.hpp"
#include "battle/program.hpp"
#include <future>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
using namespace ember;

void require(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}

Bundle rules() {
    Bundle b;
    b.hash="in-memory";
    auto& hero=b.roster.heroes[1];
    hero.power=9000;
    b.cards[hero.power]={.id=hero.power,.kind="power",.script="none",.target="none",.cost=2};
    b.bonusMana=9008;
    b.cards[b.bonusMana]={.id=b.bonusMana,.kind="spell",.script="none",.target="none"};
    for(Id id=100;id<115;++id) {
        b.cards[id]={.id=id,.kind="unit",.script="none",.target="none",.cost=1,
                     .attack=id==101?2:3,.health=id==101?3:2};
        b.roster.cards[id]={{1},2};
        hero.deck.insert(hero.deck.end(),2,id);
    }
    return b;
}

void combat(const Bundle& b) {
    State s;
    s.content=b.hash;
    s.phase=Phase::Main;
    s.turn=7;
    s.players[0].faction=s.players[1].faction=1;
    s.players[0].board={{.id=3,.card=100,.attack=3,.hp=2,.maxHp=2,.ready=true}};
    s.players[1].board={{4,101,2,3,3,Guard}};
    s.players[1].deck={102};
    s.nextId=5;
    const State before=s;
    const Command attack{Move::Attack,3,4};
    require(!step(s,b,-1,attack) && !step(s,b,2,attack),"invalid seat");
    require(!step(s,b,1,attack),"out-of-turn attack");
    require(!step(s,b,0,{Move::Attack,3,2}),"bypassed guard");
    require(!step(s,b,0,{Move::Attack,3,99}),"missing target");
    auto wrong=s;
    wrong.content="other";
    require(!step(wrong,b,0,attack),"mismatched rules");
    require(s==before,"rejected command mutated input");

    const auto hit=step(s,b,0,attack).value();
    require(hit.state.version==s.version+1 && !hit.state.find(3) && !hit.state.find(4),"mutual lethal");
    require(hit.state.players[0].grave.entries==Deck{100} && hit.state.players[1].grave.entries==Deck{101},"grave order");
    const auto& ev=hit.events;
    require(ev.size()==5 && ev[0].cause.id>0 && ev[0].batch>0 && ev[1].batch>ev[0].batch,"combat batches");
    const Cause cause{100,3,ev[0].cause.id,0};
    const int batch=ev[1].batch;
    require(ev==Events{
        {EventKind::Attack,3,4,0,cause,ev[0].batch},
        {EventKind::Damage,0,4,3,cause,batch}, {EventKind::Damage,0,3,2,cause,batch},
        {EventKind::Death,3,0,100,cause,batch}, {EventKind::Death,4,0,101,cause,batch}
    },"damage and death order or animation origin");
    const auto pass=step(s,b,0,{Move::End}).value();
    require(pass.state.find(3) && pass.state.find(4),"alternate branch lost units");
    const auto repeat=step(s,b,0,attack).value();
    require(s==before && repeat.state==hit.state && repeat.events==ev,"branch changed input or replay");
    const auto end=step(hit.state,b,0,{Move::End}).value();
    require(end.state.actor()==1 && end.state.turn==8 && end.state.players[1].mana==1,"turn change");
    require(end.events.size()==2 && end.events[0].type==EventKind::Turn && end.events[1].type==EventKind::Draw,"event delta");
    const auto over=step(end.state,b,0,{Move::Concede}).value();
    require(over.state.phase==Phase::Finished && over.state.winner==1,"concession");
    require(legal(over.state,b,1).empty() && !step(over.state,b,1,{Move::Concede}),"finished game reopened");
}

void seededMatch(const Bundle& b) {
    auto a=create(b,42,{1,1},b.presets(1,1));
    auto replay=create(b,42,{1,1},b.presets(1,1));
    require(a==replay && a.phase==Phase::Mulligan,"initial shuffle");
    const int first=a.active;
    auto play=[&](int side,Command c) {
        auto x=step(a,b,side,c).value();
        auto y=step(replay,b,side,c).value();
        require(x.state==y.state && x.events==y.events,"seeded match diverged");
        check(x.state,b);
        a=std::move(x.state);
        replay=std::move(y.state);
    };
    const auto cursor=a.cursor;
    play(0,{Move::Keep,1});
    require(a.cursor>cursor && !step(a,b,0,{Move::Keep}),"mulligan replayed twice");
    play(1,{Move::Keep,2});
    require(a.phase==Phase::Main && a.turn==1 && a.active==first,"first turn");
    const auto instance=a.players[first].hand.front().instance;
    require(!step(a,b,first,{Move::Play,0,0,0,instance+1}),"stale hand instance");
    play(first,{Move::Play,0,0,0,instance});
    require(a.players[first].board.size()==1 && !step(a,b,first,{Move::Attack,3,leader(1-first)}),"fresh unit");
    // With no more plays the second player runs out of cards first.
    while(a.phase==Phase::Main && a.version<100) play(a.actor(),{Move::End});
    require(a.phase==Phase::Finished && a.winner==first && a.players[1-first].fatigue==8,"fatigue finish");
}

void randomStream() {
    State a;
    a.seed=42;
    for(auto expected:{0xac4c8532u,0x8b53faabu,0xd338f899u,0x05840dbfu})
        require(a.random(0xffffffffu)==expected,"PCG32 sequence");
    require(a.cursor==4,"draw cursor");
    State b;
    require(b.random(0x80000001u)==0x02778b86u && b.cursor==3,"rejection sampling");
    try {
        b.random(0);
        throw std::runtime_error("empty sample accepted");
    } catch(const std::invalid_argument&) {
        require(b.cursor==3,"invalid sample consumed a draw");
    }
}

// The same immutable match can be explored on independent workers. A rejected or
// failing branch must not advance another branch's random stream or continuation.
struct Choice final: SkillProgram {
    void expand(EffectContext& ctx) const override {
        if(ctx.skill.step==0) {
            ctx.choose(1,"left","right");
            ctx.emit("damage",2,1+int(ctx.random(3)));
        } else {
            ctx.emit("damage",2,ctx.skill.answer);
        }
    }
};
struct WrongHandler final: SkillProgram {
    void expand(EffectContext& ctx) const override {
        ctx.random(5);
        ctx.emit("damage",2,10);
        ctx.emit("mechanic");
    }
};
struct Broken final: SkillProgram {
    void expand(EffectContext& ctx) const override {
        ctx.random(5);
        ctx.emit("damage",2,10);
        throw std::runtime_error("bad expansion");
    }
};
void isolation() {
    auto b=rules();
    b.cards[120]={.id=120,.kind="spell",.trigger="play",.script="choice",.target="none",.cost=1};
    b.scripts.emplace("choice",std::make_shared<Choice>());
    State s;
    s.phase=Phase::Main;
    s.content=b.hash;
    s.players[0].faction=s.players[1].faction=1;
    s.players[0].mana=1;
    s.players[0].hand={s.players[0].fresh(120)};
    const State before=s;
    const auto options=legal(s,b,0);
    require(options.size()==2 && s==before && legal(s,b,0)==options,"query changed state");
    const Command play=options.front();
    const auto pause=step(s,b,0,play).value();
    const auto& pending=pause.state;
    require(pending.prompt() && !pending.queue.empty() && pending.cursor>s.cursor,"missing continuation");
    require(pending.players[0].mana==0 && legal(pending,b,1).empty(),"choice not private");
    const auto answers=legal(pending,b,0);
    require(answers.size()==2 && !step(pending,b,1,answers[0]),"invalid choice owner");
    const auto left=step(pending,b,0,answers[0]).value();
    const auto right=step(pending,b,0,answers[1]).value();
    require(left.state.players[1].hp==right.state.players[1].hp+1 && !left.state.prompt()
            && left.state.queue.empty() && left.state.version==2,"continuation repeated or lost");
    require(!step(left.state,b,0,answers[0]),"reused choice");
    auto bad=b;
    bad.scripts["choice"]=std::make_shared<Broken>();
    try {
        const auto failure=step(s,bad,0,play);
        throw std::logic_error("exception swallowed");
    } catch(const std::runtime_error& error) {
        require(std::string(error.what())=="bad expansion","unexpected failure");
    }
    bad.cards.at(120).effect="vendor"; // registered for legacy, never for choice
    bad.scripts["choice"]=std::make_shared<WrongHandler>();
    for(bool validating:{true,false}) {
        try {
            if(validating) probe(s,bad,Skill{0,120});
            else (void)step(s,bad,0,play);
            throw std::logic_error("cross-script mechanic accepted");
        } catch(const std::invalid_argument& error) {
            require(std::string(error.what()).find("choice/vendor")!=std::string::npos,"wrong handler error");
            require(s==before,"wrong handler published partial state");
        }
    }
    std::vector<std::future<void>> workers;
    for(int i=0;i<4;i++) workers.push_back(std::async(std::launch::async,[&,i] {
        for(int k=0;k<32;k++) {
            auto branch=step(s,b,0,play).value();
            const auto index=(i+k)%2;
            require(branch==pause && step(branch.state,b,0,answers[index])==(index?right:left),
                    "parallel branch diverged");
        }
    }));
    for(auto& f:workers) f.get();
    require(before==s && pause==step(s,b,0,play),"input or shared rules changed");
}
}

int main() try {
    const auto b=rules();
    randomStream();
    isolation();
    combat(b);
    seededMatch(b);
    return 0;
} catch(const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
