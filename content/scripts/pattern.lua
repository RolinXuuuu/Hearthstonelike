return {resolve = function(ctx,p)
    local kind,n,target = p.effect,p.value,ctx.target
    if kind == 'sample' then
        for _,id in ipairs(ctx:sample(ctx:enemy_units(),p.count)) do ctx:hit(id,n) end
    elseif kind == 'sweep' then
        ctx:hit(target,n)
        if target ~= ctx.foe then ctx:hit(ctx.foe,1) end
        for _,id in ipairs(ctx:enemy_units()) do if id ~= target then ctx:hit(id,1) end end
    elseif kind == 'cone' or kind == 'blast' then
        local others = ctx:adjacent(target)
        if kind == 'cone' then
            ctx:status(target,'freeze')
            for _,id in ipairs(others) do ctx:status(id,'freeze') end
        end
        ctx:hit(target,n)
        for _,id in ipairs(others) do ctx:hit(id,p.count) end
    elseif kind == 'paired' then ctx:hit(target,n); ctx:hit(ctx.self,n)
    elseif kind == 'others' or kind == 'other_units' then
        if kind == 'others' then ctx:hit(ctx.foe,n); ctx:hit(ctx.self,n) end
        for _,id in ipairs(ctx:all_units()) do if id ~= ctx.source then ctx:hit(id,n) end end
    elseif kind == 'remains' then
        local amount = ctx:resource('corpses')
        if amount > p.count then amount = p.count end
        if amount > 0 and ctx:spend(amount) then
            for i=1,amount do ctx:area('random_foe',n) end
        end
    else ctx:invalid_effect() end
end}
