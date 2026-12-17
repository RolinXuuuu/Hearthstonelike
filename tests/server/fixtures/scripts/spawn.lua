return {resolve = function(ctx,p)
    for i = 1,p.count do ctx:summon(ctx:outputs('summon')[1]) end
end}
