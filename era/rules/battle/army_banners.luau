--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("./battle_numbers")

local save, recall = 9, 10

local function menu(e: E.BannerMenu, r: E.BannerMenuResult)
    if not e.ctrl then return end
    if e.slot >= 0 then
        if e.right then r.action = "take" end
        return
    end
    -- Portrait clicks require Ctrl alone. A stack accepts other modifiers.
    if e.shift or e.alt then return end
    local text = T.banner_orders
    if not e.equipped then
        r.action = "message"
        r.title = text.unequipped({hero = e.hero})
        return
    end
    r.action = "menu"
    r.title = text.choose({hero = e.hero})
    r.selected = 11
    r.options[0] = text.health()
    r.options[1] = text.attack()
    r.options[2] = text.defense()
    r.options[3] = text.damage()
    r.options[4] = text.speed()
    r.options[5] = text.training()
    r.options[6] = text.piercing()
    r.options[7] = text.guard()
    r.options[8] = text.response()
    r.options[save] = text.save()
    r.options[recall] = text.recall()
    r.options[11] = text.cancel()
end

local function orders(e: E.BannerOrders, r: E.BannerOrdersResult)
    r.remember = e.action == save
    for i = 0, #e.equipped - 1 do
        r.options[i] = e.equipped[i]
        if e.equipped[i] < 0 or r.remember then continue end
        if e.action == recall then
            if e.saved[i] >= 0 and e.saved[i] < save then r.options[i] = e.saved[i] end
        else
            r.options[i] = e.action
        end
    end
end

local fortuneSpell = 51

local function fortune(e: E.LuckyRanks, r: E.LuckyRanksResult)
    local luck = e.leader.skills[C.skill.luck]
    if luck < 1 then return end
    local slots: {number} = {}
    for i = 0, #e.unit - 1 do
        if e.unit[i] >= 0 then table.insert(slots, i) end
    end
    local count = #slots
    if count == 0 then return end
    local draws = G.measure("limit", count, {rank = luck, high = count})
    local chance = G.measure("chance", 0, {rank = luck})
    for _ = 1, draws do
        local pick = 1 + G.roll(0, count - 1)
        local slot = slots[pick]
        slots[pick] = slots[count]
        count -= 1
        if N.succeeds(chance) then
            local bonus = r.bonus[slot]
            bonus.attack = 2
            bonus.defense = 2
            bonus.spell.spell = fortuneSpell
            bonus.spell.power = 100
            bonus.spell.rank = 0
        end
    end
end

return table.freeze({menu = menu, orders = orders, fortune = fortune})
