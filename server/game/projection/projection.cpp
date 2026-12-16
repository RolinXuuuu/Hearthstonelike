#include "projection.hpp"
namespace ember {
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
    v.set_phase(s.phase==Phase::Finished?"over":s.phase==Phase::Mulligan?"mulligan":"main");
    if(auto q=s.prompt(); q && s.actor()==side) {
        v.set_skill(q->resume.card);
        for(auto& label:q->labels) v.add_option_labels(label);
        v.set_phase(std::holds_alternative<ChooseCard>(s.pending)?"discover":std::holds_alternative<ChooseTarget>(s.pending)?"target":"option");
    }
    for(int i:{0,1}) {
        const auto& p=s.players[i];
        auto player=v.add_players();
        player->set_faction(p.faction); player->set_hp(p.hp); player->set_mana(p.mana);
        player->set_crystals(p.crystals); player->set_deck_size(int(p.deck.size()));
        player->set_hand_count(int(p.hand.size())); player->set_relic(p.relic); player->set_kept(p.kept);
        player->set_secret_count(int(p.secrets.size())); player->set_fatigue(p.fatigue);
        player->set_armor(p.armor); player->set_attack(s.power(leader(i)));
        player->set_weapon(p.weapon); player->set_durability(p.durability); player->set_weapon_attack(s.weaponPower(i));
        player->set_corpses(p.corpses); player->set_power_id(p.power(b).id);
        player->set_hero_card(p.heroCard); player->set_power_cost(p.powerCost(b)); player->set_swings(p.swings);
        player->set_immune(p.invulnerable());
        player->set_power_used(p.usedPower); player->set_hero_attacked(p.attacked); player->set_frozen(p.frozen);
        player->set_played(p.played); player->set_overload(p.overload); player->set_locked(p.locked);
        if(side==i) {
            for(auto id:p.secrets) player->add_secrets(id);
            for(int index=0;index<int(p.hand.size());++index) {
                const auto& slot=p.hand[index];
                auto h=player->add_hand();
                const auto& card=b.cards.at(slot.card);
                h->set_card(slot.card); h->set_instance(slot.instance); h->set_cost(s.cost(b,i,index));
                h->set_attack(card.attack+slot.attack); h->set_health(card.health+slot.health);
                h->set_life_cost(p.paysLife(slot)); h->set_temporary(slot.temporary);
                h->set_extra_flags(slot.flags); h->set_inherited(slot.inherited);
            }
        }
        for(const auto& u:p.board) {
            auto unit=player->add_board();
            unit->set_id(u.id); unit->set_card(u.card); unit->set_hp(u.hp); unit->set_max_hp(u.maxHp);
            unit->set_attack(s.power(u.id)); unit->set_flags(s.flags(i,u)); unit->set_ready(s.canAct(i,u));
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
        auto f=v.add_events(); f->set_type(e.type); f->set_source(e.source); f->set_target(e.target); f->set_value(e.value);
        if(e.type!="secret") {
            f->set_cause_card_id(e.cause.card); f->set_origin_id(e.cause.origin);
            f->set_batch_id(e.batch); f->set_cause_id(e.cause.id);
        }
    }
    return v;
}
}
