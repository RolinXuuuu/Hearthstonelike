return {resolve = function(ctx)
    for _,id in ipairs(ctx:friendly_units()) do ctx:restore(id, 1) end
end}
