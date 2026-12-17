#include "battle/core/board.hpp"
#include "battle/core/combat.hpp"
#include "battle/core/resolution.hpp"
#include "battle/core/triggers.hpp"
#include <algorithm>
#include <numeric>

namespace ember {
void Player::insert(int index,Id id,bool generated) {
    for(auto& i:inserted) if(i>=index) ++i;
    deck.insert(deck.begin()+index,id);
    if(generated) inserted.push_back(index);
}
bool Player::remove(int index) {
    const bool generated=std::erase(inserted,index)>0;
    for(auto& i:inserted) if(i>index) --i;
    deck.erase(deck.begin()+index);
    return generated;
}
void Player::gainCorpses(const Bundle& b,int n) {
    if(n>0) for(auto& u:board) if(b.effect(u.card)=="corpse_tutor" && !(u.flags&Muted)) n*=2;
    corpses+=n;
}
void onDraw(State& s,const Bundle& b,int side,std::vector<Action>& out) {
    auto& p=s.players[side];
    auto& foe=s.players[1-side];
    auto& slot=p.hand.back();
    const auto& c=b.cards.at(slot.card);
    if(c.kind=="unit") {
        slot.inherited=p.mods.sum(PlayerMod::NextDrawPower);
        p.mods.remove(PlayerMod::NextDrawPower);
    }
    for(auto& u:foe.board) if(b.effect(u.card)=="replicate_draw" && !(u.flags&Muted) && foe.hand.size()<handCap) {
        auto copy=foe.fresh(c.id); copy.discount=c.cost-1; foe.hand.push_back(copy);
    }
    notify(s,b,out,"drew",side,leader(side),c.id);
}
namespace {
bool matches(const Card& c,const std::string& filter,int faction) {
    const bool spell=c.isSpell();
    if(filter=="any") return true;
    if(filter=="unit" || filter=="highest") return c.kind=="unit";
    if(filter=="small") return c.kind=="unit" && c.cost<=4;
    if(filter=="weapon") return c.kind=="weapon";
    if(filter=="spell") return spell;
    if(filter=="frost") return spell && c.school=="FROST";
    if(filter=="mage") return spell && c.faction==2;
    if(filter=="shaman") return spell && c.faction==7;
    if(filter=="legend") return c.kind=="unit" && c.rarity=="LEGENDARY";
    if(filter=="other") return c.faction && c.faction!=faction;
    if(filter=="jackpot") return c.faction && c.faction!=faction && spell && c.cost>=5;
    if(filter=="warrior_spell") return spell && c.faction==1;
    if(filter=="warrior_unit") return c.kind=="unit" && c.faction==1;
    if(filter=="warrior_weapon") return c.kind=="weapon" && c.faction==1;
    if(filter.starts_with("race:")) return c.kind=="unit" && c.isRace(filter.substr(5));
    throw std::invalid_argument("unknown card filter: "+filter);
}
// Select by physical index. Copies of the same prototype are separate draws.
int choose(State& s,const Bundle& b,const Deck& deck,const std::string& filter) {
    std::vector<int> eligible;
    int high=-1;
    for(int i=0;i<int(deck.size());++i) {
        const auto& c=b.cards.at(deck[i]);
        if(!matches(c,filter,0)) continue;
        if(filter=="highest") {
            if(c.cost<high) continue;
            if(c.cost>high) {high=c.cost; eligible.clear();}
        }
        eligible.push_back(i);
    }
    return eligible.empty()?-1:eligible[s.random(uint32_t(eligible.size()))];
}
}

void changePile(State& s,const Bundle& b,const PileChange& op,Events& ev,std::vector<Action>& children) {
    auto& p=s.players.at(op.side);
    auto& foe=s.players[1-op.side];
    const Id hero=leader(op.side);
    if(op.count<1 || op.count>handCap) throw std::invalid_argument("invalid pile budget");
    if(op.op==PileOp::CopyDeck || op.op==PileOp::Generate) {
        const bool copy=op.op==PileOp::CopyDeck;
        Deck pool;
        if(copy) pool=foe.deck;
        else for(const auto& [id,rule]:b.roster.cards) {
            if(!matches(b.cards.at(id),op.filter,p.faction)) continue;
            if((op.filter=="other" || op.filter=="jackpot") && rule.allows(p.faction)) continue;
            pool.push_back(id);
        }
        for(int i=0;i<op.count && !pool.empty() && p.hand.size()<handCap;++i) {
            auto it=pool.begin()+s.random(uint32_t(pool.size()));
            p.hand.push_back(p.fresh(*it));
            ev.push_back({copy?EventKind::Copy:EventKind::Generate,hero});
            if(copy) pool.erase(it);
        }
        return;
    }
    if(op.op==PileOp::Mill) {
        if(!foe.deck.empty()) {foe.remove(int(foe.deck.size())-1); ev.push_back({EventKind::Burn,leader(1-op.side)});}
        return;
    }
    if(op.op==PileOp::PullHand || op.op==PileOp::DestroyMinions) {
        if(op.op==PileOp::PullHand && foe.board.size()>=fieldCap) return;
        Deck hand;
        for(const auto& slot:foe.hand) hand.push_back(slot.card);
        int i=choose(s,b,hand,"unit");
        if(i>=0) {
            auto slot=foe.hand[i];
            foe.hand.erase(foe.hand.begin()+i);
            if(op.op==PileOp::PullHand)
                children.emplace_back(Summon{1-op.side,slot.card,0,false,-1,false,false,slot.attack,slot.health});
            else ev.push_back({EventKind::Discard,leader(1-op.side),0,slot.card});
        }
        if(op.op==PileOp::DestroyMinions) {
            int j=choose(s,b,foe.deck,"unit");
            if(j>=0) {foe.remove(j); ev.push_back({EventKind::Burn,leader(1-op.side)});}
            children.emplace_back(ZoneChange{op.side,ZoneOp::DestroyRandom});
        }
        return;
    }
    const bool clone=op.op==PileOp::CopyBoard;
    auto& deck=clone?foe.deck:p.deck;
    for(int i=0;i<op.count;++i) {
        const bool summon=clone || op.op==PileOp::Recruit;
        if(summon && p.board.size()>=fieldCap) break;
        int k=choose(s,b,deck,op.filter);
        if(k<0) break;
        Id id=deck[k];
        if(!clone) p.remove(k);
        if(summon) {children.emplace_back(Summon{op.side,id,0,false}); break;}
        if(p.hand.size()==handCap) {ev.push_back({EventKind::Burn,hero}); continue;}
        auto slot=p.fresh(id);
        if(op.op==PileOp::Reforge && p.corpses>0) {
            --p.corpses; ++p.corpsesSpent; slot.discount=1; ev.push_back({EventKind::Corpses,0,hero,-1});
        }
        p.hand.push_back(slot);
        ev.push_back({EventKind::Draw,hero});
        onDraw(s,b,op.side,children);
    }
}

void take(Player& p) {
    if(p.hand.size()<handCap) p.hand.push_back(p.fresh(p.deck.back()));
    p.remove(int(p.deck.size())-1);
}

void ActionResolver::operator()(const Draw& op) {
    auto& p=s.players.at(op.side);
    p.lastDraw=p.deck.empty()?0:p.deck.back();
    if(p.deck.empty()) children.emplace_back(Damage{{{leader(op.side),++p.fatigue}}});
    else if(b.cards.at(p.deck.back()).trigger=="draw") {
        const auto id=p.deck.back(); p.remove(int(p.deck.size())-1);
        // A cast-when-drawn card runs its own program before its replacement draw.
        children.emplace_back(Skill{op.side,id});
        children.emplace_back(op);
    } else {
        const bool burn=p.hand.size()==handCap;
        ev.push_back({burn?EventKind::Burn:EventKind::Draw,leader(op.side)});
        take(p);
        if(!burn) {
            p.hand.back().discount=op.discount;
            onDraw(s,b,op.side,children);
        }
    }
}

void ActionResolver::operator()(const PileChange& op) {
    changePile(s,b,op,ev,children);
    deaths(s,b,ev,children);
}

void ActionResolver::operator()(const AddCard& op) {
    auto& p=s.players.at(op.side);
    if(p.hand.size()<handCap) p.hand.push_back(p.fresh(op.card));
}
}
