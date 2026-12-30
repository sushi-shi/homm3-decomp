--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local Names = require("./landmark_sites")
local words = require("../api/text").alms_house

local gold = C.resource.gold
local served = State.hero("alms_house.served")

local function spent(hero: W.Hero, _: W.Object): string?
    return if served:on(hero) then words.served() else nil
end

local function worth(hero: W.Hero, _: W.Object): number
    local value = if hero.level <= 1 then 500 else 0
    local owner = hero.owner
    for i = C.resource.first, gold do
        if owner and owner:resource(i) == 0 then value += 50 end
    end
    for i = C.primary.attack, C.primary.knowledge do
        if hero:base(i) == Names.minimum(i) then value += 300 end
    end
    return value
end

local function visit(hero: W.Hero, _: W.Object, owner: W.Player): boolean
    if served:on(hero) then return Site.refuse(words.alreadyServed()) end
    local movement = hero.movement
    if movement <= 0 then return Site.refuse(words.comeBack()) end

    local list: {string} = {}
    local goods: {{id: C.Resource, amount: number}} = {}
    for i = C.resource.first, gold do
        if owner:resource(i) == 0 then
            local amount = if i == gold then 100 else 1
            table.insert(goods, {id = i, amount = amount})
            table.insert(list, words.resource({amount = amount, resource = Names.goods[i + 1]}))
        end
    end
    local lesson = G.measure("power", 0, {low = 1, high = 99})
    local lessons: {C.Primary} = {}
    for i = C.primary.attack, C.primary.knowledge do
        local base = hero:base(i)
        if base == Names.minimum(i) and math.max(base, hero:primary(i)) <= 99 - lesson then
            table.insert(lessons, i)
            table.insert(list, words.training({points = lesson, skill = Names.primary[i + 1]}))
        end
    end
    local experience = 0
    if hero.experience < G.measure("limit", 0) then
        experience = G.measure("reward", 0, {low = 1, high = Names.maxInt - math.max(0, hero.experience)})
        table.insert(list, words.experience({amount = experience}))
    end
    if #list == 0 then return Site.refuse(words.noNeed()) end
    if owner.human and not W.ui:ask(words.accept({gifts = table.concat(list, "\n"), movement = movement})) then
        return true
    end

    hero.movement = 0
    served:mark(hero, true)
    for _, gift in ipairs(goods) do owner:give(gift.id, gift.amount) end
    for _, i in ipairs(lessons) do hero:improve(i, lesson) end
    if experience > 0 then hero:addExperience(experience, true) end
    return true
end

return Site.define("alms_house", {{
    subtype = C.landmark.alms, name = words.name, hint = words.hint,
    spent = spent, worth = worth, visit = visit,
}})
