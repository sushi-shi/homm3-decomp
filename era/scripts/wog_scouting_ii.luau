--!strict
--@script 30
--@option 212
-- WoG 212. Each step on land can bring one of twelve finds. The last two are fights
-- that only a human is asked about.
local api = require("./api")
local say = require("./text_wog_30").say
local ranges = {1199, 799, 599}

local function words(name: string, female: boolean): {[string]: string | number}
    return {Z700=name, Z701=say(if female then 148018 else 148017),
        Z702=say(if female then 148020 else 148019), Z703=say(if female then 148022 else 148021)}
end

local function step(e: api.ScoutLand, r: api.ScoutLandResult)
    if e.rank < 1 then return end
    local find = api.draw(0, ranges[e.rank])
    if find < 1 or find > 12 or not e.open then return end
    local function tell(text: number) r.notice = say(text, words(e.hero, e.female)) end
    if find == 1 then
        r.find, r.amount = "mana", 20
        tell(148023)
    elseif find == 2 then
        r.find, r.kind, r.amount = "resource", 6, (1+api.draw(0, 24))*100
        tell(148024)
    elseif find == 3 or find == 4 then
        r.find, r.kind = "resource", api.draw(0, 5)
        r.amount = (if find == 3 then 1 else 4) + api.draw(0, 2)
        if r.kind == 0 or r.kind == 2 then r.amount *= 2 end
        tell(if find == 3 then 148025 else 148026)
    elseif find == 5 then
        r.find = "recruits"
    elseif find == 6 then
        r.find, r.amount = "morale", 1
        tell(148029)
    elseif find == 7 then
        r.find, r.amount = "luck", 1
        tell(148030)
    elseif find == 8 then
        r.find, r.amount = "experience", (e.level+api.draw(0, 20))*50
        tell(148031)
    elseif find == 9 then
        r.find, r.amount = "movement", 400
        tell(148032)
    elseif find == 10 then
        r.find, r.amount = "sight", 3*e.rank+16
        tell(148033)
    elseif e.human then
        r.find = if find == 11 then "patrol" else "camp"
    end
end

-- Draws until a creature fits, as WOG_GetRandomMonster of script 9000 does. Neither
-- commanders, emissaries, war machines nor the four unused creatures can come.
local bloodDragon, last = require("./ids").creature.bloodDragon, 196
local function stray(e: api.Stray, r: api.StrayResult)
    local top = if e.week < 2 then 2 elseif e.week < 3 then 5 else 6
    local function fits(unit: number): boolean
        if unit == 122 or unit == 124 or unit == 126 or unit == 128 or (unit >= 145 and unit <= 149)
            or (unit >= 160 and unit <= 163) or (unit >= 174 and unit <= 191) then return false end
        return e.high[unit] > 0 and e.tier[unit] >= 0 and e.tier[unit] <= top and e.fight[unit] > 0
            and e.fight[unit] <= e.fight[bloodDragon]-1
    end
    local any = false
    for unit = 0, last do any = any or fits(unit) end
    if not any then error("no creature fits the find") end
    repeat r.unit = api.draw(0, last) until fits(r.unit)
end

local function band(e: api.ScoutBand, r: api.ScoutBandResult)
    local values = words(e.hero, e.female)
    values.Z704, values.Z705 = e.singular, e.plural
    if e.find == "recruits" then
        if e.count >= 1 then r.notice = say(if e.count == 1 then 148027 else 148028, values) end
    elseif e.find == "patrol" then
        r.notice = say(148034, values) .. say(148035, values)
    elseif e.find == "camp" then
        r.notice = say(148036, values) .. say(148037, values)
    end
end

return {onScoutLand=step, onStray=stray, onScoutBand=band}
