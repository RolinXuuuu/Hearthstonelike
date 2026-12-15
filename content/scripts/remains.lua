return {resolve = function(ctx,p)
    if p.effect == 'gain' then ctx:corpse(1)
    elseif p.effect == 'harvest' then ctx:harvest(ctx.target,p.value)
    elseif p.effect == 'buff' then ctx:hand_buff(ctx:spend(2) and 2 or 1)
    elseif p.effect == 'draw' then
        ctx:draw(1)
        if ctx:spend(2) then ctx:draw(1) end
    else ctx:invalid_effect() end
end}
