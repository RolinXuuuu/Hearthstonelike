return {resolve = function(ctx,p)
    local id,kind = ctx.target,p.effect
    if id == 0 then return end
    if kind == 'attack' then ctx:set_attack(id,p.value)
    elseif kind == 'health' then ctx:set_health(id,p.value)
    elseif kind == 'inner' then ctx:set_attack(id,ctx:stat(id,'life'))
    elseif kind == 'double_life' then ctx:modify_life(id,ctx:stat(id,'life'))
    elseif kind == 'double_attack' then ctx:modify_attack(id,ctx:stat(id,'power'))
    elseif kind == 'swap' then ctx:swap(id)
    elseif kind == 'charge' then ctx:modify_attack(id,p.value); ctx:status(id,'charge')
    else ctx:invalid_effect() end
end}
