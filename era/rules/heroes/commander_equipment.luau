--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")

-- One assignment per artifact type for the entire map. The hero's slot
-- records a separate loan whenever a copy is worn.
local words = T.commander_gear
local I = C.item
local pieces = {
    { id = I.axeOfSmashing, slot = 4, primary = 1, attribute = words.attack, effect = words.axe },
    { id = I.mithrilMail, slot = 6, primary = 2, attribute = words.defense, effect = words.mail },
    { id = I.swordOfSharpness, slot = 4, primary = 1, attribute = words.attack, effect = words.sword },
    { id = I.helmOfImmortality, slot = 1, primary = 2, attribute = words.defense, effect = words.helm },
    { id = I.pendantOfSorcery, slot = 3, primary = 4, attribute = words.power, effect = words.pendant },
    { id = I.bootsOfHaste, slot = 8, primary = 8, attribute = words.knowledge, effect = words.boots },
    { id = I.bowOfSeeking, slot = 5, primary = 1, attribute = words.attack, effect = words.bow },
    { id = I.dragonEyeRing, slot = 7, primary = 12, attribute = words.powerAndKnowledge, effect = words.dragonEye },
    { id = I.hardenedShield, slot = 5, primary = 2, attribute = words.defense, effect = words.shield },
    { id = I.slavasRingOfPower, slot = 7, primary = 15, attribute = words.allPrimarySkills, effect = words.ring },
}

local function assign(e: E.GearRoll, r: E.GearRollResult)
    if not e.present[I.axeOfSmashing] then return end
    local pool: {number} = {}
    local skill = C.skill
    for id = 0, #e.available - 1 do
        local machine = id == skill.ballistics or id == skill.artillery or id == skill.firstAid
        if e.available[id] and not (e.warfare and machine) then table.insert(pool, id) end
    end
    for i, piece in ipairs(pieces) do
        local index = i - 1
        r.items[index] = piece.id
        r.enable[index] = true
        r.slots[index] = piece.slot
        r.mask[index] = piece.primary
        r.values[index] = G.roll(1, 5)
        r.lessons[index] = -1
        if #pool == 0 then continue end
        local chosen = G.roll(0, #pool - 1) + 1
        r.lessons[index] = pool[chosen]
        pool[chosen] = pool[#pool]
        table.remove(pool)
    end
end

local function describe(e: E.GearText, r: E.GearTextResult)
    for _, piece in ipairs(pieces) do
        if e.item ~= piece.id then continue end
        local text = words.hero({ artifact = G.name("artifact", e.item), bonus = e.value, stat = piece.attribute() })
        if e.skill ~= "" then text ..= " " .. words.skill({ skill = e.skill }) end
        r.text = text .. "\n\n" .. words.commander({ effect = piece.effect() })
        return
    end
end

local function equip(e: E.Equipment, r: E.EquipmentResult)
    if e.temporary or e.slot < 0 then return end
    if e.phase == "equip" and e.assigned >= 0 and e.skills[e.assigned] < 3 then
        r.skill = e.assigned
        r.rank = if e.skills[e.assigned] == 2 then "teach" else "lend"
    elseif e.phase == "remove" and e.loan >= 0 and e.skills[e.loan] > 0 and e.skills[e.loan] < 3 then
        r.skill = e.loan
        r.rank = "release"
    end
end

return table.freeze({ assign = assign, describe = describe, equip = equip })
