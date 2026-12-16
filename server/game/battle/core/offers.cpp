#include "battle/core/game.hpp"
#include <algorithm>

namespace ember {
namespace {
bool match(const Card& c,const DeckRule& rule,const std::string& e) {
    const bool unit=c.kind=="unit", spell=c.kind=="spell" || c.kind=="secret";
    if(e=="taunt_offer" || e=="buff_offer") return unit && (c.flags&Guard);
    if(e=="mech_offer") return unit && c.isRace("MECHANICAL");
    if(e=="dragon_offer") return unit && c.isRace("DRAGON");
    if(e=="demon_offer") return unit && c.isRace("DEMON");
    if(e=="holy_offer") return spell && c.school=="HOLY";
    if(e=="one_offer") return c.cost==1;
    if(e=="cry_offer") return unit && c.battlecry;
    if(e=="glacier") return unit && c.cost==8;
    if(e=="outcast_offer") return c.outcast;
    if(e=="blood_offer") return rule.runes[0]>0;
    if(e=="frost_strike") return rule.runes[1]>0;
    if(e=="unholy_offer") return rule.runes[2]>0;
    if(e=="orb" || e=="freeze_offer" || e=="ivory" || e=="idol_spell") return spell;
    if(e=="idol_unit") return unit;
    if(e=="dark_beast") return unit && c.isRace("BEAST");
    throw std::logic_error("unknown offer filter: "+e);
}
}

void discover(State& s,const Bundle& b,Skill k,std::vector<Action>& out) {
    const Card& source=b.cards.at(k.card);
    auto& p=s.players[k.side];
    auto e=source.effect;
    static const std::array<std::string,6> gifts{"+2/+2","圣盾","吸血","突袭","复生","风怒"};
    if(e=="dark_beast" && k.step==1) {
        k.step=2; k.carry=k.answer; k.answer=0;
        out.emplace_back(Ask{ChooseOption{Prompt{s.nextRequest++,k,{1,2},{"保留 · "+b.cards.at(k.carry).name,"回溯一次"}}}});
        return;
    }
    if(e=="dark_beast" && k.step==2) {
        if(k.answer==1) k.answer=k.carry;
        else {k.picked.clear(); k.answer=k.carry=0;}
    }
    if(e=="idol") {
        if(!k.step && !p.has(1076287)) {
            k.step=1;
            out.emplace_back(Ask{ChooseOption{Prompt{s.nextRequest++,k,{1,2},{"发现随从","发现法术"}}}});
            return;
        }
        if(!k.step) {
            auto other=k; other.step=1; other.answer=2;
            k.step=1; k.answer=1;
            out.emplace_back(Mechanic{k}); out.emplace_back(Mechanic{other}); return;
        }
        if(k.step==1) { k.carry=k.answer; k.answer=0; }
        e=k.carry==1?"idol_unit":"idol_spell";
    }
    if(e=="unholy_offer" && p.undeadTurn<s.turn-1) return;
    if(e=="mech_offer" && !std::ranges::any_of(p.board,[&](auto& u){
        return u.id!=k.source && b.cards.at(u.card).isRace("MECHANICAL");})) return;
    const bool fromDeck=e=="tracking" || e=="deck_spell" || e=="deck_beast" || e=="topdeck";
    if(!k.answer) {
        Deck pool,choices;
        if(e=="gift") choices=source.offers;
        else if(fromDeck) {
            for(auto it=p.deck.rbegin();it!=p.deck.rend();++it) {
                const auto& c=b.cards.at(*it);
                if(e=="deck_spell" && c.kind!="spell" && c.kind!="secret") continue;
                if(e=="deck_beast" && !c.isRace("BEAST")) continue;
                if(e=="topdeck") {
                    if(std::ranges::find(choices,*it)==choices.end()) choices.push_back(*it);
                    if(it-p.deck.rbegin()==2) break;
                } else pool.push_back(*it);
            }
        } else {
            if(e=="outcast_offer") ++p.prices.outcast;
            for(auto& [id,rule]:b.roster.cards) {
                const auto& c=b.cards.at(id);
                if(id!=k.card && rule.allows(p.faction) && c.script!="pending" && match(c,rule,e)) pool.push_back(id);
            }
        }
        while(choices.size()<3 && !pool.empty()) {
            Id id=pool[s.random(uint32_t(pool.size()))];
            choices.push_back(id); std::erase(pool,id);
        }
        if(choices.empty()) return;
        ++k.step;
        std::vector<std::string> labels;
        if(e=="dark_beast") for(auto id:choices) {
            const int bonus=s.random(uint32_t(gifts.size()));
            k.picked.push_back(id); k.picked.push_back(bonus);
            labels.push_back(gifts[bonus]+(p.beastLast?" · 费用 -1":""));
        }
        out.emplace_back(Ask{ChooseCard{Prompt{s.nextRequest++,k,choices,labels}}});
        return;
    }
    if(fromDeck && e!="deck_beast") {
        auto it=std::find(p.deck.rbegin(),p.deck.rend(),k.answer);
        if(it==p.deck.rend()) return;
        const bool extra=p.remove(int(std::prev(it.base())-p.deck.begin()));
        p.insert(int(p.deck.size()),k.answer,extra);
        if(e!="topdeck") out.emplace_back(Draw{k.side});
        return;
    }
    if(e=="glacier") {
        Summon unit{k.side,k.answer,0,false}; unit.frozen=true;
        out.emplace_back(unit); return;
    }
    if(e=="ivory") out.emplace_back(Heal{leader(k.side),b.cards.at(k.answer).cost});
    if(p.hand.size()>=handCap) return;
    auto slot=p.fresh(k.answer);
    slot.temporary=e=="gift";
    if(e=="buff_offer") {slot.attack=1; slot.health=2;}
    if(e=="cry_offer") slot.discount=1;
    if(e=="dark_beast") {
        static constexpr std::array<int,6> flags{0,Shield,LifeSteal,Rush,Reborn,Windfury};
        for(size_t i=0;i+1<k.picked.size();i+=2) if(k.picked[i]==k.answer) {
            slot.flags=flags.at(k.picked[i+1]);
            if(!slot.flags) slot.attack=slot.health=2;
        }
        slot.discount=p.beastLast?1:0;
    }
    p.hand.push_back(slot);
}
}
