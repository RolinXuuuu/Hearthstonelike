return {resolve = function(ctx,p)
    if ctx.target == 0 then return end
    if p.effect == 'shield' then ctx:status(ctx.target,'shield'); return end
    ctx:modify_attack(ctx.target,p.value)
    ctx:modify_life(ctx.target,p.count)
    if p.effect == 'guard' then ctx:status(ctx.target,'guard') end
    if p.effect == 'draw' then ctx:draw(1) end
end}
