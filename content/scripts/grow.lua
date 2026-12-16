return {resolve = function(ctx,p)
    if p.value > 0 then ctx:modify_attack(ctx.source,p.value) end
    if p.count > 1 then ctx:modify_life(ctx.source,p.count-1) end
end}
