return {resolve = function(ctx,p)
    local id,kind,n = ctx.target,p.effect,p.value
    if kind == 'self_temp' then ctx:temporary(ctx.source,n)
    elseif kind == 'roar' or kind == 'bloodlust' then
        if kind == 'roar' then ctx:hero_attack(n) end
        for _,ally in ipairs(ctx:friendly_units()) do ctx:temporary(ally,n) end
    elseif kind == 'hide' then
        for _,ally in ipairs(ctx:friendly_units()) do ctx:status(ally,'conceal') end
    elseif kind == 'grove' then
        local token = ctx:outputs('legacy')[1]
        for _,ally in ipairs(ctx:friendly_units()) do ctx:legacy(ally,token) end
    elseif kind == 'last_stand' or kind == 'expose' then ctx:status(ctx.self,kind); ctx:draw(1)
    elseif id == 0 then return
    elseif kind == 'temporary' then
        if id == ctx.self then ctx:hero_attack(n) else ctx:temporary(id,n) end
    elseif kind == 'sacrifice' then
        ctx:modify_attack(id,n); ctx:modify_life(id,n); ctx:status(id,'ephemeral')
    elseif kind == 'immune' then ctx:temporary(id,n); ctx:status(id,'immune')
    elseif kind == 'doom' or kind == 'conceal' or kind == 'borrow' then ctx:status(id,kind)
    elseif kind == 'mount' then
        ctx:modify_attack(id,2); ctx:modify_life(id,6); ctx:status(id,'guard'); ctx:legacy(id,ctx:outputs('legacy')[1])
    elseif kind == 'reincarnate' then ctx:legacy(id,0)
    else ctx:invalid_effect() end
end}
