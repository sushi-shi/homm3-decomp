--!strict
-- The spell points that a night brings back, and the lines that tell of them.
local C = require("../api/catalog")
local E = require("../api/events")
local T = require("../api/text")
local W = require("../api/world")
local Gifts = require("./gift_ranks")
local item = C.item

local function served(hero: W.Hero?): W.Hero?
    return if hero and hero.owner and not hero.guest then hero else nil
end

-- At least a twentieth of all spell points for each rank of Mysticism.
local function meditate(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = served(e.hero)
    if hero then r.value = math.max(r.value, hero.maxMana * Gifts.rank(hero, C.skill.mysticism) // 20) end
end

-- The game has added a few points for each piece already.
local function replenish(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = served(e.hero)
    if not hero then return end
    local points = hero:equipped(item.charmOfMana) + 2 * hero:equipped(item.talismanOfMana)
        + 3 * hero:equipped(item.mysticOrbOfMana)
    if points > 0 then r.value += math.max(0, hero.maxMana * 3 * points // 100 - points) end
end

-- A mage guild gives everything back.
local function overnight(hero: W.Hero): number
    for _, town in ipairs(W.game.towns) do
        if town.visitor == hero or town.garrison == hero then
            return if town:has(C.building.mageGuild1) then hero.maxMana else hero.nightMana
        end
    end
    return hero.nightMana
end

-- The row of the general texts about the spell points of a hero.
local spellPoints = C.phrase.heroSpellPointsDetailsFormat

local function forecast(e: E.Clicked, r: E.ClickedResult)
    local hero, ui = e.hero, W.ui
    if not hero or ui.held >= item.first then return end
    local mana, limit, rate = hero.mana, hero.maxMana, overnight(hero)
    local text = T.night_rest.forecast({
        hero = hero.name, mana = mana, limit = limit, gain = math.min(math.max(0, limit - mana), rate),
    })
    r.handled = true
    if e.screen == "adventure" then
        ui:popup(text, {C.picture.mana, math.max(1, rate)})
        return
    end
    local whole = (W.game:phrase(spellPoints, {hero.name, tostring(mana), tostring(limit)}) or "") .. "\n\n" .. text
    if e.right then ui:popup(whole) else ui:message(whole) end
end

return table.freeze({meditate = meditate, replenish = replenish, forecast = forecast})
