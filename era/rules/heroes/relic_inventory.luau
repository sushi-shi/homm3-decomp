--!strict
local E = require("../api/events")

local spell = table.freeze({
    dimensionDoor = 8, fireWall = 13, fireball = 21, inferno = 22, destroyUndead = 25,
    armageddon = 26, airShield = 28, fireShield = 29, protectAir = 30, protectFire = 31,
    protectWater = 32, protectEarth = 33, cure = 37, resurrection = 38, sacrifice = 40,
    bless = 41, bloodlust = 43, precision = 44, stoneSkin = 46, prayer = 48, berserk = 59,
    disease = 73,
})

local function append(r: E.DescriptionResult, note: string)
    local text = r.text
    if #text + 2 + #note <= 639 and not string.find(text, note, 1, true) then
        r.text = text .. "\n\n" .. note
    end
end

local function slot(items: {number}, id: number): number
    for i = 0, #items - 1 do
        if items[i] == id then return i end
    end
    return -1
end

-- Right-click asks for confirmation. The second call updates the preference
-- after the game has checked the owner, physical slot and current switch.
local function toggle(e: E.HeroCommand, r: E.HeroCommandResult, mask: number): boolean
    if e.control ~= "artifact" or not e.right or not e.down or e.held >= 0 or e.artifact.packed
        or e.owner < 0 or e.owner ~= e.viewer or (e.view ~= "hero" and e.view ~= "meeting")
        or (e.phase ~= "start" and e.phase ~= "accept") then return false end
    r.mask = mask
    r.disable = not bit32.btest(e.artifact.switches, mask)
    r.action = if e.phase == "start" then "confirm" else "preference"
    return e.phase == "start"
end

local function weekly(e: E.Turn, r: E.TurnResult): boolean
    if e.phase ~= "begin" or e.day <= 1 or e.weekday ~= 1 or e.player < 0 then return false end
    if e.subject == "summary" and e.memory[0] < e.day then
        r.memory[0].write = true
        r.memory[0].value = e.day
        r.walk = "inventories"
    end
    return e.subject == "hero" and e.hero.inspected
end

local function upgrade(change: E.TroopChange, unit: number)
    change.replace = true
    change.unit = unit
end

return table.freeze({ spell = spell, append = append, slot = slot, toggle = toggle, weekly = weekly, upgrade = upgrade })
