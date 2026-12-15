return {resolve = function(ctx,p)
    ctx:draw(p.value + (ctx:outcast() and 1 or 0))
end}
