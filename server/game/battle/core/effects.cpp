#include "battle/engine.hpp"
#include "battle/core/combat.hpp"
#include "battle/core/resolution.hpp"
#include "battle/core/skills.hpp"
#include "battle/core/effects.hpp"
#include <algorithm>

namespace ember {
int Expansion::query(const std::string& key) const {
    const auto& p=state.players[skill.side];
    if(key=="beast") return std::ranges::any_of(p.board,[&](const Unit& u){return rules.cards.at(u.card).isRace("BEAST");});
    if(key=="hero_attack") return state.power(rules,leader(skill.side));
    if(key=="weapon_attack") return state.weaponPower(rules,skill.side);
    if(key=="armor") return p.armor;
    if(key=="hp") return p.hp;
    if(key=="foe_hand") return int(state.players[1-skill.side].hand.size());
    if(key=="slots") return fieldCap-int(p.board.size());
    if(key=="mana") return p.mana;
    if(key=="secrets") return int(p.secrets.size());
    if(key=="hand_dragon" || key=="hand_shadow") return std::ranges::any_of(p.hand,[&](const HandCard& slot){
        const auto& c=rules.cards.at(slot.card);
        return key=="hand_dragon"?c.isRace("DRAGON"):c.school=="SHADOW";
    });
    if(key=="hand") return int(p.hand.size());
    if(key=="at_cap") return p.crystals>=manaCap;
    if(key=="combo") return p.played()>1;
    if(key=="played") return p.played();
    if(key=="edge") return skill.edge;
    if(key=="corpses") return p.corpses;
    throw std::runtime_error("unknown skill query");
}
int Expansion::inspect(Id id,const std::string& key) const {
    const auto& own=state.players[skill.side];
    if(key=="friendly") return id==leader(skill.side) || std::ranges::find(own.board,id,&Unit::id)!=own.board.end();
    if(key=="power") return state.power(rules,id);
    const auto* u=state.find(id);
    const auto* hero=(id==1 || id==2)?&state.players[id-1]:nullptr;
    if(key=="frozen") return hero?hero->frozen:u && (u->flags&Frozen);
    if(key=="life") return hero?hero->hp:u?u->hp:0;
    if(key=="missing") return hero?hpCap-hero->hp:u?u->maxHp-u->hp:0;
    if(key.starts_with("race:")) return u && rules.cards.at(u->card).isRace(key.substr(5));
    throw std::runtime_error("unknown entity query");
}
Deck Expansion::units(const std::string& scope,Id anchor) const {
    std::vector<int> ids;
    for(int seat:{skill.side,1-skill.side}) {
        if((scope=="own" && seat!=skill.side) || (scope=="foe" && seat==skill.side)) continue;
        const auto& board=state.players[seat].board;
        for(int i=0;i<int(board.size());++i) {
            if(board[i].absent()) continue;
            if(scope=="adjacent" && !(i>0 && board[i-1].id==anchor) &&
               !(i+1<int(board.size()) && board[i+1].id==anchor)) continue;
            ids.push_back(board[i].id);
        }
    }
    return ids;
}
template<class T> void Expansion::ask(int step,int carry,Deck options,std::vector<std::string> labels) {
    if(result.size()>=128 || options.empty() || step<=skill.step || step>12) throw std::runtime_error("invalid continuation");
    Skill next=skill;
    next.step=step; next.carry=carry; next.answer=0;
    result.emplace_back(Ask{T{Prompt{state.nextRequest++,next,std::move(options),std::move(labels)}}});
}
void Expansion::emit(const std::string& op,Id id,int n) {
    const bool reference=op=="summon" || op=="summon_foe" || op=="transform" || op=="equip" || op=="add";
    if(result.size()>=128 || n<0 || (!reference && n>1000000) || id<0) throw std::runtime_error("invalid action");
    int side=skill.side;
    const auto& card=rules.cards.at(skill.card);
    auto damage=[&] {
        if(card.kind!="spell") return n;
        return n+state.spellPower(side);
    };
    if(op=="mechanic") {
        requireNative(card);
        result.emplace_back(Mechanic{skill});
    }
    else if(op=="damage") result.emplace_back(Damage{{{id,damage()}},card.flags&LifeSteal?leader(side):0});
    else if(op=="kill_draw" || op=="survive_draw" || op=="kill_copy") {
        if(result.empty() || !std::holds_alternative<Damage>(result.back())) throw std::runtime_error("missing damage group");
        auto& batch=std::get<Damage>(result.back());
        batch.owner=side;
        batch.outcome=op=="kill_draw"?OnHit::DrawOnKill:op=="survive_draw"?OnHit::DrawOnSurvival:OnHit::CopyOnKill;
    } else if(op=="resume") {
        if(n<=skill.step || n>12) throw std::runtime_error("invalid resume step");
        Skill next=skill; next.step=n; result.emplace_back(next);
    }
    else if(op=="batch_hit") {
        if(result.empty() || !std::holds_alternative<Damage>(result.back()))
            result.emplace_back(Damage{{},card.flags&LifeSteal?leader(side):0});
        auto& batch=std::get<Damage>(result.back());
        if(batch.hits.size()>=2*fieldCap+2) throw std::runtime_error("target budget");
        batch.hits.emplace_back(id,damage());
    } else if(op=="missiles" || op=="unit_missiles" || op=="bombs" || op=="rain" || op=="random_foe" || op=="random_unit") {
        const bool single=op=="random_foe" || op=="random_unit";
        const Pool pool=op=="bombs"?Pool::Others:op=="rain"?Pool::Injured:
            (op=="unit_missiles" || op=="random_unit")?Pool::FoeUnits:Pool::Enemies;
        const int count=single?1:op=="rain"?n:damage();
        if(count>64 || result.size()+count>128) throw std::runtime_error("pulse budget");
        for(int i=0;i<count;++i) result.emplace_back(Pulse{side,pool,single?damage():1,
            pool==Pool::Others?skill.source:0,card.flags&LifeSteal?leader(side):0});
    }
    else if(op=="harvest") result.emplace_back(Damage{{{id,damage()}},0,-1,leader(side)});
    else if(op=="spend") result.emplace_back(Gain{side,Resource::Corpses,-n});
    else if(op=="bounce") result.emplace_back(ZoneChange{side,ZoneOp::Bounce,id,n});
    else if(op=="copy_hand") result.emplace_back(ZoneChange{side,ZoneOp::CopyHand});
    else if(op=="discard") result.emplace_back(ZoneChange{side,ZoneOp::Discard});
    else if(op=="hand_buff") result.emplace_back(ZoneChange{side,ZoneOp::HandBuff,0,n});
    else if(op=="guard_buff") result.emplace_back(ZoneChange{side,ZoneOp::HandBuff,Guard,n});
    else if(op=="steal") result.emplace_back(ZoneChange{side,ZoneOp::Steal,id});
    else if(op=="borrow") result.emplace_back(ZoneChange{side,ZoneOp::Borrow,id});
    else if(op=="temporary") result.emplace_back(ZoneChange{side,ZoneOp::Temporary,id,n});
    else if(op=="conceal") result.emplace_back(ZoneChange{side,ZoneOp::Conceal,id});
    else if(op=="doom") result.emplace_back(ZoneChange{side,ZoneOp::Doom,id});
    else if(op=="last_stand") result.emplace_back(ZoneChange{side,ZoneOp::LastStand});
    else if(op=="expose") result.emplace_back(ZoneChange{side,ZoneOp::Expose});
    else if(op=="legacy") {
        if(!n && !state.find(id)) return;
        Id token=n?n:state.find(id)->card;
        if(rules.cards.at(token).kind!="unit") throw std::runtime_error("invalid legacy");
        result.emplace_back(ZoneChange{side,ZoneOp::Legacy,id,token});
    }
    else if(op=="destroy") result.emplace_back(ZoneChange{side,ZoneOp::Destroy,id});
    else if(op=="set_attack") result.emplace_back(ZoneChange{side,ZoneOp::SetAttack,id,n});
    else if(op=="set_health") result.emplace_back(ZoneChange{side,ZoneOp::SetHealth,id,n});
    else if(op=="swap") result.emplace_back(ZoneChange{side,ZoneOp::SwapStats,id});
    else if(op=="destroy_random") result.emplace_back(ZoneChange{side,ZoneOp::DestroyRandom});
    else if(op=="destroy_all") result.emplace_back(ZoneChange{side,ZoneOp::DestroyAll});
    else if(op=="destroy_units") result.emplace_back(ZoneChange{side,ZoneOp::DestroyUnits,id});
    else if(op=="cull") result.emplace_back(ZoneChange{side,ZoneOp::Cull,0,n});
    else if(op=="brawl") result.emplace_back(ZoneChange{side,ZoneOp::Brawl});
    else if(op=="discard_all") result.emplace_back(ZoneChange{side,ZoneOp::DiscardAll});
    else if(op=="heal") result.emplace_back(Heal{leader(side),n});
    else if(op=="restore") result.emplace_back(Heal{id,n});
    else if(op=="armor") result.emplace_back(Gain{side,Resource::Armor,n});
    else if(op=="hero_attack") result.emplace_back(Gain{side,Resource::Attack,n});
    else if(op=="mana") result.emplace_back(Gain{side,Resource::Mana,n});
    else if(op=="growth") result.emplace_back(Gain{side,Resource::Growth,n});
    else if(op=="corpse") result.emplace_back(Gain{side,Resource::Corpses,n});
    else if(op=="next_spell") result.emplace_back(Gain{side,Resource::SpellDiscount,n});
    else if(op=="next_demon") result.emplace_back(Gain{side,Resource::DemonDiscount,n});
    else if(op=="next_weapon") result.emplace_back(Gain{side,Resource::WeaponDiscount,n});
    else if(op=="next_combo") result.emplace_back(Gain{side,Resource::ComboDiscount,n});
    else if(op=="free_secret") result.emplace_back(Gain{side,Resource::SecretFree,0});
    else if(op=="free_spells") result.emplace_back(Gain{1-side,Resource::SpellsFree,0});
    else if(op=="spell_tax") result.emplace_back(Gain{1-side,Resource::SpellTax,n});
    else if(op=="equip") {
        if(rules.cards.at(n).kind!="weapon") throw std::runtime_error("invalid weapon");
        result.emplace_back(Gain{side,Resource::Equip,n});
    } else if(op=="totem") {
        auto free=state.players[side].availableTotems(card);
        if(!free.empty()) result.emplace_back(Summon{side,free[state.random(uint32_t(free.size()))],0,false});
    }
    else if(op.starts_with("pile:")) {
        static const std::map<std::string,PileOp> ops{{"copy",PileOp::CopyDeck},{"mill",PileOp::Mill},
            {"tutor",PileOp::Tutor},{"recruit",PileOp::Recruit},{"pull",PileOp::PullHand},
            {"clone",PileOp::CopyBoard},{"generate",PileOp::Generate},{"reforge",PileOp::Reforge},
            {"remove",PileOp::DestroyMinions}};
        auto sep=op.find(':',5);
        if(sep==std::string::npos || op.size()>64 || n<1 || n>handCap) throw std::runtime_error("invalid pile command");
        result.emplace_back(PileChange{side,ops.at(op.substr(5,sep-5)),op.substr(sep+1),n});
    } else if(op=="draw_discount") result.emplace_back(Draw{side,n});
    else if(op=="draw" || op=="foe_draw") {
        if(n>32) throw std::runtime_error("draw budget");
        for(int i=0;i<n;i++) result.emplace_back(Draw{op=="draw"?side:1-side});
    } else if(op=="wave" || op=="enemies" || op=="all_units" || op=="everyone") {
        Damage batch;
        const int amount=damage();
        for(int owner:{1-side,side}) {
            if(owner==side && op!="all_units" && op!="everyone") continue;
            if(op=="everyone" || op=="enemies") batch.hits.emplace_back(leader(owner),amount);
            for(auto& u:state.players[owner].board) if(!u.absent()) batch.hits.emplace_back(u.id,amount);
        }
        if(card.flags&LifeSteal) batch.drain=leader(side);
        result.emplace_back(std::move(batch));
    } else if(op=="attack") result.emplace_back(Modify{id,n,0});
    else if(op=="life") result.emplace_back(Modify{id,0,n});
    else if(op=="aura") result.emplace_back(Aura{skill.source,n});
    else if(op=="summon" || op=="summon_foe" || op=="transform") {
        if(rules.cards.at(n).kind!="unit") throw std::runtime_error("invalid summon");
        if(op=="transform") result.emplace_back(Transform{id,n});
        else if(op=="summon_foe") result.emplace_back(Summon{1-side,n,0,false});
        else result.emplace_back(Summon{side,n,0,false,-1,false,false,0,0,skill.right});
    } else if(op=="add") {
        if(!rules.cards.contains(n) || rules.cards.at(n).kind=="power")
            throw std::runtime_error("invalid generated card");
        result.emplace_back(AddCard{side,n});
    } else if(op=="target") ask<ChooseTarget>(n,id,units("own"));
    else if(op=="discover") {
        Deck pool;
        for(auto& [cid,rule]:rules.roster.cards) if(rule.allows(state.players[side].faction)) pool.push_back(cid);
        Deck options;
        while(options.size()<3 && !pool.empty()) {
            int k=state.random(uint32_t(pool.size()));
            options.push_back(pool[k]); pool.erase(pool.begin()+k);
        }
        ask<ChooseCard>(n,0,std::move(options));
    } else {
        static const std::map<std::string,int> flags{{"guard",Guard},{"shield",Shield},{"hidden",Hidden},{"freeze",Frozen},{"mute",Muted},
            {"windfury",Windfury},{"charge",Charge},{"immune",Immune},{"ephemeral",Ephemeral},
            {"poison",Poison},{"elusive",Elusive},{"spell_power",SpellPower}};
        result.emplace_back(Status{id,flags.at(op)});
    }
}
void Expansion::choose(int step,std::string first,std::string second) {
    if(first.size()>80 || second.size()>80) throw std::runtime_error("choice limit");
    ask<ChooseOption>(step,0,{1,2},{std::move(first),std::move(second)});
}

void probe(const State& input,const Bundle& b,Skill skill) {
    State draft=input;
    std::vector<Action> actions;
    Expansion call{draft,b,std::move(skill),actions};
    b.scripts.at(call.card().script)->expand(call);
}

bool cast(State& s,const Bundle& b,Skill skill,std::vector<Action>& out) {
    const auto& card=b.cards.at(skill.card);
    const auto& window=card.trigger;
    if(window=="afterSpell" || window=="played" || window=="eachEnd" || window=="eachStart" || window=="heroAttack" ||
       window=="powerUsed" || window=="summoned" || window=="start" || window=="end" || window=="drew") {
        auto u=s.find(skill.source);
        if(skill.source>2 && (!u || u->card!=skill.card || (u->flags&Muted))) return false;
    }
    if(card.script=="none") return false;
    if(!skill.step && (card.script=="branches" || card.effect=="choice") && s.players[skill.side].has(b,"both_choices")) {
        skill.step=1;
        for(int answer:{1,2}) {skill.answer=answer; out.emplace_back(skill);}
        return true;
    }
    Expansion call{s,b,std::move(skill),out};
    if(auto i=b.scripts.find(card.script); i!=b.scripts.end() && i->second)
        i->second->expand(call);
    else throw std::invalid_argument("missing skill rule: "+card.script);
    return true;
}

namespace {
// Apply modifiers when an effect actually emits its actions. A resumed choice
// can pass through a skill and a native mechanic before producing any damage.
void adjustMagic(const State& s,const Bundle& b,const Skill& skill,std::vector<Action>& actions) {
    if(actions.empty()) return;
    const auto& caster=s.players[skill.side];
    const auto& card=b.cards.at(skill.card);
    int multiplier=1;
    if(card.kind=="spell" || card.kind=="power")
        for(const auto& u:caster.board) if(b.effect(u.card)=="double_magic" && !(u.flags&Muted)) multiplier*=2;
    const bool invert=caster.has(b,"invert_healing");
    if(!invert && multiplier==1) return;
    for(auto& a:actions) {
        if(auto d=std::get_if<Damage>(&a)) for(auto& hit:d->hits) hit.second*=multiplier;
        if(auto pulse=std::get_if<Pulse>(&a)) {
            pulse->amount*=multiplier;
            if(invert && pulse->pool==Pool::Injured) pulse->pool=Pool::InjuredDamage;
        }
        if(auto h=std::get_if<Heal>(&a)) {
            h->n*=multiplier;
            if(invert) a=Damage{{{h->target,h->n}}};
        }
    }
}
}

void ActionResolver::operator()(const Ask& op) {
    s.pending=op.request;
}

void ActionResolver::operator()(const Skill& op) {
    cause={op.card,op.source?op.source:leader(op.side),s.steps,op.side};
    // An earlier frame may have removed, transformed or silenced the source.
    if(!cast(s,b,op,children)) return;
    ev.push_back({EventKind::Cast,cause.origin,op.target,op.card});
    adjustMagic(s,b,op,children);
}

void ActionResolver::operator()(const Mechanic& op) {
    useMechanic(s,b,op.skill,ev,children);
    deaths(s,b,ev,children);
    adjustMagic(s,b,op.skill,children);
}
}
