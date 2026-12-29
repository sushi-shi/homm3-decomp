--!strict
--@script 18
--@option 60
-- WoG 60. A prayer for all movement points enchants the hero's troops in the next battle.
local api = require("./api")
local actions = require("./visit_actions")
local box = require("./box")
local creature = require("./ids").creature
local say = require("./text_wog_18").say
local spells = {27,28,29,30,31,32,33,34,41,43,44,46,48,49,51,53,55,56,58,36}
local families: {[number]: number} = {}
for unit = 56,69 do families[unit] = 1 end
for family, members in {
    {141,154},
    {32,33,40,41,112,113,115,116,117,120,123,125,127,152,172,168},
    {26,82,132}, {27}, {83,121,155,160,161,162,163},
    {52,53,130,131,158}, {114,129,159,164,165,166,167},
} do
    for _, unit in members do families[unit] = family end
end

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 22 then r.name, r.hint = say(160004), "(Not visited)" end
end
local function hint(e: api.LandmarkView): string?
    if e.site == 22 then return say(if e.personal[0] == 0 then 160000 else 160001) end
    return nil
end
local function visit(e: api.Visit, r: api.VisitResult)
    if e.human and e.phase == 0 then
        r.action, r.phase = "box", 1
        box.images(r.box, say(160003), {"f_shrine.jpg"}, {say(160004)})
        return
    elseif e.human and e.phase == 1 then
        r.action, r.phase, r.prompt = "ask", 2, say(160005)
        return
    end
    if e.human and e.choice == 0 then r.prompt = say(160009); return end
    if e.personal[0] > 0 then r.prompt = say(160007); return end
    if e.movement <= 200 then r.prompt = say(160008); return end
    r.prompt = say(160006)
    r.movement, r.personal[0] = 0, spells[api.draw(0,19) + 1]
end

local function notice(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage ~= "blessings" or not (e.leftHuman or e.rightHuman) then return end
    local left, right = e.leaders[0], e.leaders[1]
    if left.prayer == 0 and right.prayer == 0 then return end
    local first = {["Z-1"] = left.hero, Z2 = left.spellName}
    local second = {["Z-2"] = right.hero, Z3 = right.spellName}
    if left.prayer == 0 then
        r.notice = say(160013, second)
    elseif right.prayer == 0 then
        r.notice = say(160011, first)
    else
        first["Z-3"] = say(160010, second)
        r.notice = say(160012, first)
    end
end
local function recall(e: api.PrayerRecall, r: api.PrayerRecallResult) r.message = say(160002) end

local cloakSpells = {29,48,55,56,58,36}
local groundSpells = {27,41,43,46,53}
local function prayer(e: api.Prayer, r: api.PrayerResult)
    -- BF visits stacks 0..10 on each side. Commanders are troops too.
    if e.stack > 10 or e.unit < 0 or e.inhibition then return end
    if e.unit >= creature.catapult and e.unit <= creature.arrowTowers then return end
    local spell = e.spell
    if spell == 0 or e.cursed and not table.find(groundSpells,spell) then return end
    if e.recanter and not table.find(cloakSpells,spell) then return end
    if e.dragons and spell ~= 36 then return end
    local group = if e.vulnerability then 0 else families[e.unit] or 0
    if group == 5 or group == 4 and spell ~= 36 then return end
    if group == 1 and (spell == 41 or spell == 44 or spell == 49 or spell == 56) then return end
    if group == 2 and (spell == 44 or spell == 49 or spell == 56) then return end
    if group == 3 and not table.find(cloakSpells,spell) then return end
    if group >= 6 and table.find({29,31,43,55,56},spell) then return end
    if group == 7 and (spell == 44 or spell == 49) then return end
    r.duration, r.mastery = 50, 3
end
return {onLandmark=register, onAdventureQuery=actions.hint(hint), onVisit=actions.site(22, visit), onBattlePrepare=api.at(448, notice),
        onPrayerRecall=recall, onPrayer=prayer}
