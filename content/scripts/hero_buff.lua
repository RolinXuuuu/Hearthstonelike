return {resolve = function(ctx,p)
    if p.effect == 'choice' then
        if ctx.step == 0 then ctx:choose_option(1,'本回合攻击力 +4','获得 8 点护甲')
        elseif ctx.answer == 1 then ctx:hero_attack(4)
        else ctx:armor(8) end
    elseif p.effect == 'growth' then
        if ctx:at_cap() then ctx:add_card(ctx:outputs('gain')[1]) else ctx:growth(1) end
    elseif p.effect == 'armor_draw' then ctx:armor(p.value); ctx:draw(1)
    elseif p.effect == 'armor' then ctx:armor(p.value)
    elseif p.effect == 'bite' then ctx:armor(p.value); ctx:hero_attack(p.value)
    elseif p.effect == 'attack_draw' then ctx:hero_attack(p.value); ctx:draw(1)
    elseif p.effect == 'attack' then ctx:hero_attack(p.value)
    else ctx:invalid_effect() end
end}
