return {resolve = function(ctx,p)
    if ctx.target == 0 then return end
    local life = ctx:stat(ctx.target,'life')
    ctx:destroy(ctx.target)
    if p.effect == 'heal' then ctx:heal(p.value)
    elseif p.effect == 'recoil' then ctx:damage(ctx.self,p.value)
    elseif p.effect == 'grow' then ctx:modify_attack(ctx.source,p.value); ctx:modify_life(ctx.source,p.value)
    elseif p.effect == 'absorb' then ctx:modify_life(ctx.source,life)
    elseif p.effect == 'price' then ctx:damage(ctx.self,life)
    else ctx:invalid_effect() end
end}
