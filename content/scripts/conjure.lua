return {resolve = function(ctx,p)
    local kind,count = p.effect,p.count
    local outputs = ctx:outputs((kind == 'transform' or kind == 'shapeshift') and 'transform' or
                                kind == 'enemy' and 'enemy' or 'summon')
    local token = outputs[1]
    if kind == 'transform' then ctx:transform(ctx.target,token); return
    elseif kind == 'shapeshift' then
        local pool = {}
        for _,id in ipairs(ctx:all_units()) do if id ~= ctx.source then pool[#pool+1] = id end end
        if #pool > 0 then ctx:transform(ctx:sample(pool,1)[1],ctx:sample(outputs,1)[1]) end
        return
    elseif kind == 'enemy' then
        for i=1,count do ctx:summon_foe(token) end
        return
    elseif kind == 'sequence' then
        for _,id in ipairs(outputs) do ctx:summon(id) end
        return
    elseif kind == 'fill' then count = ctx:resource('slots')
    elseif kind == 'match' then count = #ctx:enemy_units()
    elseif kind == 'freeze_summon' then ctx:status(ctx.target,'freeze')
    elseif kind == 'frostwyrm' then
        ctx:damage(ctx.target,5)
        for _,id in ipairs(ctx:enemy_units()) do ctx:status(id,'freeze') end
    elseif kind == 'ping' or kind == 'bolt' then ctx:damage(ctx.target,kind == 'ping' and 1 or 3)
    elseif kind == 'suffer' then ctx:damage(ctx.source,1)
    elseif kind == 'cost_three' and not ctx:spend(3) then return
    elseif kind == 'upgrade' and ctx:spend(4) then token = outputs[2]
    elseif kind == 'combo' and not ctx:combo() then return
    elseif kind == 'army' then
        local corpses,slots = ctx:resource('corpses'),ctx:resource('slots')
        if count > corpses then count = corpses end
        if count > slots then count = slots end
        if count == 0 or not ctx:spend(count) then return end
    elseif kind == 'ritual' then
        if ctx.step == 0 then ctx:destroy(ctx.target); ctx:resume(1); return end
        if #ctx:friendly_units() < 5 then return end
    end
    for i=1,count do ctx:summon(token) end
end}
