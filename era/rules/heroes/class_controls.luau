--!strict
local E = require("../api/events")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")
local W = require("./class_workshop")
local Bonuses = require("./class_bonuses")
local Career = require("./class_career")
local Details = require("./class_details")
local Spells = require("./class_spell_book")
local Calendar = require("./class_calendar")
local Windows = require("./class_windows")
local State = require("../api/state")
local World = require("../api/world")

-- Each introduction is shown once in a profile.
type Shown = State.Global<C.Flag>
local overview = State.profile("advanced_classes.notice.careers", 0) :: Shown
local schooling = State.profile("advanced_classes.notice.training", 0) :: Shown

local function introduction(e: E.TurnStarted, _: E.TurnStartedResult)
    if World.game.day ~= 1 or not assert(e.player).present then return end
    local dragon = {C.picture.monster, C.creature.faerieDragon}
    if overview:get() == 0 and World.ui:message(T.advanced_classes.career.introduction(), dragon) then overview:set(1) end
    if schooling:get() == 0 and World.ui:message(T.advanced_classes.training.introduction(), dragon) then schooling:set(1) end
end

local resourceNames = {"Wood", "Mercury", "Ore", "Sulfur", "Crystal", "Gems", "Gold"}
-- What a player had on the evening before.
local stock: {State.Saved<World.Player>} = {}
for i = 1, #resourceNames do stock[i] = State.player("advanced_classes.stock" .. i) end

local function evening(e: E.TurnEnded, _: E.TurnEndedResult)
    local player = e.player
    if not player then return end
    for i = 1, #resourceNames do stock[i]:set(player, player:resource(i - 1)) end
end

local function stockChanges(e: E.Clicked, r: E.ClickedResult)
    local player = e.player
    if not player then return end
    local text = T.advanced_classes.career.resourceChanges()
    for i, name in ipairs(resourceNames) do
        text ..= "\n" .. name .. "  " .. tostring(player:resource(i - 1) - stock[i]:get(player))
    end
    r.handled = true
    World.ui:popup(text)
end

-- The week comes first, then what the game says about the button.
local function weekNote(_: E.Clicked, _r: E.ClickedResult)
    local week = Calendar.weeks[World.game.magicWeek]
    if week then World.ui:message(week.text(), {week.icon, week.item}) end
end

local function show(hero: World.Hero, page: string, popup: boolean): boolean
    if page == "points" then
        Windows.points(hero)
    elseif page == "sets" then
        Windows.sets()
    elseif page == "bonuses" then
        return Bonuses.open(hero)
    elseif page == "class" then
        Career.review(hero, true)
        Windows.class(hero)
    elseif page == "study" then
        return Spells.study(hero)
    else
        return Details.show(hero, page :: Details.Page, popup)
    end
    return true
end

local function heroPage(e: E.Clicked, r: E.ClickedResult)
    local hero, item, right = e.hero, e.item, e.right
    if not hero then return end
    local modified = e.shift or e.ctrl or e.alt
    local page: string? = nil
    if item == "mana" then
        if e.screen == "hero" and not right and modified then
            r.handled = true
            return
        end
        page = "mana"
    elseif e.screen ~= "hero" then
        return
    elseif item == "luck" or item == "specialty" then
        page = item
    elseif item == "portrait" then
        if right then page = "class" elseif not modified then page = "points" end
    elseif not right then
        return
    elseif item == "background" then
        page = "gathered"
    elseif item == "skill" and e.slot == C.skill.diplomacy then
        page = "diplomacy"
    elseif item == "spellbook" then
        if A.enabled(A.choice.spellTrainer) then page = "study" end
    elseif item == "experienceIcon" then
        page = "bonuses"
    elseif item == "backpackArrow" then
        page = "sets"
    end
    if page ~= nil and show(hero, page :: string, right) then r.handled = true end
end

local keyPages: {[C.Key]: string} = {
    [C.key.w] = "points", [C.key.a] = "class", [C.key.e] = "bonuses", [C.key.r] = "study",
}
local function heroKey(e: E.KeyPressed, r: E.KeyPressedResult)
    local hero, page = e.hero, keyPages[e.key]
    if not hero or not page or (page == "study" and not A.enabled(A.choice.spellTrainer)) then return end
    if show(hero, page, false) then r.handled = true end
end

return table.freeze({
    introduction = introduction, townServices = W.townServices,
    evening = evening, stockChanges = stockChanges, weekNote = weekNote, heroPage = heroPage, heroKey = heroKey,
})
