return {resolve = function(ctx,p)
    if p.effect == 'brawl' then ctx:brawl()
    elseif p.effect == 'cull' then ctx:cull(p.value)
    elseif p.effect == 'all_units' then ctx:destroy_units(0)
    elseif p.effect == 'wipe' then ctx:destroy_units(ctx.source); ctx:discard_all()
    elseif p.effect == 'cost' then
        local count = #ctx:all_units()-1
        ctx:destroy_units(ctx.source)
        for i=1,count do ctx:discard() end
    else ctx:invalid_effect() end
end}
