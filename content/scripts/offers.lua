return {resolve = function(ctx,p)
    local e = p.effect
    if e == 'frost_strike' or e == 'orb' then
        if ctx.step == 0 then
            ctx:damage(ctx.target,p.value); ctx:resume(1); return
        elseif e == 'frost_strike' and ctx:prototype(ctx.target) ~= 0 then return end
    elseif e == 'freeze_offer' and ctx.step == 0 then ctx:status(ctx.target,'freeze')
    elseif e == 'blood_offer' and ctx.step == 0 and not ctx:spend(1) then return
    elseif e == 'dragon_offer' and ctx.step == 0 and ctx:resource('hand_dragon') == 0 then return end
    ctx:mechanic()
end}
