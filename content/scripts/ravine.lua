return {resolve = function(ctx,p)
    ctx:damage(ctx.target,1)
    ctx:modify_attack(ctx.target,p.value)
end}
