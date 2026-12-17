return {resolve = function(ctx,p)
    local e = p.effect
    local function buff(id,n)
        ctx:modify_attack(id,n); ctx:modify_life(id,n)
    end
    if e == 'holy_wrath' and ctx.step==0 then ctx:draw(1); ctx:resume(1)
    elseif e == 'companions' then
        for _,id in ipairs(ctx:outputs('summon')) do ctx:summon(id) end
    elseif e == 'companion' then ctx:summon(ctx:sample(ctx:outputs('summon'),1)[1])
    elseif e == 'invent' then ctx:summon(ctx:sample(ctx:outputs('summon'),1)[1])
    elseif e == 'invent_buff' or e == 'invent_chicken' then
        for _,id in ipairs(ctx:sample(ctx:all_units(),1)) do
            if e == 'invent_buff' then buff(id,1) else ctx:transform(id,ctx:outputs('transform')[1]) end
        end
    elseif e == 'invent_heal' then
        local ids=ctx:all_units(); ids[#ids+1]=ctx.self; ids[#ids+1]=ctx.foe
        ctx:restore(ctx:sample(ids,1)[1],6)
    elseif e == 'invent_draw' then
        if ctx:sample({1,2},1)[1]==1 then ctx:draw(3) else ctx:foe_draw(3) end
        ctx:destroy(ctx.source)
    elseif e == 'dreams' then
        for _,id in ipairs(ctx:outputs('gain')) do ctx:add_card(id) end
    elseif e == 'dream_pair' then
        for _,id in ipairs(ctx:sample(ctx:outputs('gain'),2)) do ctx:add_card(id) end
    elseif e == 'nightmare' then buff(ctx.target,4); ctx:status(ctx.target,'doom')
    elseif e == 'awakening' then
        ctx:hit(ctx.self,5); ctx:hit(ctx.foe,5)
        for _,id in ipairs(ctx:all_units()) do
            local ability=ctx:ability(id)
            if ability~='dream_pair' and ability~='dreams' then ctx:hit(id,5) end
        end
    elseif e == 'banana' then buff(ctx.target,1)
    elseif e == 'fire_chain' then ctx:damage(ctx.target,p.value); ctx:add_card(ctx:outputs('gain')[1])
    elseif e == 'chord_summon' then
        local n=ctx:sample({3,4,5},1)[1]
        for i=1,n do ctx:summon(ctx:outputs('summon')[1]) end
    elseif e == 'chord_random' then ctx:summon(ctx:sample(ctx:outputs('summon'),1)[1])
    else ctx:mechanic() end
end}
