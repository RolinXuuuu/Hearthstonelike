return {resolve = function(ctx,p)
    ctx:transform(ctx.target, ctx:outputs('transform')[1])
    ctx:draw(1)
end}
