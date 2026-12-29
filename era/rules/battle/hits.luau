--!strict
-- Attachments filter active melee hits on living targets or incoming attacks.
-- Self means the bearer. For a defender, target means the other participant.
local G = require("../api/game")
local chance = require("./chance")

local function stagger(percent: number): G.Plan<nil, G.Contact>?
    local stun: G.Step<nil, G.Contact> = {effects = {{op = "apply", to = "target", id = "stunned"}}}
    return chance(percent, stun, nil)
end

local function boar(h: G.Hit): G.Plan<nil, G.Contact>?
    if h.targetHP == 0 then return nil end
    return stagger(h.sourceHP * 100 // h.targetHP)
end

local function club(h: G.Hit): G.Plan<nil, G.Contact>?
    if h.targetHP == 0 then return nil end
    return stagger(7)
end

local function brace(h: G.Hit): G.Step<nil, G.Contact>?
    if h.targetHP == 0 then return nil end
    return {effects = {{op = "apply", to = "self", id = "braced"}}}
end

local function feed(h: G.Hit): G.Step<nil, G.Contact>?
    if h.sourceHP == 0 or h.targetHP > 0 or h.lostHP == 0 then return nil end
    return {effects = {{op = "recover", hp = h.lostHP}}}
end

local function drain(h: G.Hit): G.Step<nil, G.Contact>?
    if h.sourceHP == 0 or h.lostHP < 100 then return nil end
    return {effects = {{op = "recover", hp = h.lostHP // 100}}}
end

local function rule(fn: G.PlanFn<G.Hit, nil, G.Contact>): G.Rule
    return {initial = nil, hit = fn}
end
return table.freeze({
    boar = rule(boar), club = rule(club), dwarf = rule(brace), zombie = rule(feed), cowl = rule(drain),
})
