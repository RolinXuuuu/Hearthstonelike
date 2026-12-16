return {resolve = function(ctx,p)
    local pool = ctx:enemy_units()
    if p.effect == 'control' and #pool < p.value then return end
    local eligible,best = {},-1
    for _,id in ipairs(pool) do
        local atk = ctx:stat(id,'power')
        if p.effect == 'highest' and atk > best then best = atk; eligible = {} end
        if (p.effect ~= 'highest' or atk == best) and (p.effect ~= 'small' or atk <= p.value) then
            eligible[#eligible+1] = id
        end
    end
    local target = ctx:sample(eligible,1)[1]
    if not target then return end
    if p.effect == 'control' then ctx:steal(target)
    elseif p.effect == 'return' then ctx:bounce(target,0)
    else ctx:destroy(target) end
end}
