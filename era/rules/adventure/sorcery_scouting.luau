--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local Site = require("./site_codes")
local Abyss = require("../scenario/abyss")

local picture = C.picture
local function show(p: E.Picture, kind: number, id: number)
    p.kind = kind
    p.id = id
end

local function extra(resource: number, level: number, mastery: number): number
    if mastery < 2 then return 0 end
    return G.measure("reward", 0, {
        rank = mastery, level = level, resource = resource, quantity = 1, high = 32767,
    })
end

-- A player can turn the line about the find off.
local muted = State.player("messages.sorcery")

-- Sorcery finds more in chests and piles.
local function enrich(e: E.Taking, _: E.TakingResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not place or not owner then return end
    local rank = hero:skill(C.skill.sorcery)
    if rank < 2 then return end
    if place.site == C.object.treasureChest and place.variant == 0 and place.artifact < 0 then
        place.amount = math.min(7500, place.amount + 500 * (rank - 1))
    elseif place.site == C.object.resource then
        local id = place.resource
        local more = extra(id, hero.level, rank) * (if id == C.resource.gold then 100 else 1)
        if more <= 0 then return end
        place.amount += more
        if e.human and not muted:on(owner) then
            W.ui:message(T.treasure_sense.bonus({amount = more, resource = W.game:resourceName(id) or ""}),
                {id, place.amount})
        end
    end
end

local reveal: {[number]: boolean} = {
    [Site.shrine1] = true, [Site.shrine2] = true, [Site.shrine3] = true,
    [Site.witchHut] = true, [Site.treeOfKnowledge] = true, [Site.bank] = true,
    [Site.sepulcher] = true, [Site.dragonCity] = true, [Site.derelictShip] = true,
    [Site.shipwreck] = true, [Site.university] = true,
}
local remote: {[number]: boolean} = {
    [Site.trainingGrounds] = true, [Site.powerSchool] = true, [Site.gardenOfRevelation] = true,
    [Site.mysticalGarden] = true, [Site.waterWheel] = true, [Site.windmill] = true, [Site.warehouse] = true,
}
local treasure: {[number]: boolean} = {
    [Site.resource] = true, [Site.campfire] = true, [Site.artifact] = true, [Site.scroll] = true,
    [Site.scholar] = true, [Site.pyramid] = true, [Site.survivor] = true, [Site.seaChest] = true,
    [Site.wagon] = true, [Site.corpse] = true, [Site.leanTo] = true, [Site.warriorTomb] = true,
}

local function visit(e: E.AdventureLook, r: E.AdventureLookResult)
    local amount, name = e.amount, e.name
    local place = W.game:square(e.x, e.y, e.z)
    if e.object == Site.warehouse and place and place.object then name = Abyss.title(place.object) end
    if e.object == Site.mysticalGarden and e.item ~= C.resource.mithril and e.available then
        amount = if e.item == C.resource.gold then 500 else 5
    end
    r.seen = e.object == Site.mysticalGarden and amount <= 0 and e.human
    local mine = e.owner == e.player or e.object == Site.trainingGrounds or e.object == Site.powerSchool
        or e.object == Site.gardenOfRevelation
    if amount <= 0 and (not e.flagged or mine) then return end
    if e.skills[C.skill.sorcery] >= 3 then
        r.action = "visit"
        if e.flagged then r.radius = 3 end
        if not e.human then
            r.movement = 1
            return
        end
        r.prompt = T.treasure_sense.visit({site = name})
    else
        if not e.human then return end
        r.action = "inspect"
        r.prompt = name
    end
    if amount > 0 then show(r.pictures[0], e.item, amount) end
end

local function prize(e: E.AdventureLook, r: E.AdventureLookResult, message: string): string
    local text = T.treasure_sense
    local icon = r.pictures[0]
    if e.award == "primary" then
        show(icon, picture.attack + e.item, 1)
    elseif e.award == "skill" then
        show(icon, picture.skill, 3 * e.item + 3 + (if e.rank < 3 then e.rank else 0))
    elseif e.award == "spell" then
        show(icon, picture.spell, e.item)
        if e.label ~= "" then
            message ..= "\n" .. (if e.known then text.knownSpell({spell = e.label}) else e.label)
        end
    elseif e.award == "resource" then
        local pile = e.object == Site.resource
        local scale = if pile and e.item == C.resource.gold then 100 else 1
        local bonus = if pile then extra(e.item, e.level, e.skills[C.skill.sorcery]) else 0
        local amount = if e.object == Site.seaChest then 1500 else e.amount * scale
        show(icon, e.item, math.min(2147483647, amount))
        if bonus > 0 then message ..= "\n" .. text.extra({amount = bonus * scale}) end
        if e.object == Site.campfire then show(r.pictures[1], C.resource.gold, e.amount * 100) end
    elseif e.award == "artifact" then
        show(icon, picture.artifact, e.item)
        if e.text ~= "" then message ..= "\n" .. e.text end
        if e.object == Site.seaChest then show(r.pictures[1], C.resource.gold, 1000) end
    else
        message = text.emptySite({site = message})
    end
    return message
end

local function inspect(e: E.AdventureLook, r: E.AdventureLookResult)
    if not e.visible or not e.sameLevel then return end
    local rank = e.skills[C.skill.sorcery]
    if rank <= 0 then return end
    local reach = G.measure("limit", 0, {rank = rank, level = e.level, high = 1000})
    if e.distanceSquared >= reach * reach then return end
    if e.canReveal and reveal[e.object] then
        r.action = "reveal"
        return
    elseif e.canVisit and remote[e.object] then
        visit(e, r)
        return
    end
    if not e.human then return end

    local text = T.treasure_sense
    local message = if e.name ~= "" then e.name else text.report()
    if e.object == Site.sign or e.object == Site.oceanBottle then
        message = if e.text ~= "" then e.text else text.blank()
    elseif e.object == Site.flotsam then
        if e.amount == 1 then
            show(r.pictures[0], C.resource.wood, 5)
        elseif e.amount == 2 or e.amount == 3 then
            show(r.pictures[0], C.resource.wood, 5 * (e.amount - 1))
            show(r.pictures[1], C.resource.gold, 100 * (e.amount - 1))
        else
            message = text.emptySite({site = message})
        end
    elseif e.object == Site.chest then
        if e.award == "artifact" then
            show(r.pictures[0], picture.artifact, e.item)
        elseif e.award == "resource" and e.amount > 500 then
            show(r.pictures[0], C.resource.gold, e.amount)
            show(r.pictures[1], picture.experience, e.amount - 500)
        else
            return
        end
    elseif treasure[e.object] then
        if e.object == Site.pyramid and e.subtype ~= 0 then return end
        message = prize(e, r, message)
    else
        return
    end
    local defenders = ""
    for i = 0, #e.guards - 1 do
        local stack = e.guards[i]
        if stack.count > 0 then
            defenders ..= text.guard({count = stack.count, troops = stack.name}) .. "\n"
        end
    end
    if defenders ~= "" then message ..= "\n\n" .. e.guarded .. "\n" .. defenders end
    r.prompt = message
    r.action = "inspect"
end

return table.freeze({ inspect = inspect, enrich = enrich })
