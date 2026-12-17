return {resolve = function(ctx,p)
    local kind = p.effect
    if ctx.step == 0 then
        if kind == 'trees' then ctx:choose_option(1,'其他随从 +2/+2','召唤两名守卫树人')
        elseif kind == 'panther' then ctx:choose_option(1,'所有随从 +1/+1','召唤一只猎豹')
        elseif kind == 'otters' then ctx:choose_option(1,'召唤一只虎鲸','召唤六只海獭')
        elseif kind == 'wrath' then ctx:choose_option(1,'造成3点伤害','造成1点伤害并抽牌')
        elseif kind == 'mark' then ctx:choose_option(1,'攻击力 +4','生命值 +4，嘲讽')
        else ctx:invalid_effect() end
    elseif kind == 'wrath' then
        ctx:damage(ctx.target,ctx.answer == 1 and 3 or 1)
        if ctx.answer == 2 then ctx:draw(1) end
    elseif kind == 'mark' then
        if ctx.answer == 1 then ctx:modify_attack(ctx.target,4)
        else ctx:modify_life(ctx.target,4); ctx:status(ctx.target,'guard') end
    elseif kind == 'otters' then
        local options = ctx:outputs('summon')
        if ctx.answer == 1 then ctx:summon(options[1])
        else for i=1,p.count do ctx:summon(options[2]) end end
    elseif ctx.answer == 1 then
        for _,id in ipairs(ctx:friendly_units()) do
            if id ~= ctx.source then ctx:modify_attack(id,p.count); ctx:modify_life(id,p.count) end
        end
    else
        local token = ctx:outputs('summon')[1]
        for i=1,p.count do ctx:summon(token) end
    end
end}
