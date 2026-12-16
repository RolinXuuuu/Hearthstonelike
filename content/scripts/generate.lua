return {resolve = function(ctx,p)
    if p.effect == 'supply' then
        ctx:pile('generate','warrior_unit')
        ctx:pile('generate','warrior_spell')
        ctx:pile('generate','warrior_weapon')
    else ctx:pile('generate',p.effect,p.count) end
end}
