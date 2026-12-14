-- 保存第一次选择的类型，第二次选择只需恢复纯数据。
return {resolve = function(ctx,p)
    if ctx.step == 0 then ctx:choose_option(1, '攻击 +'..p.value, '生命 +'..p.value)
    elseif ctx.step == 1 then ctx:choose_target(2, ctx.answer)
    elseif ctx.carry == 1 then ctx:modify_attack(ctx.answer, p.value)
    else ctx:modify_life(ctx.answer, p.value) end
end}
