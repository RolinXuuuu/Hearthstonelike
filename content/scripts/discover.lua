return {resolve = function(ctx)
    if ctx.step == 0 then ctx:choose_card(1)
    else ctx:add_card(ctx.answer) end
end}
