#include "battle/core/skills.hpp"
#include <algorithm>

namespace ember {
void chooseEffect(State& s,const Bundle& b,Skill k,Events&,std::vector<Action>& out,Native e) {
    const auto& c=b.cards.at(k.card);
    const int side=k.side;
    auto& p=s.players[side];
    auto& foe=s.players[1-side];
    auto ask=[&](Deck options,std::vector<std::string> labels={}) {
        ++k.step; k.answer=0;
        Prompt prompt{s.nextRequest++,k,std::move(options),std::move(labels)};
        if(prompt.labels.empty()) out.emplace_back(Ask{ChooseTarget{prompt}});
        else out.emplace_back(Ask{ChooseOption{prompt}});
    };
    auto candidates=[&](bool allies,bool heroes) {
        Deck ids;
        for(int i:{1-side,side}) {
            if(!allies && i==side) continue;
            if(heroes && (i==side || !s.players[i].invulnerable(b))) ids.push_back(leader(i));
            for(auto& u:s.players[i].board) {
                if(u.id==k.source || u.absent() || (i!=side && u.flags&(Hidden|Immune)) ||
                   (c.kind=="spell" && u.flags&Elusive)) continue;
                ids.push_back(u.id);
            }
        }
        return ids;
    };
    if(e==Native::decisions_three_shots) {
        if(k.answer) k.picked.push_back(k.answer);
        auto pool=candidates(false,true);
        for(auto id:k.picked) std::erase(pool,id);
        if(k.picked.size()<3 && !pool.empty()) {ask(pool); return;}
        Damage batch;
        for(auto id:k.picked) batch.hits.emplace_back(id,3);
        out.emplace_back(std::move(batch)); return;
    }
    if(e==Native::decisions_two_boons) {
        if(k.answer) out.emplace_back(Status{k.source,k.answer});
        if(k.step<2) {
            Deck options; std::vector<std::string> labels;
            for(auto [flag,label]:std::array<std::pair<int,const char*>,4>{{{Rush,"突袭"},{Guard,"嘲讽"},{Shield,"圣盾"},{Windfury,"风怒"}}})
                if(k.answer!=flag) {options.push_back(flag); labels.emplace_back(label);}
            ask(options,labels);
        }
        return;
    }
    if(e==Native::decisions_tavern) {
        if(!k.step) {ask({1,2,3,4},{"冻结敌方随从","招揽敌方随从","获得三枚水晶","刷新酒馆"}); return;}
        if(k.step==2) {
            if(auto u=s.find(k.answer)) {
                out.emplace_back(AddCard{side,u->card});
                std::erase_if(foe.board,[&](const Unit& unit){return unit.id==k.answer;});
            }
        } else if(k.answer==1) {for(auto& u:foe.board) if(!u.absent()) out.emplace_back(Status{u.id,Frozen});}
        else if(k.answer==2) {auto ids=candidates(false,false); if(!ids.empty()) ask(ids);}
        else if(k.answer==3) {for(int i=0;i<3;++i) out.emplace_back(AddCard{side,b.bonusMana});}
        else out.emplace_back(PileChange{side,PileOp::Generate,"unit",3});
        return;
    }
    if(e==Native::decisions_champions) {
        if(!k.step) {ask({1,2},{"联盟","部落"}); return;}
        Deck pool=c.pools.at(k.answer-1);
        for(int i=0;i<2 && p.hand.size()<handCap;++i) {
            const auto index=s.random(uint32_t(pool.size()));
            auto slot=p.fresh(pool[index]); slot.discount=2; p.hand.push_back(slot);
            pool.erase(pool.begin()+index);
        }
        return;
    }
    static const std::map<Native,std::vector<std::string>> branches{
        {Native::decisions_starfall,{"单体伤害 5","敌方全场伤害 2"}}, {Native::decisions_roots,{"造成 2 点伤害","召唤两棵树苗"}},
        {Native::decisions_keeper,{"造成 2 点伤害","沉默随从"}}, {Native::decisions_knowledge,{"抽两张牌","恢复 7 点生命"}},
        {Native::decisions_war,{"攻击力 +5","生命值 +5 并嘲讽"}}, {Native::decisions_claw,{"突袭 7/6","嘲讽 4/9"}},
        {Native::decisions_owl,{"英雄恢复 8 点生命","造成 4 点伤害"}}, {Native::decisions_nourish,{"获得两枚水晶","抽三张牌"}}};
    if(!k.step) {
        if(!p.has(b,"both_choices")) {
            if((e==Native::decisions_keeper || e==Native::decisions_starfall) && candidates(true,false).empty()) {
                k.answer=e==Native::decisions_keeper?1:2;
            } else {ask({1,2},branches.at(e)); return;}
        } else k.answer=3;
        k.step=1;
        if(e==Native::decisions_nourish) {out.emplace_back(k); return;}
    }
    const int option=k.step==1?k.answer:k.carry;
    const bool a=option!=2, z=option!=1;
    const bool target=(a && (e==Native::decisions_roots || e==Native::decisions_starfall)) || (z && (e==Native::decisions_knowledge || e==Native::decisions_owl)) || e==Native::decisions_keeper;
    Id id=k.step==2?k.answer:0;
    if(target && k.step==1) {
        auto pool=candidates(true,!(e==Native::decisions_starfall || (e==Native::decisions_keeper && z)));
        if(!pool.empty()) {k.carry=option; ask(pool); return;}
    }
    if(e==Native::decisions_starfall) {
        Damage hit;
        for(const auto& u:foe.board) if(!u.absent() && z) hit.hits.emplace_back(u.id,2+s.spellPower(side)+(u.id==id?5:0));
        if(id && (!z || std::ranges::find(foe.board,id,&Unit::id)==foe.board.end())) hit.hits.emplace_back(id,5+s.spellPower(side));
        out.emplace_back(std::move(hit));
    } else if(e==Native::decisions_roots) {
        if(a && id) out.emplace_back(Damage{{{id,2+s.spellPower(side)}}});
        if(z) for(int i=0;i<2;++i) out.emplace_back(Summon{side,c.summons.at(0),0,false});
    } else if(e==Native::decisions_claw) out.emplace_back(Transform{k.source,c.transforms.at(option-1)});
    else if(e==Native::decisions_war) {
        out.emplace_back(Modify{k.source,a?5:0,z?5:0});
        if(z) out.emplace_back(Status{k.source,Guard});
    } else if(e==Native::decisions_keeper) {
        if(z && id) out.emplace_back(Status{id,Muted});
        if(a && id) out.emplace_back(Damage{{{id,2}}});
    } else if(e==Native::decisions_knowledge) {
        if(a) for(int i=0;i<2;++i) out.emplace_back(Draw{side});
        if(z && id) out.emplace_back(Heal{id,7});
    } else if(e==Native::decisions_owl) {
        if(a) out.emplace_back(Heal{leader(side),8});
        if(z && id) out.emplace_back(Damage{{{id,4}}});
    }
}
}
