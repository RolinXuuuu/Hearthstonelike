#include "projection.hpp"
#include <stdexcept>

namespace ember {
namespace {
// Commands and masks cross this boundary as integers. Catch any divergence
// at compile time without pulling generated protocol files into the engine.
static_assert(int(Move::Keep)==wire::KEEP);
static_assert(int(Move::Play)==wire::PLAY);
static_assert(int(Move::Attack)==wire::ATTACK);
static_assert(int(Move::Power)==wire::POWER);
static_assert(int(Move::End)==wire::END);
static_assert(int(Move::Choose)==wire::CHOOSE);
static_assert(int(Move::Concede)==wire::CONCEDE);
static_assert(int(Move::Activate)==wire::ACTIVATE);
static_assert(int(Move::Trade)==wire::TRADE);
static_assert(int(Guard)==wire::UNIT_FLAG_GUARD);
static_assert(int(Shield)==wire::UNIT_FLAG_SHIELD);
static_assert(int(Hidden)==wire::UNIT_FLAG_HIDDEN);
static_assert(int(Frozen)==wire::UNIT_FLAG_FROZEN);
static_assert(int(Muted)==wire::UNIT_FLAG_MUTED);
static_assert(int(Charge)==wire::UNIT_FLAG_CHARGE);
static_assert(int(Ephemeral)==wire::UNIT_FLAG_EPHEMERAL);
static_assert(int(Windfury)==wire::UNIT_FLAG_WINDFURY);
static_assert(int(Reborn)==wire::UNIT_FLAG_REBORN);
static_assert(int(LifeSteal)==wire::UNIT_FLAG_LIFE_STEAL);
static_assert(int(SpellPower)==wire::UNIT_FLAG_SPELL_POWER);
static_assert(int(Beast)==wire::UNIT_FLAG_BEAST);
static_assert(int(Adjacent)==wire::UNIT_FLAG_ADJACENT);
static_assert(int(Enraged)==wire::UNIT_FLAG_ENRAGED);
static_assert(int(Location)==wire::UNIT_FLAG_LOCATION);
static_assert(int(Rush)==wire::UNIT_FLAG_RUSH);
static_assert(int(Immune)==wire::UNIT_FLAG_IMMUNE);
static_assert(int(Poison)==wire::UNIT_FLAG_POISON);
static_assert(int(Elusive)==wire::UNIT_FLAG_ELUSIVE);
static_assert(int(Chill)==wire::UNIT_FLAG_CHILL);
static_assert(int(Pacifist)==wire::UNIT_FLAG_PACIFIST);
static_assert(int(IgnoreGuard)==wire::UNIT_FLAG_IGNORE_GUARD);

wire::EventType publicType(EventKind kind) {
    switch(kind) {
    case EventKind::Play: return wire::EVENT_TYPE_PLAY;
    case EventKind::Cast: return wire::EVENT_TYPE_CAST;
    case EventKind::Attack: return wire::EVENT_TYPE_ATTACK;
    case EventKind::Counter: return wire::EVENT_TYPE_COUNTER;
    case EventKind::Secret: return wire::EVENT_TYPE_SECRET;
    case EventKind::Reveal: return wire::EVENT_TYPE_REVEAL;
    case EventKind::Activate: return wire::EVENT_TYPE_ACTIVATE;
    case EventKind::Trade: return wire::EVENT_TYPE_TRADE;
    case EventKind::Summon: return wire::EVENT_TYPE_SUMMON;
    case EventKind::Build: return wire::EVENT_TYPE_BUILD;
    case EventKind::Awaken: return wire::EVENT_TYPE_AWAKEN;
    case EventKind::Transform: return wire::EVENT_TYPE_TRANSFORM;
    case EventKind::Control: return wire::EVENT_TYPE_CONTROL;
    case EventKind::Return: return wire::EVENT_TYPE_RETURN;
    case EventKind::Collapse: return wire::EVENT_TYPE_COLLAPSE;
    case EventKind::Death: return wire::EVENT_TYPE_DEATH;
    case EventKind::Equip: return wire::EVENT_TYPE_EQUIP;
    case EventKind::Unequip: return wire::EVENT_TYPE_UNEQUIP;
    case EventKind::Hero: return wire::EVENT_TYPE_HERO;
    case EventKind::NewPower: return wire::EVENT_TYPE_NEW_POWER;
    case EventKind::Block: return wire::EVENT_TYPE_BLOCK;
    case EventKind::Damage: return wire::EVENT_TYPE_DAMAGE;
    case EventKind::Heal: return wire::EVENT_TYPE_HEAL;
    case EventKind::Armor: return wire::EVENT_TYPE_ARMOR;
    case EventKind::Aura: return wire::EVENT_TYPE_AURA;
    case EventKind::StatusAdd: return wire::EVENT_TYPE_STATUS_ADD;
    case EventKind::StatusRemove: return wire::EVENT_TYPE_STATUS_REMOVE;
    case EventKind::PowerDelta: return wire::EVENT_TYPE_POWER_DELTA;
    case EventKind::LifeDelta: return wire::EVENT_TYPE_LIFE_DELTA;
    case EventKind::LifeCost: return wire::EVENT_TYPE_LIFE_COST;
    case EventKind::HandBuff: return wire::EVENT_TYPE_HAND_BUFF;
    case EventKind::Corpses: return wire::EVENT_TYPE_CORPSES;
    case EventKind::Draw: return wire::EVENT_TYPE_DRAW;
    case EventKind::Burn: return wire::EVENT_TYPE_BURN;
    case EventKind::Discard: return wire::EVENT_TYPE_DISCARD;
    case EventKind::Copy: return wire::EVENT_TYPE_COPY;
    case EventKind::Generate: return wire::EVENT_TYPE_GENERATE;
    case EventKind::Turn: return wire::EVENT_TYPE_TURN;
    case EventKind::Count: break;
    }
    throw std::invalid_argument("unknown engine event");
}
}

void catalogue(const Bundle& b,wire::Reply& reply) {
    for(auto& [id,c]:b.cards) {
        auto f=reply.add_faces();
        f->set_id(id); f->set_name(c.name); f->set_kind(c.kind); f->set_text(c.text);
        f->set_cost(c.cost); f->set_attack(c.attack); f->set_health(c.health);
        f->set_faction(c.faction); f->set_art(c.art);
    }
}
wire::View project(const State& s,const Bundle& b,int side,const Events& events) {
    wire::View v;
    v.set_active(s.active);
    v.set_side(side); v.set_turn(s.turn); v.set_version(s.version); v.set_winner(s.winner); v.set_actor(s.actor());
    v.set_phase(s.phase==Phase::Finished?wire::VIEW_PHASE_OVER:s.phase==Phase::Mulligan?wire::VIEW_PHASE_MULLIGAN:wire::VIEW_PHASE_MAIN);
    if(auto q=s.prompt(); q && s.actor()==side) {
        v.set_skill(q->resume.card);
        for(auto& label:q->labels) v.add_option_labels(label);
        v.set_phase(std::holds_alternative<ChooseCard>(s.pending)?wire::VIEW_PHASE_DISCOVER:std::holds_alternative<ChooseTarget>(s.pending)?wire::VIEW_PHASE_TARGET:wire::VIEW_PHASE_OPTION);
    }
    for(int i:{0,1}) {
        const auto& p=s.players[i];
        auto player=v.add_players();
        player->set_faction(p.faction); player->set_hp(p.hp); player->set_mana(p.mana);
        player->set_crystals(p.crystals); player->set_deck_size(int(p.deck.size()));
        player->set_hand_count(int(p.hand.size())); player->set_relic(p.relic); player->set_kept(p.kept);
        player->set_secret_count(int(p.secrets.size())); player->set_fatigue(p.fatigue);
        player->set_armor(p.armor); player->set_attack(s.power(b,leader(i)));
        player->set_weapon(p.weapon); player->set_durability(p.durability); player->set_weapon_attack(s.weaponPower(b,i));
        player->set_corpses(p.corpses); player->set_power_id(p.power(b).id);
        player->set_hero_card(p.heroCard); player->set_power_cost(p.powerCost(b)); player->set_swings(p.swings);
        player->set_immune(p.invulnerable(b));
        player->set_power_used(p.usedPower); player->set_hero_attacked(p.attacked); player->set_frozen(p.frozen);
        player->set_played(p.played()); player->set_overload(p.overload); player->set_locked(p.locked);
        if(side==i) {
            for(auto id:p.secrets) player->add_secrets(id);
            for(int index=0;index<int(p.hand.size());++index) {
                const auto& slot=p.hand[index];
                auto h=player->add_hand();
                const auto& card=b.cards.at(slot.card);
                const auto price=s.price(b,i,index);
                h->set_card(slot.card); h->set_instance(slot.instance); h->set_cost(price.amount);
                h->set_attack(card.attack+slot.attack); h->set_health(card.health+slot.health);
                h->set_life_cost(price.life); h->set_temporary(slot.temporary);
                h->set_extra_flags(slot.flags); h->set_inherited_spell_power(inheritedSpellPower(slot.inherited));
            }
        }
        for(const auto& u:p.board) {
            auto unit=player->add_board();
            unit->set_id(u.id); unit->set_card(u.card); unit->set_hp(u.hp); unit->set_max_hp(u.maxHp);
            unit->set_attack(s.power(b,u.id)); unit->set_flags(s.flags(i,u)); unit->set_ready(s.canAct(i,u));
            unit->set_location(u.location()); unit->set_cooldown(u.cooldown);
            unit->set_dormant(u.sleep);
        }
    }
    for(auto& c:legal(s,b,side)) {
        auto m=v.add_legal(); m->set_kind(wire::Kind(c.kind)); m->set_source(c.source);
        m->set_target(c.target); m->set_request(c.request);
        m->set_instance(c.instance); m->set_position(c.position);
    }
    for(const auto& e:events) {
        auto f=v.add_events();
        f->set_type(publicType(e.type));
        f->set_source(e.source);
        if(e.type==EventKind::Secret) continue;
        const bool privateTrade=e.type==EventKind::Trade && e.source!=leader(side);
        if(privateTrade) continue;
        f->set_batch_id(e.batch);
        f->set_cause_id(e.cause.id);
        switch(e.type) {
        case EventKind::Draw: case EventKind::Copy: case EventKind::Generate: case EventKind::Burn:
        case EventKind::HandBuff:
            // An upstream payload must not accidentally disclose a slot or card ID.
            if(e.type==EventKind::HandBuff) f->set_value(e.value);
            continue;
        default:
            f->set_target(e.target);
            f->set_value(e.value);
            break;
        }
        f->set_cause_card_id(e.cause.card);
        f->set_origin_id(e.cause.origin);
    }
    return v;
}
}
