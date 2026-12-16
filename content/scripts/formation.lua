return {resolve = function(ctx,p)
    local kind,n = p.effect,p.value
    if kind == 'frost' then
        if n > 0 then ctx:wave(n) end
        for _,id in ipairs(ctx:enemy_units()) do ctx:status(id,'freeze') end
    elseif kind == 'dispel' then
        for _,id in ipairs(ctx:enemy_units()) do ctx:status(id,'mute') end
        ctx:draw(1)
    elseif kind == 'fan' then ctx:wave(n); ctx:draw(1)
    elseif kind == 'circle' then
        for _,id in ipairs(ctx:all_units()) do ctx:restore(id,n) end
    elseif kind == 'heal' then
        ctx:heal(n)
        for _,id in ipairs(ctx:friendly_units()) do ctx:restore(id,n) end
    elseif kind == 'equality' then
        for _,id in ipairs(ctx:all_units()) do ctx:set_health(id,1) end
    elseif kind == 'grave' then
        local value = ctx:spend(5) and 3 or 1
        for _,id in ipairs(ctx:friendly_units()) do ctx:modify_attack(id,value) end
    elseif kind == 'spell_power' then
        for _,id in ipairs(ctx:adjacent(ctx.source)) do ctx:status(id,'spell_power') end
    elseif kind == 'elusive' then
        for _,id in ipairs(ctx:friendly_units()) do
            ctx:modify_attack(id,1); ctx:modify_life(id,1); ctx:status(id,'elusive')
        end
    elseif kind == 'shield' then
        for _,id in ipairs(ctx:friendly_units()) do ctx:status(id,'shield') end
    elseif kind == 'murlocs' or kind == 'totems' then
        local race = kind == 'murlocs' and 'race:MURLOC' or 'race:TOTEM'
        for _,id in ipairs(ctx:friendly_units()) do
            if id ~= ctx.source and ctx:has(id,race) then ctx:modify_life(id,n) end
        end
    elseif kind == 'fortify' or kind == 'neighbors' then
        local group = kind == 'fortify' and ctx:friendly_units() or ctx:adjacent(ctx.source)
        for _,id in ipairs(group) do
            if n > 0 then ctx:modify_attack(id,n); ctx:modify_life(id,n) end
            ctx:status(id,'guard')
        end
    else ctx:invalid_effect() end
end}
