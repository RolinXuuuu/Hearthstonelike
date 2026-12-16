return {resolve = function(ctx,p)
    if p.effect == 'full_guard' then
        ctx:restore(ctx.target,1000000)
        ctx:status(ctx.target,'guard')
        return
    end
    ctx:restore(ctx.target,p.value)
    if p.effect == 'draw' then ctx:draw(p.count) end
end}
