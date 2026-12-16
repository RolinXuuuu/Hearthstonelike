return {resolve = function(ctx,p)
    local kind = p.effect
    if kind == 'ice' then
        local group = ctx:enemy_units()
        group[#group+1] = ctx.foe
        for _,id in ipairs(ctx:sample(group,2)) do ctx:hit(id,1) end
    elseif kind == 'low_attack' then ctx:status(ctx.target,'charge')
    elseif kind == 'secret' then
        if ctx:resource('secrets') > 0 then ctx:modify_attack(ctx.source,2); ctx:modify_life(ctx.source,2) end
    else
        local pool = {}
        if kind == 'restore' and ctx:stat(ctx.self,'missing') > 0 then pool[1] = ctx.self end
        for _,id in ipairs(ctx:friendly_units()) do
            if kind == 'restore' and ctx:stat(id,'missing') > 0 or kind ~= 'restore' and id ~= ctx.source then
                pool[#pool+1] = id
            end
        end
        local id = ctx:sample(pool,1)[1]
        if not id then return end
        if kind == 'restore' then ctx:restore(id,p.value); return end
        if kind == 'attack' or kind == 'both' then ctx:modify_attack(id,1) end
        if kind == 'life' or kind == 'both' then ctx:modify_life(id,1) end
    end
end}
