return {resolve = function(ctx,p)
    if p.effect == 'bounce' then ctx:bounce(ctx.target,p.value)
    elseif p.effect == 'copy_hand' then ctx:copy_hand()
    elseif p.effect == 'steal' then ctx:steal(ctx.target)
    elseif p.effect == 'destroy' then ctx:destroy(ctx.target)
    elseif p.effect == 'random' then ctx:destroy_random()
    elseif p.effect == 'all' then ctx:destroy_all()
    else ctx:invalid_effect() end
end}
