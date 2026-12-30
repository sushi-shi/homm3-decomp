--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Preferences = require("./preferences")

local words = T.known_sites
local ui, kinds = W.ui, C.object
local guarded: {[C.Object]: boolean} = {
    [kinds.creatureBank] = true, [kinds.dragonCity] = true, [kinds.derelictShip] = true,
    [kinds.sepulcher] = true, [kinds.shipwreck] = true,
}

-- What a team has seen at a site. Creatures and artifacts count from 1, so
-- that a place nobody has seen stays zero.
type Notes = {
    day: State.Saved<W.Object, C.Saved>, item: {State.Saved<W.Object, C.Saved>}, count: {State.Saved<W.Object>},
}
local function notes(team: number): Notes
    local item: {State.Saved<W.Object, C.Saved>}, count: {State.Saved<W.Object>} = {}, {}
    for slot = 1, 7 do
        item[slot] = State.object("known_sites.item" .. team .. ".s" .. slot)
        count[slot] = State.object("known_sites.count" .. team .. ".s" .. slot)
    end
    return {day = State.object("known_sites.day" .. team), item = item, count = count}
end

local function write(site: W.Object, player: W.Player, items: {number}, counts: {number}?)
    local book = notes(player.team)
    for slot = 1, 7 do
        book.item[slot]:set(site, (items[slot] or -1) + 1)
        book.count[slot]:set(site, if counts then counts[slot] or 0 else 0)
    end
    book.day:set(site, W.game.day)
end

local function look(hero: W.Hero?, site: W.Object?)
    local player = if hero then hero.owner else nil
    if not player or not site then return end
    local kind = site.site
    if kind == kinds.blackMarket then
        local wares: {C.Item} = {}
        for slot = 0, 6 do table.insert(wares, site:ware(slot)) end
        write(site, player, wares)
    elseif kind == kinds.refugeeCamp then
        write(site, player, {site:unit(0)}, {site:recruits(0)})
    elseif guarded[kind] then
        local units: {C.Creature}, counts: {number} = {}, {}
        local army = site.guards
        for _, troop in ipairs(if army then army.troops else {}) do
            table.insert(units, troop.creature)
            table.insert(counts, troop.count)
        end
        write(site, player, units, counts)
    end
end

-- The guards show themselves before the fight, even if the hero never returns.
local function approach(e: E.Visiting, _: E.VisitingResult)
    if e.object and guarded[e.object.site] then look(e.hero, e.object) end
end

local function leave(e: E.Visited, _: E.VisitedResult)
    look(e.hero, e.object)
end

local function describe(e: E.Looking, r: E.LookingResult)
    local site, player = e.object, e.player
    if e.popup or not site or not player or site.site ~= kinds.blackMarket then return end
    local book = notes(player.team)
    if book.day:get(site) == 0 then return end
    local count = 0
    for slot = 1, 7 do
        if book.item[slot]:get(site) > 0 then count += 1 end
    end
    r.text ..= (if e.label then "\n" else " ") .. (if count == 1 then words.oneArtifact() else words.stock({count = count}))
end

-- The windows of gem_blmr.txt.
export type Dialog = number
local dialog = table.freeze({blackMarket = 510})
-- The items of that window. The first five are those of the first artifact, and
-- the other six artifacts follow in the same way.
export type Part = number
local part = table.freeze({artifact = 1, goods = 2, wood = 3, gems = 4, gold = 5, heading = 36, lastSeen = 37})

-- The window that Game Enhancement Mod draws for a market. Each artifact has
-- five items: the picture, that of the goods and three prices.
local function market(site: W.Object, book: Notes)
    local seen = words.lastSeen({day = book.day:get(site)})
    local window = ui:layout("gem_blmr.txt", dialog.blackMarket, false)
    if not window then
        local wares: {number} = {}
        for slot = 1, 7 do
            local id = book.item[slot]:get(site) - 1
            if id >= 0 then
                table.insert(wares, C.picture.artifact)
                table.insert(wares, id)
            end
        end
        ui:popup("{" .. words.market() .. "}\n\n" .. seen, wares)
        return
    end
    local function text(number: Part, line: string)
        local item = window:part(number)
        if item then item.text = line end
    end
    text(part.heading, words.market())
    text(part.lastSeen, seen)
    for slot = 1, 7 do
        local first = 5 * slot - 4
        local artifact = W.game:artifact(book.item[slot]:get(site) - 1)
        local picture = window:part(first)
        if artifact and picture then
            picture.frame = artifact.id
            for i, resource in ipairs({C.resource.wood, C.resource.gems, C.resource.gold}) do
                text(first + 1 + i, tostring(artifact:offer(resource)))
            end
        elseif picture then
            picture.visible = false
        end
    end
    window:peek()
    window:close()
end

local function guards(site: W.Object, book: Notes): boolean
    local total: {[C.Creature]: number}, order: {C.Creature} = {}, {}
    for slot = 1, 7 do
        local unit, count = book.item[slot]:get(site) - 1, book.count[slot]:get(site)
        if unit < 0 or count <= 0 then continue end
        if not total[unit] then table.insert(order, unit) end
        total[unit] = (total[unit] or 0) + count
    end
    if #order == 0 then return false end
    local pictures: {number}, captions: {string} = {}, {}
    for _, unit in ipairs(order) do
        local creature = W.game:creature(unit)
        table.insert(pictures, C.picture.monster)
        table.insert(pictures, unit)
        table.insert(captions, (W.game:crowd(total[unit]) or "") .. " " .. (if creature then creature.plural else ""))
    end
    ui:popup("{" .. words.lastGuards({site = site.name}) .. "}\n\n"
        .. (W.game:phrase(C.phrase.armyHelpPrefix, {}) or ""), pictures, captions)
    return true
end

local function show(e: E.Clicked, r: E.ClickedResult)
    local site, player = e.object, e.player
    if not site or not player then return end
    local kind, book = site.site, notes(player.team)
    local seen = book.day:get(site)
    if kind == kinds.blackMarket and seen > 0 then
        market(site, book)
        r.handled = true
    elseif kind == kinds.refugeeCamp and seen > 0 then
        -- New refugees come with the week.
        local unit = book.item[1]:get(site) - 1
        if (seen - 1) // 7 == (W.game.day - 1) // 7 and unit >= 0 then
            r.handled = ui:creature(unit, book.count[1]:get(site))
        end
    elseif kind == kinds.university and site:known(player) and e.hero then
        r.handled = site:peek(e.hero)
    elseif guarded[kind] then
        r.handled = guards(site, book)
    end
end

-- Without the menu of Game enhancements both notes are on.
local function artifactHint(_: E.Configuring, _r: E.ConfiguringResult)
    local rules = W.game.rules
    rules.artifactSkills = Preferences.on("artifactSkills")
    rules.artifactParts = Preferences.on("artifactParts")
end

return table.freeze({
    dialog = dialog, part = part, approach = approach, leave = leave, describe = describe, show = show, artifactHint = artifactHint,
})
