return {resolve = function(ctx,p)
    if p.effect == 'nourish' and ctx.step == 1 then
        if ctx.answer ~= 2 then ctx:growth(2); ctx:mana(2) end
        if ctx.answer ~= 1 then ctx:draw(3) end
    else ctx:mechanic() end
end}
