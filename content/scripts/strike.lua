return {resolve = function(ctx,p)
    local kind, n = p.effect, p.value
    local target = ctx.target
    if kind == 'foe' then target = ctx.foe
    elseif kind == 'self' then target = ctx.self
    elseif kind == 'combo' and ctx:combo() then n = 4
    elseif kind == 'beast' and ctx:has_beast() then n = 5 end
    ctx:damage(target,n)
    if kind == 'armor' then ctx:armor(3)
    elseif kind == 'freeze' then ctx:status(target,'freeze')
    elseif kind == 'discard' then ctx:discard()
    elseif kind == 'heal' then ctx:heal(2)
    elseif kind == 'draw' or (kind == 'empty' and ctx:hand_size() == 0) then ctx:draw(1) end
end}
