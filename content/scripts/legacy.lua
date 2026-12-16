return {resolve = function(ctx,p)
    if p.effect == 'grain' then ctx:corpse(4)
    elseif p.effect == 'portal' and p.value == 4 then ctx:armor(4)
    elseif p.effect == 'silver_portal' then ctx:modify_attack(ctx.target,2); ctx:modify_life(ctx.target,2)
    elseif p.effect == 'random_demon' then
        if ctx.step == 0 then ctx:damage(ctx.target,3); ctx:resume(1); return end
        if ctx:stat(ctx.target,'life') > 0 then return end
    end
    ctx:mechanic()
end}
