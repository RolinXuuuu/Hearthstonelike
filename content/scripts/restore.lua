return {resolve = function(ctx,p)
    ctx:restore(ctx.target,p.value)
    if p.effect == 'draw' then ctx:draw(1) end
end}
