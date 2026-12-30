--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local Names = require("./landmark_sites")
local words = require("../api/text").living_skull
local Artifacts = require("../heroes/artifact_kinds")

local item, goods = C.item, C.resource
local directionsCost, viewCost = 2, 1000
local fees = {goods.mercury, goods.sulfur, goods.crystal, goods.gems}

-- The week of the last free vision at each skull, from 1.
local vision = State.object("living_skull.week")
-- Every player has a daily allowance of searches at each skull.
local days: {State.Saved<W.Object>} = {}
local searches: {State.Saved<W.Object>} = {}
for color = 0, 7 do
    days[color + 1] = State.object("living_skull.day" .. tostring(color))
    searches[color + 1] = State.object("living_skull.searches" .. tostring(color))
end

type Kind = "artifact" | "scroll" | "box"
-- The artifact or the spell of the scroll, none for a box.
type Find = {place: W.Object, kind: Kind, id: C.Id}
local objects: {[Kind]: C.Object} = {
    artifact = C.object.artifact, scroll = C.object.spellScroll, box = C.object.blackBox
}

-- What lies in the open, level by level. The wanted id limits the search.
local function find(kind: Kind, wanted: C.Id?): {Find}
    local finds: {Find} = {}
    for _, place in ipairs(W.game:objects(objects[kind])) do
        -- A hero on top of it hides a thing from the skull.
        if place.kind ~= objects[kind] then continue end
        local id: C.Id = if kind == "artifact" then place.subtype
            elseif kind == "scroll" then place.spell else C.id.none
        if kind == "artifact" and not W.game:artifact(id) then continue end
        if kind == "scroll" and id < 0 then continue end
        if not wanted or wanted == id then table.insert(finds, {place = place, kind = kind, id = id}) end
    end
    return finds
end

local function name(kind: Kind, id: C.Id): string
    if kind == "box" then return words.box() end
    if kind == "scroll" then return words.scroll({spell = G.name("spell", id)}) end
    return G.name("artifact", id)
end

local function show(owner: W.Player, target: Find)
    local place = target.place
    local square = place.square
    if not square then return end
    owner:reveal(square, G.measure("power", 0, {low = 1, high = 32767}))
    W.ui:look(square, 2000)
end

local function deliver(hero: W.Hero, owner: W.Player, target: Find)
    local fee = 0
    if target.kind == "scroll" then
        fee = 6
    elseif target.kind == "artifact" then
        local one = W.game:artifact(target.id)
        if one and not Artifacts.special(target.id) and not one.banned and not one.disabled
            and one.quality >= C.quality.treasure and one.quality <= C.quality.major then
            fee = 3 * 2 ^ one.quality
        end
    end
    if fee == 0 or (not G.enabled("mithril") and owner:resource(goods.mithril) == 0) then return end
    local title = name(target.kind, target.id)
    if not W.ui:ask(words.deliver({item = title, mithril = fee})) then return end
    if owner:resource(goods.mithril) < fee then
        W.ui:message(words.deliveryCost())
        return
    end
    -- The payment waits where the treasure lay.
    local place = target.place
    if not place:fits(C.object.resource, goods.mithril) then return end
    if not (if target.kind == "scroll" then hero:giveScroll(target.id) else hero:equip(target.id)) then
        W.ui:message(words.packFull())
        return
    end
    place:replace(C.object.resource, goods.mithril)
    place.amount = fee
    owner:take(goods.mithril, fee)
    W.ui:refresh()
    W.ui:message(words.delivered({item = title}))
    local square = hero.square
    if square then W.ui:look(square, 0) end
end

local function choose(title: string, rows: {{id: number, text: string}}): number?
    local list: {string} = {}
    for _, row in ipairs(rows) do table.insert(list, row.text) end
    local index = W.ui:pick(title, list)
    return if index then rows[index].id else nil
end

local function catalog(kind: Kind): {{id: number, text: string}}
    local rows: {{id: number, text: string}} = {}
    if kind == "artifact" then
        for id: C.Item = 0, item.gateKey do
            local one = W.game:artifact(id)
            if one and not one.banned and not one.disabled and id ~= item.spellScroll and id ~= item.artifactLock
                and id ~= item.highlightedSlot then
                table.insert(rows, {id = id, text = name(kind, id)})
            end
        end
    else
        for id: C.Spell = 0, C.spell.lastCombatSpell do
            table.insert(rows, {id = id, text = name(kind, id)})
        end
    end
    table.sort(rows, function(a: {id: number, text: string}, b: {id: number, text: string}): boolean
        return a.text < b.text
    end)
    return rows
end

local function bearing(from: W.Object, to: W.Object): string
    local dx, dy = to.x - from.x, to.y - from.y
    if dx == 0 and dy == 0 then return if to.z ~= C.layer.surface then words.below() else words.above() end
    local lines: {string} = {}
    if dx ~= 0 then
        table.insert(lines, if dx < 0 then words.west({tiles = -dx}) else words.east({tiles = dx}))
    end
    if dy ~= 0 then
        table.insert(lines, if dy < 0 then words.north({tiles = -dy}) else words.south({tiles = dy}))
    end
    return table.concat(lines, " ")
end

local function sell(hero: W.Hero, skull: W.Object, owner: W.Player, target: Find, fee: C.Resource)
    local ui = W.ui
    local title = name(target.kind, target.id)
    local terms = {amount = directionsCost, item = title, resource = Names.goods[fee + 1]}
    if not ui:ask(if target.place.z ~= C.layer.surface then words.underground(terms)
        else words.surface(terms)) then return end
    if not owner:take(fee, directionsCost) then
        ui:message(words.directionsCost())
        return
    end
    ui:message(words.location({direction = bearing(skull, target.place), item = title}))
    if not ui:ask(words.reveal({gold = viewCost, item = title})) then return end
    if not owner:take(goods.gold, viewCost) then
        ui:message(words.mapCost({gold = viewCost}))
        return
    end
    show(owner, target)
    deliver(hero, owner, target)
end

-- What a hero has the skull look for.
export type Search = number
local search = table.freeze({artifact = 1, scroll = 2, box = 3})

local function visit(hero: W.Hero, skull: W.Object, owner: W.Player): boolean
    if not owner.human then return false end
    local ui, today = W.ui, W.game.day
    local notice = ""
    if vision:get(skull) ~= Site.week() then
        local finds = find("artifact")
        if #finds > 0 then
            local target = finds[1 + G.roll(0, #finds - 1)]
            vision:set(skull, Site.week())
            show(owner, target)
            ui:message(words.vision({item = name(target.kind, target.id)}))
            deliver(hero, owner, target)
            return true
        end
        notice = words.noArtifact() .. "\n"
    end

    local day, count = days[owner.color + 1], searches[owner.color + 1]
    local used = if day:get(skull) == today then count:get(skull) else 0
    local limit = G.measure("limit", 0, {low = 1})
    if used >= limit then return Site.refuse(words.noSearches()) end
    local price = G.measure("cost", 0)
    if owner:resource(goods.gold) < price then return Site.refuse(words.cost({gold = price})) end
    local row: Search? = ui:pick(notice .. words.search({gold = price, remaining = limit - used}),
        {words.artifact(), words.spellScroll(), words.box()})
    if not row then return true end
    local kind: Kind = if row == search.artifact then "artifact" elseif row == search.scroll then "scroll" else "box"
    local wanted: C.Id? = nil
    if kind ~= "box" then
        wanted = choose(words.whatToFind(), catalog(kind))
        if not wanted then return true end
    end
    if not ui:ask(words.confirm({gold = price, item = name(kind, wanted or C.id.none)})) then return true end
    -- A miss also uses one search. The price for directions is drawn now.
    if not owner:take(goods.gold, price) then return true end
    day:set(skull, today)
    count:set(skull, used + 1)
    local fee = fees[1 + G.roll(0, #fees - 1)]
    local finds = find(kind, wanted)
    if #finds == 0 then
        ui:message(words.noTreasure())
    else
        sell(hero, skull, owner, finds[1], fee)
    end
    return true
end

return Site.define("living_skull", {{
    subtype = C.landmark.skull, name = words.name, visit = visit,
    hint = function(): string return words.hint() end,
    spent = function(_: W.Hero, skull: W.Object): string?
        return if vision:get(skull) ~= Site.week() then words.freeVision() else nil
    end,
}})
