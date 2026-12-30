--!strict
-- A hero pulls down the buildings of an own town with the right mouse button.
--
--     whole --> cracked --> damaged --> wrecked     one step for each building,
--       ^          |           |           |        until somebody builds
--       +----------+-----------+-----------+
--       |                                  | last building
--       |      ghosts gone or hired        v
--       +------------------------------ haunted house, nobody's town
local E = require("../api/events")
local C = require("../api/catalog")
local G = require("../api/game")
local N = require("../api/numbers")
local T = require("../api/text")
local W = require("../api/world")
local State = require("../api/state")
local Buildings = require("../economy/building_kinds")
local Origins = require("../heroes/hero_origins")

local game, ui = W.game, W.ui
local building, picture, resource, ghost = C.building, C.picture, C.resource, C.creature.ghost
local words = T.demolition

local wrecked, haunted = C.townLook.ruined, C.townLook.haunted
local stage = State.town("demolition.stage") :: State.Saved<W.Town, C.TownLook>
local date = State.town("demolition.date")
local count = State.town("demolition.count") -- buildings torn down on that date
local fallen = State.town("demolition.fallen") -- the day of the last building
local culprit = State.town("demolition.culprit") :: State.Saved<W.Town, C.Saved> -- who tore it down: color + 1
local ghosts = State.town("demolition.ghosts")
local ghostDays, ghostCount = 6, 5

-- WoG's messages by their rows in zmess00.txt.
type Line = number
local line = table.freeze({
    warning = 1, demolish = 2, removeGhosts = 3, ghostsNotReady = 4, restoreHall = 5, restore = 6, noGhosts = 7,
    payInhabitants = 8, pay = 9, noGold = 10, fightInhabitants = 11, salvage = 12, inhabitantsWon = 13,
    chooseFaction = 14, moreSalvage = 15, dailyLimit = 16, visitorRequired = 17, noMovement = 18, armyTooWeak = 19,
    ruinClosed = 22, ruinOpen = 23, inexperienced = 30, recoverGrail = 31, packFull = 32, ruinBlocked = 33,
})
local function text(row: Line): string
    return game:cell("zmess00.txt", row, 0) or ""
end

local function say(row: Line, pictures: {number}?)
    ui:message(text(row), pictures or {})
end

local function number(sheet: string, row: C.TextRow, place: C.TextColumn): number
    return math.floor(tonumber(game:cell(sheet, row, place) or "") or 0)
end

-- The columns of a building in ztbuild.txt: six resources that are left
-- over, then what the work takes.
type Column = number
local column = table.freeze({
    wood = 1, mercury = 2, ore = 3, sulfur = 4, crystal = 5, gems = 6,
    cost = 9, needed = 10, experience = 11, army = 12,
})
local buildings, townRows = 44, 45
local function rowOf(faction: C.Faction, id: C.Building): C.Amount
    return faction * townRows + id + 2
end
local function demand(faction: C.Faction, id: C.Building, what: Column): number
    return number("ztbuild.txt", rowOf(faction, id), what)
end

-- The rows of ztcommn.txt: the buildings that may fall on one day, their
-- cost, the movement for a battle and the gold for saving the Grail.
type Term = number
local term = table.freeze({dailyLimit = 1, cost = 2, effort = 3, grail = 4})
-- The cost has a column for each building of a day. The other rows have the
-- first one only.
local function common(row: Term, place: C.Amount): number
    return number("ztcommn.txt", row, place)
end

-- The columns of a dwelling in ztbatle.txt.
type Home = number
local home = table.freeze({cost = 5})

-- Asks for the price. A refusal and an empty purse are the same.
local function paid(player: W.Player, price: C.Amount): boolean
    local gold = {resource.gold, price}
    if player:resource(resource.gold) < price then
        say(line.noGold, gold)
        return false
    end
    return ui:ask(text(line.pay), gold) and player:take(resource.gold, price)
end

-- The dwelling, from 1, whose creatures live in a building, or none. Hordes
-- depend on the town. 8 to 14 are the upgraded ones.
local hordes: {[C.Building]: {C.Row}} = {
    [building.horde] = {3, 2, 2, 1, 1, 1, 1, 1, 1},
    [building.hordeUpg] = {10, 9, 9, 8, 8, 8, 8, 8, 8},
    [building.horde2] = {0, 5, 0, 3, 0, 0, 0, 0, 0},
    [building.horde2Upg] = {0, 12, 0, 10, 0, 0, 0, 0, 0},
}
local function dwellers(faction: C.Faction, id: C.Building): C.Row
    local horde = hordes[id]
    if horde then return horde[faction + 1] end
    return math.max(0, id - building.dwelling0 + 1)
end

-- The inhabitants take money or a battle. True when nobody is left.
local function emptied(town: W.Town, hero: W.Hero, player: W.Player, dwelling: C.Id): boolean
    local left = if dwelling >= 0 then town:recruits(dwelling) else 0
    local kind = if left > 0 then town:unit(dwelling) else -1
    if kind < 0 then return true end
    local price = left * number("ztbatle.txt", dwelling + 2, home.cost)
    local crowd = {picture.monster, N.crowd(kind, left)}
    local offer = {resource.gold, price, crowd[1], crowd[2]}
    if player:resource(resource.gold) < price then
        say(line.noGold, offer)
    elseif ui:ask(text(line.payInhabitants), offer) then
        player:take(resource.gold, price)
        town:setRecruits(dwelling, 0)
        return true
    end
    if not ui:ask(text(line.fightInhabitants), crowd) then return false end
    local effort = if game.fastBuilding then 0 else common(term.effort, 1)
    if hero.movement < effort then
        say(line.noMovement)
        return false
    end
    hero.movement -= effort
    if not hero:fight(kind, left) then
        say(line.inhabitantsWon)
        return false
    end
    town:setRecruits(dwelling, 0)
    return true
end

-- What is left of a building goes to the player. Two resources at a time are
-- shown.
local function salvage(player: W.Player, faction: C.Faction, id: C.Building)
    local shown: {number} = {}
    local more = false
    local function show()
        if #shown == 0 then return end
        say(if more then line.moreSalvage else line.salvage, shown)
        more = true
    end
    for kind = resource.wood, resource.gems do
        local found = demand(faction, id, kind + 1)
        local credit: C.Amount = math.min(found, 2147483647 - player:resource(kind))
        if credit <= 0 then continue end
        player:give(kind, credit)
        table.insert(shown, kind)
        table.insert(shown, credit)
        if #shown == 4 then
            show()
            shown = {}
        end
    end
    show()
end

-- The Grail goes into the hero's backpack.
local function dismantle(hero: W.Hero, player: W.Player, extra: number): "carried" | "left" | "stopped"
    local price = common(term.grail, 1)
    if not ui:ask(text(line.recoverGrail), {resource.gold, price, picture.artifact, C.item.holyGrail}) then
        return "left"
    end
    if hero.packRoom == 0 then
        say(line.packFull)
        return "stopped"
    end
    if not paid(player, price + extra) then return "stopped" end
    return if hero:stow(C.item.holyGrail) then "carried" else "stopped"
end

-- Any kind of town for Jeddite.
--
--   +-----------------------+
--   |         title         |
--   |  [0] [1] [2] [3] [4]  |   64 pixels a town, a frame around the marked one
--   |    [5] [6] [7] [8]    |
--   |     [ OK ] [Cancel]   |
--   +-----------------------+
local function anyFaction(): C.Faction?
    local window = ui:window(356, 312)
    if not window then return nil end
    window:text(20, 20, 316, 60, game:wording("dialogs.21") or words.chooseFaction())
    local towns: {W.Item}, marks: {W.Item} = {}, {}
    for faction: C.Faction = 0, 8 do
        local x = if faction < 5 :: C.Amount then 17 + 64 * faction else 49 + 64 * (faction - 5)
        local y = if faction < 5 :: C.Amount then 87 else 162
        local town = window:picture(x + 3, y + 3, "itpt.def")
        if not town then return nil end
        town.frame = 2 * faction
        town.clickable = true
        town.help = game:factionName(faction)
        table.insert(towns, town)
        local mark = window:outline(x, y, 64, 70)
        mark.visible = false
        table.insert(marks, mark)
    end
    local okay = window:okay(108, 258)
    okay.enabled = false
    window:cancel(184, 258)
    local chosen: C.Faction? = nil
    while true do
        local item = window:wait()
        if item == okay then break end
        local hit: number? = nil
        for i, town in ipairs(towns) do
            if item == town then hit = i end
        end
        chosen = if hit then hit - 1 else nil
        if not hit then break end
        for i, mark in ipairs(marks) do mark.visible = i == hit end
        okay.enabled = true
    end
    window:close()
    return chosen
end

-- Whose faction a ruin gets: its former one or that of the hero.
type Heir = number
local heir = table.freeze({town = 1, hero = 2})

-- Another faction may move into the ruin with its hero. The choice is only a
-- proposal until the visitor qualifies and pays.
local function newFaction(town: W.Town, hero: W.Hero): C.Faction?
    if hero.specialty == C.specialty.woG and hero.specialtySubject == C.subject.towns then return anyFaction() end
    local own: C.Faction = Origins.home(hero)
    if own == town.faction then return own end
    local answer: Heir? = ui:choose(text(line.chooseFaction), {
        N.buildingPicture(town.faction), building.villageHall, N.buildingPicture(own), building.villageHall,
    }, false)
    return if answer == heir.town then town.faction else own
end

-- Halls, forts and guilds fall back to the stage before. Of anything else
-- nothing is left, neither the plain dwelling below an upgraded one nor the
-- dwelling below a horde building.
local function tear(town: W.Town, id: C.Building)
    local staged = Buildings.mageGuild(id) or Buildings.fortification(id) or Buildings.hall(id)
    local stood: {[C.Building]: boolean} = {}
    for other = 0, buildings - 1 do stood[other] = town:built(other) end
    town:demolish(id)
    if staged then return end
    repeat
        local found = false
        for other = 0, buildings - 1 do
            if town:built(other) and not stood[other] then
                town:demolish(other)
                found = true
            end
        end
    until not found
end

local function raze(town: W.Town)
    for id = buildings - 1, 0, -1 do
        if town:built(id) then town:demolish(id) end
    end
end

local function mend(town: W.Town)
    stage:set(town, C.townLook.whole)
    ghosts:set(town, 0)
    town.look = C.townLook.whole
    town.closed = false
end

local function restoreHall(town: W.Town, faction: C.Faction)
    raze(town)
    if faction ~= town.faction then town:become(faction) end
    town:build(building.villageHall)
    mend(town)
end

local function wreck(town: W.Town, player: W.Player, id: C.Building, before: C.Amount)
    tear(town, id)
    if town.hall > 0 then
        stage:set(town, math.min(wrecked, stage:get(town) + 1))
    else
        raze(town)
        -- The haunted house.
        town:build(building.blacksmith)
        stage:set(town, haunted)
        fallen:set(town, game.day)
        ghosts:set(town, ghostCount)
        culprit:set(town, player.color + 1)
    end
    date:set(town, game.day)
    count:set(town, before + 1)
    -- Without walls even a cracked town looks like a ruin.
    town.look = if town.fort == 0 then haunted else stage:get(town)
end

-- The question for a building, or nothing if other buildings need it.
local function question(town: W.Town, id: C.Building): string?
    local needed = game:cell("ztbuild.txt", rowOf(town.faction, id), column.needed) or ""
    if #needed < buildings then return nil end
    for other = 0, buildings - 1 do
        if string.sub(needed, other + 1, other + 1) == "1" and town:built(other) then return nil end
    end
    return town:explain(id) .. text(line.warning) .. text(line.demolish)
end

-- What a hero must have for the work. Nobody else can do it.
local function qualified(town: W.Town, id: C.Building, before: C.Amount): boolean
    local hero = town.visitor
    if not hero then
        say(line.visitorRequired)
        return false
    end
    if not game.fastBuilding and before >= common(term.dailyLimit, 1) then
        say(line.dailyLimit)
        return false
    end
    if hero.experience < demand(town.faction, id, column.experience) then
        say(line.inexperienced)
        return false
    end
    local health = 0
    for _, troop in ipairs(hero.army.troops) do
        local creature = game:creature(troop.creature)
        if creature then health += creature.health * troop.count end
    end
    if health < demand(town.faction, id, column.army) then
        say(line.armyTooWeak)
        return false
    end
    return true
end

local function demolish(e: E.Clicked, r: E.ClickedResult)
    local town, player, id = e.town, e.player, e.slot
    if not town or not player or not player.present or town.owner ~= player or town.faction < 0 then return end
    local faction, target = town.faction, town.faction
    local view = {N.buildingPicture(faction), id}
    local restore = id == building.blacksmith and town.hall == 0
    local visitor = town.visitor
    local ask: string? = nil
    if restore then
        r.handled = true
        if ghosts:on(town) then
            if game.day - fallen:get(town) >= ghostDays then
                say(line.removeGhosts, {picture.monster, ghost})
            else
                say(line.ghostsNotReady)
            end
            return
        end
        if not ui:ask(text(line.restoreHall), {view[1], building.villageHall}) then return end
        local wish = if visitor then newFaction(town, visitor) else faction
        if not wish then return end
        target = wish
        ask = text(line.restore)
    elseif id == building.villageHall and town.garrison then
        r.handled = true
        ui:message(words.garrison())
        return
    else
        ask = question(town, id)
    end
    if not ask then return end
    r.handled = true
    if not ui:ask(ask, view) then return end

    local before = if date:get(town) == game.day then count:get(town) else 0
    if not qualified(town, id, before) then return end
    local hero = assert(town.visitor)
    local step = common(term.cost, before + 1)
    local price = step + demand(faction, id, column.cost)
    local grail = if id == building.holyGrail then dismantle(hero, player, step) else "left"
    if grail == "stopped" then return end
    if grail == "carried" then price = 0 end
    -- Original bug: the people ask the hero to pull down the haunted house, and
    -- then want to be paid for it like for a building they would rather keep.
    if restore and G.enabled("original_fixes") then price = 0 end
    if not emptied(town, hero, player, dwellers(faction, id) - 1) then return end
    if price > 0 and not paid(player, price) then return end

    if restore then restoreHall(town, target) else wreck(town, player, id, before) end
    -- It takes the building of the day.
    town.busy = not game.fastBuilding
    ui:sound("buildtwn.82M")
    ui:refresh()
    if grail == "left" then salvage(player, faction, id) end
end

-- The left mouse button on the haunted house: ghosts for the visiting hero.
local function hire(e: E.Clicked, r: E.ClickedResult)
    local town, player = e.town, e.player
    if not town or not player or town.owner ~= player or stage:get(town) ~= haunted then return end
    local hero = town.visitor
    if not hero then return end
    r.handled = true
    local left = ghosts:get(town)
    if left == 0 then
        say(line.noGhosts)
        return
    end
    if game.day - fallen:get(town) < ghostDays then
        say(line.ghostsNotReady)
        return
    end
    local wanted = ui:shop(hero, {ghost, left})[1] or 0
    local kind = game:creature(ghost)
    if wanted == 0 or not kind then return end
    if not hero.army:add(ghost, wanted) and not hero:offerTroops(ghost, wanted) then return end
    for id = resource.wood, resource.gold do
        local price = kind:cost(id) * wanted
        if price > 0 then player:take(id, price) end
    end
    ghosts:set(town, left - wanted)
    ui:refresh()
end

-- Six days for everybody, seven for the others if it was one's own work.
local function shut(town: W.Town, player: W.Player): boolean
    if town.garrison and town.owner == player then return false end
    local age = game.day - fallen:get(town)
    return age < ghostDays or (age == ghostDays and culprit:get(town) ~= player.color + 1)
end

-- A haunted house belongs to nobody.
local function leave(e: E.ScreenClosed, _: E.ScreenClosedResult)
    local player = e.player
    if not player then return end
    local ruins: {W.Town} = {}
    for _, town in ipairs(player.towns) do
        if stage:get(town) == haunted then table.insert(ruins, town) end
    end
    local told = false
    for _, town in ipairs(ruins) do
        if not town:abandon() then continue end
        local open = game.day - fallen:get(town) >= ghostDays
        if not told then say(if open then line.ruinOpen else line.ruinClosed) end
        told = true
        if not open then town.closed = true end
    end
end

local function morning(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player then return end
    for _, town in ipairs(game.towns) do
        if stage:get(town) ~= haunted then continue end
        if town.square then town.square:ignite() end
        if town.owner then town:abandon() end
        town.closed = shut(town, player)
    end
end

local function refuse(e: E.Visiting, r: E.VisitingResult)
    local town = if e.object then e.object.town else nil
    local player = if e.hero then e.hero.owner else nil
    if not town or not player or stage:get(town) ~= haunted or not shut(town, player) then return end
    r.handled = true
    if e.human then say(line.ruinBlocked) end
end

-- Whoever builds repairs the town. The computer has paid for the new hall,
-- and its hero brings the ghosts and the own faction along.
local function repaired(e: E.Constructed, _: E.ConstructedResult)
    local town = e.town
    if stage:get(town) == haunted then
        local hero = town.visitor or town.garrison
        if hero then
            if ghosts:on(town) then hero.army:add(ghost, ghosts:get(town)) end
            local own: C.Faction = Origins.home(hero)
            if own < C.faction.count and own ~= town.faction then
                town:demolish(building.blacksmith)
                town:become(own)
            end
        end
    elseif not stage:on(town) then
        return
    end
    mend(town)
end

return table.freeze({
    demolish = demolish, hire = hire, leave = leave, morning = morning, refuse = refuse, repaired = repaired,
})
