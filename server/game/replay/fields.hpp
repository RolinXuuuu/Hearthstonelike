#pragma once
#include "battle/model/events.hpp"
#include "battle/state/state.hpp"

namespace ember {
// Snapshot field order belongs to the codec. Keep model types free of archive hooks.
template<class Archive, class Rule> void serialize(Archive& ar, Modifier<Rule>& m) {
    ar(m.rule, m.by.side, m.by.card, m.by.entity, m.until.kind, m.until.tick,
       m.value.amount, m.value.health, m.value.card);
    if(!m.valid()) throw std::runtime_error("invalid modifier");
}
template<class Archive> void serialize(Archive& ar, Unit& v) {
    ar(v.id, v.card, v.attack, v.hp, v.maxHp, v.flags, v.ready, v.attacks, v.cooldown,
       v.fresh, v.returnTo, v.trait, v.tribes, v.spellBonus, v.auraLife,
       v.sleep, v.mods.entries);
}
template<class Archive> void serialize(Archive& ar, HandCard& v) {
    ar(v.card, v.instance, v.discount, v.attack, v.health, v.temporary, v.shadow, v.inherited,
       v.flags, v.blood);
}
template<class Archive> void serialize(Archive& ar, Play& v) {
    ar(v.card, v.countered);
}
template<class Archive, class T> void serialize(Archive& ar, History<T>& v) {
    ar(v.entries, v.previousStart, v.currentStart);
    if(!v.valid()) throw std::runtime_error("invalid history offsets");
}
template<class Archive> void serialize(Archive& ar, Player& v) {
    ar(v.faction, v.hp, v.mana, v.crystals, v.fatigue, v.kept, v.usedPower, v.deck, v.hand,
       v.nextInstance, v.board, v.relic, v.secrets, v.armor, v.bonusAttack, v.durability,
       v.weaponAttack, v.corpses, v.weapon, v.attacked, v.frozen, v.overload,
       v.locked, v.corpsesSpent, v.mods.entries, v.swings, v.heroCard, v.powerOverride,
       v.immune, v.healed, v.heroHealed, v.plays, v.grave, v.inserted, v.lastDraw);
}
template<class Archive> void serialize(Archive& ar, Skill& v) {
    ar(v.side, v.card, v.source, v.target, v.step, v.answer, v.carry, v.edge, v.right, v.picked);
}
template<class Archive> void serialize(Archive& ar, Prompt& v) {
    ar(v.id, v.resume, v.options, v.labels);
}
template<class Archive> void serialize(Archive& ar, Damage& v) {
    ar(v.hits, v.drain, v.counterDrain, v.harvest, v.outcome, v.owner, v.strikeFlags, v.counterFlags,
       v.attacker, v.weapon);
}
template<class Archive> void serialize(Archive& ar, Heal& v) {
    ar(v.target, v.n);
}
template<class Archive> void serialize(Archive& ar, Pulse& v) {
    ar(v.side, v.pool, v.amount, v.exclude, v.drain);
}
template<class Archive> void serialize(Archive& ar, Draw& v) {
    ar(v.side, v.discount);
}
template<class Archive> void serialize(Archive& ar, PileChange& v) {
    ar(v.side, v.op, v.filter, v.count);
}
template<class Archive> void serialize(Archive& ar, Summon& v) {
    ar(v.side, v.card, v.target, v.enter, v.position, v.reborn, v.edge, v.attack, v.health, v.right,
       v.copy, v.rescue, v.frozen, v.inherited, v.extraFlags, v.duplicate);
}
template<class Archive> void serialize(Archive& ar, Modify& v) {
    ar(v.target, v.attack, v.life);
}
template<class Archive> void serialize(Archive& ar, Status& v) {
    ar(v.target, v.flag);
}
template<class Archive> void serialize(Archive& ar, Aura& v) {
    ar(v.source, v.attack);
}
template<class Archive> void serialize(Archive& ar, Transform& v) {
    ar(v.target, v.card);
}
template<class Archive> void serialize(Archive& ar, AddCard& v) {
    ar(v.side, v.card);
}
template<class Archive> void serialize(Archive& ar, Ask& v) {
    ar(v.request);
}
template<class Archive> void serialize(Archive& ar, Advance& v) {
    ar(v.phase);
}
template<class Archive> void serialize(Archive& ar, Gain& v) {
    ar(v.side, v.type, v.n);
}
template<class Archive> void serialize(Archive& ar, Expire& v) {
    ar(v.side);
}
template<class Archive> void serialize(Archive& ar, ZoneChange& v) {
    ar(v.side, v.op, v.target, v.amount);
}
template<class Archive> void serialize(Archive& ar, Mechanic& v) {
    ar(v.skill);
}
template<class Archive> void serialize(Archive& ar, Reaction& v) {
    ar(v.timing, v.side, v.subject);
}
template<class Archive> void serialize(Archive& ar, Combat& v) {
    ar(v.side, v.source, v.target, v.mode);
}
template<class Archive> void serialize(Archive& ar, FreePlay& v) {
    ar(v.side, v.card);
}
template<class Archive> void serialize(Archive& ar, Cause& v) {
    ar(v.card, v.origin, v.id, v.controller);
}
template<class Archive> void serialize(Archive& ar, Event& v) {
    ar(v.type, v.source, v.target, v.value, v.cause, v.batch);
}
template<class Archive> void serialize(Archive& ar, Frame& v) {
    ar(v.action, v.depth, v.cause);
}
template<class Archive> void serialize(Archive& ar, State& v) {
    ar(v.content, v.phase, v.active, v.turn, v.version, v.winner, v.players, v.queue, v.pending,
       v.seed, v.cursor, v.nextId, v.nextRequest, v.steps, v.births, v.fastMatch);
}
template<class Archive> void serialize(Archive&, MulliganRequest&) {}
}
