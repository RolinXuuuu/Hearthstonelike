return {resolve = function(ctx,p)
    if p.effect == 'lord' then
        ctx:mechanic(); ctx:armor(5); ctx:equip(9305)
    elseif p.effect == 'muster' then
        for i=1,3 do ctx:summon(9001) end
        ctx:equip(1000383)
    elseif p.effect == 'equip' then ctx:equip(p.value)
    elseif p.effect == 'hammer_guard' then
        for _,id in ipairs(ctx:sample(ctx:friendly_units(),1)) do
            ctx:status(id,'guard'); ctx:status(id,'shield')
        end
    elseif p.effect == 'combo_dagger' then ctx:damage(ctx.target,ctx:combo() and 2 or 1)
    elseif p.effect == 'infernal' then ctx:summon(9308)
    else ctx:mechanic() end
end}
