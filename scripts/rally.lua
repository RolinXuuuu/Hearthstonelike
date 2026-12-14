return {resolve = function(ctx, p)
    for _, id in ipairs(ctx:friendly_units()) do
        if id ~= ctx.source then ctx:modify_attack(id, p.value) end
    end
end}
