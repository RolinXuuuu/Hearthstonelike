return {resolve = function(ctx,p)
    local kind = p.effect
    if kind == 'copy' or kind == 'mill' or kind == 'clone' or kind == 'pull' or kind == 'remove' then
        ctx:pile(kind,kind == 'clone' and 'unit' or 'any',p.count)
    elseif kind == 'balance' then ctx:destroy(ctx.target); ctx:foe_draw(p.count)
    elseif kind == 'both' then ctx:draw(p.count); ctx:foe_draw(p.count)
    elseif kind == 'injured' then
        local count = ctx:stat(ctx.self,'missing') > 0 and 1 or 0
        for _,id in ipairs(ctx:friendly_units()) do if ctx:stat(id,'missing') > 0 then count = count+1 end end
        ctx:draw(count)
    elseif kind == 'equalize' then
        local count = ctx:resource('foe_hand')-ctx:hand_size()
        if count > 0 then ctx:draw(count) end
    elseif kind == 'discount' then ctx:draw_discount(p.value)
    elseif kind == 'discard' then for i=1,p.count do ctx:discard() end
    elseif kind == 'buff' then ctx:hand_buff(p.value)
    elseif kind == 'guard_buff' then ctx:guard_buff(p.value)
    elseif kind == 'recruit' then ctx:armor(p.value); ctx:pile('recruit','small')
    elseif kind == 'reforge' then ctx:pile('reforge','weapon')
    elseif kind == 'curator' then
        ctx:pile('tutor','race:BEAST'); ctx:pile('tutor','race:DRAGON'); ctx:pile('tutor','race:MURLOC')
    elseif kind == 'dragon' then
        if ctx:resource('hand_dragon') > 0 then ctx:area('all_units',p.value) end
    elseif kind == 'fill_spells' then
        local count = 10-ctx:hand_size()
        if count > 0 then ctx:pile('tutor','spell',count) end
    elseif kind == 'add' or kind == 'fill_hand' then
        local card = ctx:outputs('gain')[1]
        for i=1,kind == 'add' and 1 or 10-ctx:hand_size() do ctx:add_card(card) end
    elseif kind == 'unspent' then if ctx:resource('mana') > 0 then ctx:draw(1) end
    elseif kind == 'shadow' then
        if ctx:resource('hand_shadow') > 0 then ctx:modify_attack(ctx.source,1); ctx:modify_life(ctx.source,1) end
    else ctx:invalid_effect() end
end}
