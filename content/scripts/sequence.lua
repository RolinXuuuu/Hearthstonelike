return {resolve = function(ctx,p)
    local e = p.effect
    if e == 'last_spells' or e == 'site_destroy' or e == 'shield_knight' or e == 'weaken' then ctx:mechanic()
    elseif e == 'duel' or e == 'challenge' or e == 'weakest' or e == 'crusade' or e == 'wisdom' then ctx:mechanic()
    elseif e == 'edge_attack' then if ctx:outcast() then ctx:hero_attack(3) end
    elseif e == 'vanish' then
        for _,id in ipairs(ctx:all_units()) do ctx:bounce(id,0) end
    elseif e == 'betray' then
        for _,id in ipairs(ctx:adjacent(ctx.target)) do ctx:hit(id,ctx:stat(ctx.target,'power')) end
    elseif e == 'return_next' then
        ctx:damage(ctx.foe,2)
        if ctx:combo() then ctx:mechanic() end
    elseif ctx:combo() then
        if e == 'edwin' then
            local n = (ctx:resource('played') - 1) * 2
            ctx:modify_attack(ctx.source,n); ctx:modify_life(ctx.source,n)
        elseif e == 'last_play' then ctx:mechanic()
        elseif ctx.target ~= 0 then
            if e == 'kidnap' then ctx:bounce(ctx.target,0)
            elseif e == 'buff_combo' then ctx:modify_attack(ctx.target,4)
            elseif e == 'agent' then ctx:damage(ctx.target,3) end
        end
    end
end}
