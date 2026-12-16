return {resolve = function(ctx,p)
    local id,kind,n = ctx.target,p.effect,p.value
    if kind == 'corpse' then
        if ctx:spend(1) then ctx:modify_attack(ctx.source,1); ctx:modify_life(ctx.source,2) end
    elseif kind == 'hand' then ctx:modify_life(ctx.source,ctx:hand_size())
    elseif kind == 'weapon' then ctx:modify_attack(ctx.source,ctx:resource('weapon_attack'))
    elseif kind == 'allies' then
        local bonus = #ctx:friendly_units()-1
        if bonus > 0 then ctx:modify_attack(ctx.source,bonus); ctx:modify_life(ctx.source,bonus) end
    elseif id == 0 then return
    elseif kind == 'lance' then
        if ctx:has(id,'frozen') then ctx:damage(id,n) else ctx:status(id,'freeze') end
    elseif kind == 'frozen_draw' then
        ctx:damage(id,n)
        if ctx:has(id,'frozen') then ctx:draw(1) end
    elseif kind == 'desperate' then ctx:damage(id,ctx:resource('hp') <= 12 and n+2 or n)
    elseif kind == 'hero_attack' or kind == 'armor' then ctx:damage(id,ctx:resource(kind))
    elseif kind == 'combo' then ctx:modify_attack(id,ctx:combo() and 2*n or n)
    elseif kind == 'demon' then
        if ctx:has(id,'friendly') and ctx:has(id,'race:DEMON') then ctx:modify_attack(id,n); ctx:modify_life(id,n)
        else ctx:damage(id,n) end
    elseif kind == 'balance' then
        if ctx:has(id,'friendly') then ctx:restore(id,n) else ctx:damage(id,n) end
    elseif kind == 'if_attacked' or kind == 'if_equipped' then ctx:damage(id,n)
    else ctx:invalid_effect() end
end}
