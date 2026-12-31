--!strict
-- The scenes of the pictures in era/launcher/screenshots, written like any mod.
-- make.sh presses the digits.
local E = require("../api/events")
local C = require("../api/catalog")
local W = require("../api/world")
local Origins = require("../api/origins")
local Commanders = require("./commanders")
local Henchmen = require("./henchmen")
local Training = require("../battle/troop_training")

local unit, item, skill, spell = C.creature, C.item, C.skill, C.spell
local talent, key, mastery = Commanders.talent, C.key, C.mastery

-- An army of the hero's own faction whose ranks differ, with banners for the best.
-- "native" counts as `C.creatures.native` does.
local troops: {{native: number, count: number, experience: number, order: Training.Order}} = {
    {native = 13, count = 9, experience = 90000, order = Training.order.attack},
    {native = 11, count = 24, experience = 60000, order = Training.order.speed},
    {native = 9, count = 40, experience = 24000, order = Training.order.damage},
    {native = 7, count = 52, experience = 12000, order = Training.order.none},
    {native = 5, count = 85, experience = 5000, order = Training.order.none},
    {native = 3, count = 120, experience = 1000, order = Training.order.none},
}
local worn = {
    item.helmOfHeavenlyEnlightenment, item.lionsShieldOfCourage, item.swordOfJudgement,
    item.sandalsOfTheSaint, item.angelWings,
}
-- All ten places filled, with enough for a Warrior of the Advanced Classes.
local studied: {{id: C.Skill, rank: C.Mastery}} = {
    {id = skill.leadership, rank = mastery.expert}, {id = skill.offense, rank = mastery.expert},
    {id = skill.armorer, rank = mastery.expert}, {id = skill.archery, rank = mastery.expert},
    {id = skill.tactics, rank = mastery.advanced}, {id = skill.wisdom, rank = mastery.expert},
    {id = skill.logistics, rank = mastery.advanced}, {id = skill.luck, rank = mastery.advanced},
    {id = skill.earthMagic, rank = mastery.basic}, {id = skill.airMagic, rank = mastery.basic},
}

local function dress(hero: W.Hero)
    for stat = 0, 3 do hero:setPrimary(stat, 9 + 2 * stat) end
    for _, s in ipairs(studied) do hero:setSkill(s.id, s.rank, false) end
    if not hero.book then hero:equip(item.spellBook) end
    for _, id in ipairs({spell.bless, spell.haste, spell.chainLightning, spell.prayer, spell.slow}) do hero:teach(id) end
    for _, id in ipairs(worn) do hero:equip(id) end
    hero.mana = 200
    local home = Origins.home(hero)
    for slot, t in ipairs(troops) do hero.army:set(slot, C.creatures.native(home, t.native), t.count) end
    hero.army:set(7, C.creature.none, 0)
    for _, t in ipairs(hero.army.troops) do
        local wanted = troops[t.slot]
        if not wanted then continue end
        Training.experience:set(t, wanted.experience)
        if wanted.order ~= Training.order.none then
            Training.banners:set(t, 1)
            Training.banner:set(t, wanted.order)
        end
    end
end

local function serve(hero: W.Hero)
    local c = Commanders.of(hero)
    if c then
        c.level, c.experience = 14, 36000
        for stat = 0, 5 do c.skills[stat] = math.min(mastery.grandmaster, 2 + stat % 4) end
        for _, id in ipairs({talent.pierce, talent.maximum, talent.twice, talent.charge}) do
            c.abilities = bit32.bor(c.abilities, bit32.lshift(1, id))
        end
        for i, id in ipairs({item.axeOfSmashing, item.mithrilMail, item.swordOfSharpness}) do c.equipment[i - 1] = id end
        Commanders.save(hero, c)
    end
    local h = Henchmen.of(hero)
    if h then
        h.status, h.unit, h.experience, h.training, h.order = "active", unit.beholder, 9000, 9000, Training.order.damage
        Henchmen.save(hero, h)
    end
end

local landmark = C.landmark
local sights = {
    landmark.tower, landmark.market, landmark.academy, landmark.altar, landmark.cave, landmark.workshop,
    landmark.palace, landmark.well, landmark.stones, landmark.chamber, landmark.school, landmark.mirror,
}
-- The square of the surface with the most open ground around it, away from the edge.
local function openGround(): W.Square?
    local best: W.Square?, most = nil, 0
    for x = 9, W.game.size - 10, 2 do
        for y = 9, W.game.size - 10, 2 do
            local open = 0
            for dx = -8, 8, 2 do
                for dy = -8, 8, 2 do
                    local square = W.game:square(x + dx, y + dy, C.layer.surface)
                    if square and square.open and not square.water then open += 1 end
                end
            end
            if open > most then best, most = W.game:square(x, y, C.layer.surface), open end
        end
    end
    return best
end

-- Whether a building with its lower right corner here would stand on dry land.
local function dry(x: number, y: number): boolean
    for dx = 0, 2 do
        for dy = 0, 2 do
            local square = W.game:square(x - dx, y - dy, C.layer.surface)
            if not square or square.water then return false end
        end
    end
    return true
end

-- Shows the map and spreads landmarks of WoG over open ground.
local function tour(player: W.Player)
    local middle = openGround()
    if not middle then return end
    player:reveal(middle, 200)
    local next = 1
    for y = middle.y - 6, middle.y + 8, 3 do
        local x = middle.x - 7
        while x <= middle.x + 8 and next <= #sights do
            local square = W.game:square(x, y, C.layer.surface)
            if square and dry(x, y) and square:place(C.object.pyramid, sights[next]) then
                next += 1
                x += 4
            else
                x += 1
            end
        end
    end
    W.ui:look(middle, 0)
    W.ui:refresh()
end

local function press(e: E.KeyPressed, r: E.KeyPressedResult)
    local hero = e.hero
    if not hero then return end
    if e.key == key.digit1 then
        dress(hero)
        serve(hero)
        W.ui:refresh()
        r.handled = true
    elseif e.key == key.digit2 then
        r.handled = true
        hero:fight(unit.ghostDragon, 14)
    elseif e.key == key.digit3 and e.player then
        tour(e.player)
        r.handled = true
    end
end

return table.freeze({press = press})
