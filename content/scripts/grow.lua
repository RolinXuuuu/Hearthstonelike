return {resolve = function(ctx,p)
    if p.value > 0 then ctx:modify_attack(ctx.source,p.value) end
end}
