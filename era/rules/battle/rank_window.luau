--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")
local State = require("../api/state")
local Banners = require("./army_banners")
local Ranks = require("./stack_ranks")
local Reports = require("./rank_report")
local Training = require("./troop_training")
local game, ui, say = W.game, W.ui, Reports.say

-- The windows about the experience of a stack, as the native dialogs of WoG
-- draw them (0x1000B970 of "wog native dialogs.era").
local white, yellow, red = C.textColor.primary, C.textColor.heading, C.textColor.red
local small, large = C.textSize.small, C.textSize.large
local pictures = "DlgCrExp.def"

-- The pictures of PSKILL.def.
type Emblem = number
local emblem = table.freeze({attack = 0, defense = 1, power = 2, knowledge = 3, experience = 4, mana = 5})
-- The frames of TwCrPort.def. After the edge come the creatures by their number.
type CreatureFrame = number
local creatureFrame = table.freeze({edge = 1, creatures = 2})

local function wording(place: string): string
    return game:wording(place) or ""
end

-- ------------------------------------------------- the numbers behind it

--   +------------------------------+
--   |           [picture]          |
--   |   STACK EXPERIENCE DETAILS   |
--   | Creature Type:      Pikeman  |  eleven lines of 20 pixels
--   | ...                          |
--   |            [ OK ]            |  not in the popup, which is lower
--   +------------------------------+
local function fraction(percent: number): string
    local rest = percent % 100
    return tostring(percent // 100) .. "." .. (if rest < 10 then "0" else "") .. tostring(rest) .. "0000"
end

local function details(s: Reports.Sheet, popup: boolean)
    local width, height = 440, if popup then 390 else 430
    local w = ui:window(width, height)
    if not w then return end
    local figure = w:picture(width // 2 - 41, 26, "PSKILL.def")
    if figure then figure.frame = emblem.experience :: Emblem end
    local title = w:text(20, 126, width - 40, 20, wording("wnd.dlg_crexpo.line0"))
    title.size, title.color = large, white
    local kind, plan, next = game:creature(s.creature), s.plan, Reports.need(s, s.rank + 1)
    local values = {
        if kind then kind.name else "",
        say(s.rank + 1) .. " (" .. tostring(s.rank) .. ")",
        tostring(s.points),
        tostring(math.max(0, next - s.points)),
        tostring(plan.single * 100 // math.max(plan.limit, 1)) .. "% (" .. tostring(plan.single) .. ")",
        tostring(s.count),
        tostring(Reports.recruits(s.count, s.points, Reports.need(s, s.rank))),
        fraction(plan.share),
        "0.750000",
        tostring(plan.most - plan.limit),
        tostring(Reports.recruits(s.count, plan.most, plan.limit)),
    }
    for i, value in ipairs(values) do
        local name = w:text(24, 130 + 20 * i, width - 48, 20, wording("wnd.dlg_crexpo.line" .. tostring(i)))
        name.color, name.centered = yellow, false
        w:text(24, 130 + 20 * i, width - 48, 20, value).flush = true
    end
    if popup then
        w:peek()
    else
        w:okay(width // 2 - 32, height - 52):press(C.key.escape)
        w:wait()
    end
    w:close()
end

-- ------------------------------------------------------------ the banner

-- What the bonus of the banner is good for is the choice of its owner.
local function chooseBonus(troop: W.Troop?)
    local order: Training.Order = if troop then Training.banner:get(troop) else Training.order.none
    if not troop or order == Training.order.none then
        ui:popup(say(Reports.phrase.bannerFixed))
        return
    end
    local rows: {string} = {}
    for i: Training.Order = Training.order.health, Training.order.response do table.insert(rows, say(Reports.phrase.orders :: Reports.Phrase + i)) end
    local row = ui:radio(say(Reports.phrase.orders), rows, order)
    if row and Training.banner:on(troop) then Training.banner:set(troop, row) end
end

-- Only the hero of the troops can take a banner back.
local function giveBack(troop: W.Troop?)
    local hero = if troop then troop.hero else nil
    if not troop or not hero then
        ui:message(say(Reports.phrase.bannerFixed))
        return
    end
    local question = wording("dialogs.102")
    if question == "" then question = "Pass this Artifact to the Hero?" end
    if ui:ask(question, {C.picture.artifact, C.item.warlordsBanner}) then Banners.take(hero, troop.slot) end
end

-- ------------------------------------------------------ the window itself

--   +-----------------------------------------------------------+
--   |  [creature]         Stack Experience                      |
--   |  Artifact |          Basic  Novice  Trained ...           |
--   |  [banner] | % Exp. Ranks 0%    5%     11%                 |  a row for each gain,
--   |           | Attack       +0   |+1|    +1                  |  the present rank framed
--   |  [tile] text                    [tile] text               |  up to four rows of tiles
--   |  100 Novice Pikemen [Rank 1] have ...   [upgrade]  [ OK ] |
--   |  hint                                                     |
--   +-----------------------------------------------------------+
local least, rowHeight, tileHeight, step, tableTop = 7, 16, 52, 56, 50

type Answer = "done" | "again" | "other"

local function open(s: Reports.Sheet, troop: W.Troop?, other: boolean, popup: boolean): Answer
    local hero = if troop then troop.hero else nil
    local r = Reports.report(s, hero ~= nil and hero.packRoom > 0)
    local tall = math.max(#r.rows, least) * rowHeight
    local height = tall + 132 + (#r.tiles + 1) // 2 * tileHeight
    local w = ui:window(800, height)
    if not w then return "done" end

    local function text(x: number, y: number, width: number, high: number, words: string, color: number): W.Item
        local item = w:text(x, y, width, high, words)
        item.color, item.size, item.centered = color, small, false
        return item
    end
    -- Everything that belongs to the table leads to the details.
    local function part(item: W.Item, hint: string)
        item.hint, item.clickable, item.inspectable = hint, true, true
    end

    local title = w:text(150, 14, 500, 30, say(Reports.phrase.title))
    title.size, title.color = large, yellow
    local about = w:text(18, height - 76, 600, 44, r.about)
    about.color, about.centered = red, false
    w:hintLine(8, height - 26, 766)

    local portrait = w:picture(18, 35, "TwCrPort.def")
    if portrait then
        portrait.frame = s.creature + creatureFrame.creatures :: CreatureFrame
        part(portrait, say(Reports.phrase.details))
    end
    local edge = w:picture(18, 35, "TwCrPort.def")
    if edge then
        edge.frame = creatureFrame.edge :: CreatureFrame
        part(edge, say(Reports.phrase.details))
    end
    w:text(18, 100, 60, 15, game:cell("genrltxt.txt", C.phrase.viewWorldArtifact :: C.Phrase, C.textColumn.first) or "")
    local box = w:picture(22, 116, pictures)
    if box then box.frame, box.hint = Reports.picture.place :: Reports.Picture, r.banner end
    local flag: W.Item? = nil
    if s.order > Training.order.none then
        flag = w:picture(25, 119, "Artifact.def")
        if flag then
            flag.frame, flag.hint, flag.clickable, flag.inspectable = C.item.warlordsBanner, r.banner, true, true
        end
        text(47, 146, 20, 16, tostring(s.banners), white).flush = true
    end

    w:outline(164 + s.rank * step, tableTop, step, tall)
    for rank: Training.Grade = Training.grade.basic, Training.grade.ace do part(text(168 + rank * step, 34, 58, 16, say(rank + 1), yellow), say(Reports.phrase.ranks)) end
    for i, row in ipairs(r.rows) do
        local top = tableTop + (i - 1) * rowHeight
        part(text(80, top, 80, 16, row.caption, yellow), row.about)
        for column, cell in ipairs(row.cells) do
            part(text(168 + (column - 1) * step, top, 54, 16, cell, white), row.now)
        end
    end

    for i, tile in ipairs(r.tiles) do
        local left, top = if i % 2 == 1 then 18 else 400, tall + 60 + (i - 1) // 2 * tileHeight
        local story = if tile.story ~= "" then tile.text .. "\n\n " .. tile.story .. "\n" else tile.text .. "\n"
        local picture = w:picture(left, top, pictures)
        if picture then
            picture.frame, picture.hint, picture.help, picture.pictured = tile.frame, tile.hint, story, true
        end
        local words = text(left + 54, top, 330, 50, tile.text, yellow)
        words.hint, words.help = tile.hint, story
    end

    if popup then
        w:peek()
        w:close()
        return "done"
    end
    local ok = w:okay(718, height - 70)
    ok:press(C.key.escape)
    ok.hint = "OK"
    local change = if other then w:button(648, height - 70, "DlgExpUp.def", C.key.u) else nil
    if change then change.hint = say(Reports.phrase.upgrade) end
    while true do
        local item = w:wait()
        if not item or item == ok then return "done" end
        if change and item == change then return "other" end
        if flag and item == flag then
            if w.right then chooseBonus(troop) else giveBack(troop) end
            return "again"
        end
        details(s, w.right)
    end
end

-- The window opens again after a change. A button shows the same troops
-- after their upgrade and back, but not in battle.
local function inspect(e: E.Inspecting, r: E.InspectingResult)
    local stack, troop = e.stack, e.troop
    local s = Reports.sheet(e.creature, e.count, stack, troop)
    if not s then return end
    r.handled = true
    local kind = game:creature(e.creature)
    local better = if kind and not stack then kind.upgrade else nil
    local ahead = false
    while s do
        local shown: Reports.Sheet? = if ahead and better then Reports.upgraded(s, better.id) else s
        if not shown then return end
        -- The banner of troops that are only imagined has no owner.
        local answer = open(shown, if ahead then nil else troop, better ~= nil, e.popup)
        if answer == "done" or e.popup then return end
        if answer == "other" then ahead = not ahead end
        s = Reports.sheet(e.creature, e.count, stack, troop)
    end
end

-- The same abilities stand as pictures in the larger window of a creature.
local ranked = State.battle("ranks.shown")
local function show(e: E.CreatureShown, r: E.CreatureShownResult)
    local battle = game.battle
    if e.stack and Ranks.officer(e.creature) then
        r.details = battle ~= nil and ranked:on(battle)
        return
    end
    local s = Reports.sheet(e.creature, e.count, e.stack, e.troop)
    if not s then return end
    r.details = true
    local report = Reports.report(s, false)
    local n = 0
    for _, tile in ipairs(report.tiles) do
        -- The tile of the banner has no picture of its own.
        if tile.frame == Reports.picture.warlordsBanner or n >= #r.pictures then continue end
        local one = r.pictures[n]
        one.file, one.frame, one.idle, one.text, one.hint = pictures, tile.frame, tile.idle, tile.text, tile.hint
        n += 1
    end
    if s.order > Training.order.none and n < #r.pictures then
        local one = r.pictures[n]
        one.file, one.frame, one.text, one.hint = "Artifact.def", C.item.warlordsBanner, report.banner, report.banner
    end
end

return table.freeze({inspect = inspect, show = show})
