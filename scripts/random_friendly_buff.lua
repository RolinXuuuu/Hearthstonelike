return {resolve = function(ctx, p)
    for _, id in ipairs(ctx:sample(ctx:friendly_units(), p.count)) do
        ctx:modify_attack(id, p.value)
    end
end}
