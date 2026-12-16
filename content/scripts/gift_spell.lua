return {resolve = function(ctx,p)
    if p.effect == 'blast' then
        ctx:hit(ctx.target,3)
        for _,id in ipairs(ctx:enemy_units()) do if id ~= ctx.target then ctx:hit(id,1) end end
        ctx:status(ctx.target,'freeze')
    else
        local ids,least = {ctx.foe}, ctx:stat(ctx.foe,'life')
        for _,id in ipairs(ctx:enemy_units()) do
            local hp = ctx:stat(id,'life')
            if hp < least then ids = {}; least = hp end
            if hp == least then ids[#ids+1] = id end
        end
        ctx:damage(ctx:sample(ids,1)[1],2)
        if ctx.step == 0 then ctx:resume(1) end
    end
end}
