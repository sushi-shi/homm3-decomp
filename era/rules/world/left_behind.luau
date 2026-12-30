--!strict
-- A right click with Ctrl on free ground beside the hero leaves troops or an
-- artifact there:
--
--     . . .
--     . H .
--     . . .
--
-- The troops come back when a hero of the same player visits them, or run
-- away if they have been taught no loyalty.
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local W = require("../api/world")
local State = require("../api/state")

local game, ui, O, U = W.game, W.ui, C.object, C.creature
local pictures = C.picture

-- What a hero can leave on the ground.
type Deposit = number
local deposit = table.freeze({troops = 1, artifact = 2})

-- The color of the player who left a band, plus one.
local lord = State.band("left_behind.owner") :: State.Saved<W.Object, C.Saved>
local loyal = State.band("left_behind.loyal")

local function belongs(band: W.Object?, player: W.Player?): boolean
    return band ~= nil and player ~= nil and band.kind == O.monster and lord:get(band) == player.color + 1
end

-- What the window with the troops may keep: one kind, and no more than one
-- square of the map can hold.
local function refusal(taken: {number}): string?
    local words, total = T.left_behind, 0
    for i = 1, #taken, 2 do
        if taken[1] == U.ghost then return words.ghosts() end
        if Combat.emissary(taken[1]) then return words.emissaries() end
        if taken[i] ~= taken[1] then return words.oneKind() end
        total += taken[i + 1]
    end
    return if total > 4095 then words.tooMany() else nil
end

local function leaveTroops(hero: W.Hero, player: W.Player, square: W.Square)
    local taken = hero:detach({}) or {}
    local problem = refusal(taken)
    while problem do
        ui:message(problem)
        taken = hero:detach(taken) or {}
        problem = refusal(taken)
    end
    if #taken == 0 then return end
    local total = 0
    for i = 2, #taken, 2 do total += taken[i] end
    local band = if square:place(O.monster, taken[1]) then square.object else nil
    if not band then
        local army = hero.army
        if army then army:add(taken[1], total) end
        return
    end
    band.amount = total
    band.mood = C.mood.fights
    -- Original bug: troops that wait for their hero grow every week like a wild band.
    if G.enabled("original_fixes") then band.grows = false end
    lord:set(band, player.color + 1)
    loyal:mark(band, G.enabled("loyal_troops"))
end

-- The pack, eight in a row. The marked artifact has a frame.
local function pickArtifact(hero: W.Hero): W.Piece?
    local packed = hero.pack
    if #packed == 0 then
        ui:message(T.left_behind.nothing())
        return nil
    end
    local step, left, top = 47, 19, 70
    local window = ui:window(412, 525)
    if not window then return nil end
    window:text(24, 20, 364, 44, T.left_behind.choose())
    local list: {W.Item}, frames: {W.Item} = {}, {}
    for i = 0, 63 do
        local x, y = left + i % 8 * step, top + i // 8 * step
        window:picture(x - 1, y - 1, "artslot.pcx")
        local piece = packed[i + 1]
        local icon = if piece then window:icon(x, y, pictures.artifact, piece.artifact) else nil
        if not piece or not icon then continue end
        icon.clickable = true
        icon.help = piece.description
        list[i + 1] = icon
        local frame = window:outline(x - 1, y - 1, 46, 46)
        frame.visible = false
        frames[i + 1] = frame
    end
    local okay = window:okay(127, 452)
    window:cancel(223, 452)
    okay.enabled = false
    local marked: C.Row = 0
    while true do
        local clicked = window:wait()
        if not clicked then
            marked = 0
            break
        end
        if clicked == okay then break end
        local chosen: C.Row = 0
        for i, icon in ipairs(list) do if icon == clicked then chosen = i end end
        if chosen == 0 then
            marked = 0
            break
        end
        if marked > 0 then frames[marked].visible = false end
        marked = chosen
        frames[marked].visible = true
        okay.enabled = true
    end
    window:close()
    return if marked > 0 then packed[marked] else nil
end

local function leaveArtifact(hero: W.Hero, square: W.Square)
    local piece = pickArtifact(hero)
    if not piece then return end
    local id, scroll = piece.artifact, piece.spell
    local placed = if scroll >= 0 then square:place(O.spellScroll, 0) else square:place(O.artifact, id)
    if not placed then return end
    local object = square.object
    if scroll >= 0 and object then object.spell = scroll end
    piece:remove()
end

local function click(e: E.Clicked, r: E.ClickedResult)
    local player, square = e.player, e.square
    local hero = if player then e.hero else nil
    if not player or not hero or not square or not player.present or game.current ~= player and
        (not game.current or game.current.color ~= player.color) then return end
    if hero.z ~= square.z or math.abs(hero.x - square.x) > 1 or math.abs(hero.y - square.y) > 1
        or square.water or not square.open then return end
    r.handled = true
    local troops, relics = G.enabled("leave_troops") or G.enabled("loyal_troops"), G.enabled("leave_artifacts")
    local choice: Deposit? = if troops then deposit.troops else deposit.artifact
    if troops and relics then
        choice = ui:choose(T.left_behind.question(), {
            pictures.monster, U.archangel, pictures.artifact, C.item.swordOfJudgement,
        }, true)
    end
    if choice == deposit.troops then leaveTroops(hero, player, square)
    elseif choice == deposit.artifact then leaveArtifact(hero, square) end
    ui:refresh()
end

-- A person finds the own troops again.
local function recall(e: E.Visiting, r: E.VisitingResult)
    local hero, band = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not e.human or not hero or not band or not owner or not belongs(band, owner) then return end
    r.handled = true
    local unit, count = band.subtype, band.amount
    local creature = game:creature(unit)
    if creature and loyal:on(band)
        and ui:ask(T.left_behind.back({count = count, creatures = if count == 1 then creature.name else creature.plural}), {pictures.monster, unit}) then
        local army = hero.army
        if not army or not army:add(unit, count) then hero:offerTroops(unit, count) end
    else
        ui:message(T.left_behind.scatter(), {pictures.monster, unit})
    end
    band:remove()
end

-- Original bug: the window of a band takes the own troops for wild ones of the
-- worst temper, which fight. Loyal ones join (2) and the others run away (0).
local function stance(e: E.ObjectNumber, r: E.ObjectNumberResult)
    if G.enabled("original_fixes") and e.hero and belongs(e.object, e.hero.owner) then
        r.value = if loyal:on(e.object) then C.stance.join else C.stance.flee
    end
end

return table.freeze({belongs = belongs, lord = lord, click = click, recall = recall, stance = stance})
