return {resolve = function(ctx,p)
    if p.effect == 'shock' then
        if ctx.step == 0 then ctx:status(ctx.target,'mute'); ctx:resume(1)
        else ctx:damage(ctx.target,p.value) end
    elseif p.effect == 'flame' then
        if ctx.step == 0 then
            local n = ctx:stat(ctx.target,'power')
            ctx:destroy(ctx.target)
            ctx:wave(n)
        end
    elseif p.count > 1 then
        local group = ctx:sample(ctx:enemy_units(),p.count)
        for _,id in ipairs(group) do ctx:hit(id,p.value) end
        if #group > 0 then ctx:after_hit(p.effect) end
    else
        ctx:damage(ctx.target,p.value)
        ctx:after_hit(p.effect)
    end
end}
