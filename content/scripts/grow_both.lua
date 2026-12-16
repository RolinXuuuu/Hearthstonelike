return {resolve = function(ctx,p)
    ctx:modify_attack(ctx.source,p.value)
    ctx:modify_life(ctx.source,p.count)
end}
