return {resolve = function(ctx, p)
    local effect = p.effect
    if effect == 'armor' then ctx:armor(2)
    elseif effect == 'ping' then ctx:damage(ctx.target, 1)
    elseif effect == 'hunt' then ctx:damage(ctx.foe, 2)
    elseif effect == 'recruit' then ctx:summon(ctx:outputs('summon')[1])
    elseif effect == 'heal' then ctx:restore(ctx.target, 2)
    elseif effect == 'dagger' then ctx:equip(ctx:outputs('equip')[1])
    elseif effect == 'totem' then ctx:totem()
    elseif effect == 'tap' then ctx:draw(1); ctx:damage(ctx.self, 2)
    elseif effect == 'shift' then ctx:hero_attack(1); ctx:armor(1)
    elseif effect == 'fury' then ctx:hero_attack(1)
    elseif effect == 'ghoul' then ctx:summon(ctx:outputs('summon')[1])
    else ctx:invalid_effect() end
end}
