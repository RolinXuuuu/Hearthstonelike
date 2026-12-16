return {resolve = function(ctx,p)
    if ctx.target == 0 then return end
    if p.effect == 'freeze' or p.effect == 'poison' then ctx:status(ctx.target,p.effect)
    elseif p.effect == 'mute' or p.effect == 'mute_life' then
        ctx:status(ctx.target,'mute')
        if p.effect == 'mute_life' then ctx:modify_life(ctx.target,p.value) end
    else ctx:invalid_effect() end
end}
