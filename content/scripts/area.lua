return {resolve = function(ctx,p)
    if p.effect == 'nova' then
        ctx:wave(p.value)
        ctx:heal(2)
        for _,id in ipairs(ctx:friendly_units()) do ctx:restore(id,2) end
    elseif p.effect == 'winter' then
        ctx:area('enemies',p.value)
        ctx:draw(1)
    else ctx:area(p.effect,p.value) end
end}
