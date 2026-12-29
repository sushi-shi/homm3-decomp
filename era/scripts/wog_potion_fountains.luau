--!strict
--@script 61
--@option 17
-- WoG 17. Three doses at each visit, one offered before every battle.
local api = require("./api")
local actions = require("./visit_actions")
local say = require("./text_wog_61").say
local icon = {luck = 11, morale = 14, attack = 31, defense = 32, mana = 35}

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 2 then r.name = say(117000)
    elseif e.id == 30 then r.name = "Fountain of Fortune"
    elseif e.id == 48 then r.name = say(117004) end
end

local function hint(e: api.LandmarkView): string?
    local full = e.personal[0] > 0
    if e.site == 2 then return say(if full then 117001 else 117000)
    elseif e.site == 48 then return say(if full then 117005 else 117004) end
    return nil
end

local function show(pictures: {[number]: api.Picture}, list: {{number}})
    for i, one in list do pictures[i-1].kind, pictures[i-1].id = one[1], one[2] end
end

local effects: {[number]: {{number}}} = {
    [2] = {{icon.luck, 1}, {icon.morale, 1}},
    [30] = {{icon.attack, 2}, {icon.defense, 2}},
    [48] = {{icon.attack, 10}, {icon.luck, 3}, {icon.mana, 0}},
}

local function visit(e: api.Visit, r: api.VisitResult)
    local list = effects[e.site]
    if not list then return end
    r.personal[0] = 3
    if not e.human then return end
    local names = {Z1 = e.heroName, Z3 = say(if e.female then 117017 else 117016)}
    r.prompt = say(if e.site == 2 then 117002 elseif e.site == 30 then 117003 else 117006, names)
    show(r.pictures, list)
end

-- Each fountain reaches the attacker before the defender. A declined
-- offer advances to the next position without touching the saved flask.
local order = {30, 48, 2}
local function potion(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage ~= "blessings" then return end
    local a, b = e.leaders[0], e.leaders[1]
    if a.hydromel + a.berserker + a.venus + b.hydromel + b.berserker + b.venus == 0 then return end
    local site = order[1 + e.step // 2]
    local side = e.step % 2
    local h = e.leaders[side]
    r.more = e.step < 5
    if h.id < 0 then return end
    local remaining = if site == 30 then h.hydromel elseif site == 48 then h.berserker else h.venus
    if remaining == 0 then return end
    if h.human and side == 1 and e.leaders[0].human then return end
    if not h.human and (site == 48 or (site == 2 and side == 1)) then return end
    r.recipient, r.fountain = side, site
    if site == 30 then r.change[0], r.change[1] = 2, 2
    elseif site == 48 then r.change[0], r.luck, r.sealMana = 10, 3, true
    else r.morale, r.luck = 3, 3 end
    if not h.human then return end
    local names = {
        Z1 = h.hero, Z3 = say(if h.female then 117017 else 117016),
        Z4 = say(if remaining > 1 then 117019 else 117018),
        W10 = remaining, W11 = remaining, W12 = remaining,
    }
    local first = if site == 30 then 117007 elseif site == 48 then 117009 else 117011
    r.prompt = say(first + side, names)
    show(r.pictures, effects[site])
end

local function mix(e: api.BattleResult, r: api.BattleResultResult)
    if e.stage ~= "aftermath" then return end
    -- One draw per side, even when this army had no leader.
    local roll = api.draw(0, 100)
    if not (e.hydromel and e.berserker and roll > 50 and e.power > 1) then return end
    r.powerLost = 1
    if e.human then r.notice = say(117013, {Z1 = e.hero}) end
end

return {onLandmark=register, onAdventureQuery=actions.hint(hint), onVisit=actions.sites(effects, visit),
        onBattlePrepare=api.at(446, potion), onBattleResult=api.at(470, mix)}
