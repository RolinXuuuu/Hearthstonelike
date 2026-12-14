return {resolve = function(ctx,p)
    if ctx.step == 0 then ctx:choose_option(1, '抽一张牌', '恢复 '..p.value..' 点生命')
    elseif ctx.answer == 1 then ctx:draw(1)
    else ctx:heal(p.value) end
end}
