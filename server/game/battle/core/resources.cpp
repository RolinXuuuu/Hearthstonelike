#include "battle/core/combat.hpp"
#include "battle/core/resolution.hpp"
#include <algorithm>

namespace ember {

void ActionResolver::operator()(const Gain& op) {
    auto& p=s.players.at(op.side);
    const auto hero=leader(op.side);
    const auto by=origin(op.side,cause);
    switch(op.type) {
    case Resource::Armor: p.armor+=op.n; ev.push_back({EventKind::Armor,0,hero,op.n}); break;
    case Resource::Attack: p.bonusAttack+=op.n; ev.push_back({EventKind::PowerDelta,0,hero,op.n}); break;
    case Resource::Equip: {
        const auto& item=b.cards.at(op.n);
        if(item.kind!="weapon" || item.health<1) throw std::logic_error("invalid equipment");
        breakWeapon(s,b,op.side,ev,children);
        p.weapon=item.id; p.durability=item.health; p.weaponAttack=item.attack;
        ev.push_back({EventKind::Equip,hero,0,item.id});
        break;
    }
    case Resource::Mana: p.mana=std::min(manaCap,p.mana+op.n); break;
    case Resource::Growth: p.crystals=std::min(manaCap,p.crystals+op.n); break;
    case Resource::SpellDiscount: p.mods.add(PlayerMod::NextSpell,by,ownerEnds(),{op.n}); break;
    case Resource::DemonDiscount: p.mods.add(PlayerMod::NextDemon,by,{},{op.n}); break;
    case Resource::WeaponDiscount: p.mods.add(PlayerMod::NextWeapon,by,{},{op.n}); break;
    case Resource::ComboDiscount: p.mods.add(PlayerMod::NextCombo,by,ownerEnds(),{op.n}); break;
    case Resource::SecretFree: p.mods.add(PlayerMod::FreeSecret,by,ownerEnds()); break;
    case Resource::SpellsFree: p.mods.add(PlayerMod::FreeSpells,by,ownerEnds()); break;
    case Resource::SpellTax: p.mods.add(PlayerMod::SpellTax,by,ownerEnds(std::max(1,op.n))); break;
    case Resource::Corpses:
        if(p.corpses+op.n<0) throw std::logic_error("insufficient corpses");
        if(op.n<0) p.corpsesSpent-=op.n;
        {int before=p.corpses; p.gainCorpses(b,op.n); ev.push_back({EventKind::Corpses,0,hero,p.corpses-before});} break;
    }
}
}
