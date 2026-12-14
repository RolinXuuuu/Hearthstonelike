return {resolve = function(ctx,p)
    for i = 1,p.count do ctx:summon(p.value) end
end}
