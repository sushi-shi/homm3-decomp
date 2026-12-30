--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local credit = require("./hero_points")

local function percentage(basis: number): string
    if basis % 100 == 0 then return tostring(basis // 100) .. "%" end
    return credit.points(basis) .. "%"
end

local function resistanceBonus(): number
    return G.measure("chance", 0, {of = "resistance_set"}) // 100
end

local function skillInfo(lesson: W.Skill, n: C.Mastery)
    local skill, id = C.skill, lesson.id
    if G.enabled("warfare") and (id == skill.battlefieldBallistics or id == skill.siegeBallistics or id == skill.firstAid) then return end

    local text = T.skill_text
    local curve = G.skillRate(id, n, -1)
    local replace = G.enabled("compact_skill_text") or curve >= 0
    local function rate(percent: number): string
        return percentage(if curve >= 0 then curve else percent * 100)
    end
    local brief, additions = "", ""
    local function add(line: string)
        additions ..= "\n" .. line
    end

    if id == skill.pathfinding then
        if G.enabled("terrain_costs") then
            replace = true
            brief = T.terrain_costs.skillHint({rank = n})
        else
            brief = text.pathfinding({rate = rate(n * 25)})
        end
        if G.enabled("marching") then
            local speed = G.measure("limit", 0, {of = "marching", rank = n, high = 20})
            add(T.marching.skillHint({speed = speed}))
        end
    elseif id == skill.archery then
        brief = text.archery({rate = rate(if n == C.mastery.basic then 10
            elseif n == C.mastery.advanced then 25 else 50)})
    elseif id == skill.logistics then
        brief = text.logistics({rate = rate(10 * n)})
    elseif id == skill.scouting then
        brief = text.scouting({rank = n})
        if G.enabled("scouts") then add(text.scouts({count = 2 * n - 1})) end
        if G.enabled("espionage") then
            local spy = T.espionage
            local hint = spy.scoutingHint()
            if n >= C.mastery.advanced then hint ..= " " .. spy.sabotageHint() end
            if n >= C.mastery.expert then hint ..= " " .. spy.raidHint() end
            add(hint)
        end
        if G.enabled("night_patrols") then add(T.night_patrols.scoutingHint({sectors = 4 * n})) end
    elseif id == skill.diplomacy then
        brief = text.diplomacy({rate = rate(20 * n)})
        if G.enabled("diplomatic_prices") then add(text.prices({rate = rate(5 * n)})) end
    elseif id == skill.navigation then
        brief = text.navigation({rate = rate(50 * n)})
        if G.enabled("seamanship") then
            local bonus = G.measure("power", 0, {of = "seamanship", rank = n, high = 3})
            add(T.seamanship.skillHint({bonus = bonus}))
        end
    elseif id == skill.leadership then
        brief = text.leadership({rank = n})
        if G.enabled("leadership") then add(text.growth({rate = rate(2 * n)})) end
    elseif id == skill.wisdom then
        brief = text.wisdom({level = n + 2})
    elseif id == skill.mysticism then
        brief = text.mysticism({points = n + 1})
        if G.enabled("meditation") or G.enabled("mysticism") then
            add(text.recover({rate = rate(5 * n)}))
        end
        if G.enabled("mysticism") then
            local mystic = T.mysticism
            local hint = mystic.forecastHint()
            if n >= C.mastery.advanced then hint ..= " " .. mystic.guildHint() end
            if n == C.mastery.expert then
                local cost = G.measure("cost", 0, {of = "mysticism", high = 32767})
                hint ..= " " .. mystic.inspectHint({cost = cost})
            end
            add(hint)
        end
        if G.enabled("mana_seal") then
            local available = G.measure("power", 10000, {of = "mana_seal", rank = n, high = 10000})
            add(T.mana_seal.skillHint({rate = percentage(10000 - available)}))
        end
    elseif id == skill.luck then
        brief = text.luck({rank = n})
        if G.enabled("lucky_troops") then
            local stacks = G.measure("limit", 7, {of = "lucky_troops", rank = n, high = 7})
            local chance = G.measure("chance", 0, {of = "lucky_troops", rank = n})
            add(T.lucky_troops.skillHint({stacks = stacks, chance = percentage(chance)}))
        end
    elseif id == skill.siegeBallistics then
        brief = if n == C.mastery.basic then text.catapultOne() else text.catapultTwo()
        if G.enabled("siege_mastery") then
            local percent = G.measure("power", 10000, {of = "siege_mastery", rank = n})
            add(T.siege_mastery.skillHint({rate = percentage(percent)}))
        end
    elseif id == skill.eagleEye then
        brief = text.eagleEye({rate = rate(30 + 10 * n), level = n + 1})
        if G.enabled("counterspell") then
            local chance = G.measure("chance", 0, {of = "counterspell", rank = n})
            add(T.counterspell.skillHint({chance = percentage(chance)}))
        end
    elseif id == skill.necromancy then
        if G.enabled("fallen_allies") then
            replace = true
            local percent = G.measure("power", 0, {of = "fallen_allies", rank = n, high = 100})
            brief = T.fallen_allies.skillHint({rate = percent})
        else
            brief = text.necromancy({rate = rate(10 * n)})
        end
        if G.enabled("disable_necromancy") then add(T.disable_necromancy.skillHint()) end
    elseif id == skill.estates then
        brief = text.estates({gold = 125 * 2 ^ (n - 1)})
        if G.enabled("stewards") then add(text.stewards({rate = rate(n * 5)})) end
    elseif id == skill.schoolOfFireMagic or id == skill.schoolOfAirMagic or id == skill.schoolOfWaterMagic or id == skill.schoolOfEarthMagic then
        brief = if n == C.mastery.basic then text.school() else text.mastery({rank = W.game:rankName(n)})
    elseif id == skill.magicScholar then
        brief = text.scholar({level = n + 1})
        if not G.enabled("third_class") and G.enabled("custom_primary") then
            add(T.custom_primary.scholarHint({points = credit.points(credit.credits(n))}))
        end
    elseif id == skill.battleTactics then
        if G.enabled("forced_march") then
            replace = true
            local speed = G.measure("power", 0, {of = "forced_march", rank = n, high = 3})
            brief = T.forced_march.skillHint({speed = speed})
        else
            brief = text.tactics({hexes = 2 * n + 1})
        end
    elseif id == skill.battlefieldBallistics then
        local odds = {rate = rate(25 + 25 * n)}
        brief = if n == C.mastery.basic then text.ballistaOne(odds) else text.ballistaTwo(odds)
        if G.enabled("opening_artillery") then add(T.opening_artillery.skillHint()) end
    elseif id == skill.learning then
        brief = text.learning({rate = rate(5 * n)})
        if G.enabled("self_education") then add(text.education({experience = n * 10})) end
    elseif id == skill.offense then
        brief = text.offence({rate = rate(10 * n)})
    elseif id == skill.defense then
        brief = text.armorer({rate = rate(5 * n)})
    elseif id == skill.intelligence then
        brief = text.intelligence({rate = rate(25 * 2 ^ (n - 1))})
    elseif id == skill.sorcery then
        brief = text.sorcery({rate = rate(5 * n)})
        if G.enabled("critical_sorcery") then add(text.critical({percent = 10 * n})) end
        if G.enabled("treasure_sense") then
            local hint = T.treasure_sense.inspectHint()
            if n >= C.mastery.advanced then hint ..= " " .. T.treasure_sense.rewardHint() end
            add(hint)
        end
    elseif id == skill.magicResistance then
        brief = text.resistance({rate = rate(5 * 2 ^ (n - 1))})
        if G.enabled("magic_resistance") then add(text.prevent({percent = 5 * n})) end
        if G.enabled("resistance_set") then add(T.resistance_set.skillHint({bonus = resistanceBonus()})) end
        if G.enabled("disarm") then
            local stacks = G.measure("limit", 0, {of = "disarm", rank = n, high = 7})
            add(T.disarm.skillHint({stacks = stacks}))
        end
    elseif id == skill.firstAid then
        local heal = n * 25
        if G.enabled("medicine") then
            heal = G.measure("power", 0, {of = "medicine", rank = n, high = 10000})
            local hp = G.measure("health", 0, {of = "medicine", rank = n, high = 100})
            replace = true
            add(T.medicine.skillHint({health = hp}))
        end
        brief = text.firstAid({health = 25 + heal})
        if G.enabled("first_aid") then add(T.first_aid.skillHint()) end
        if G.enabled("field_hospital") then add(T.field_hospital.skillHint()) end
    else
        return
    end

    local before = lesson:text(n)
    if replace or #before + #additions >= 511 then
        lesson:setText(n, "{" .. W.game:rankName(n) .. " " .. lesson.name .. "}\n\n" .. brief .. additions)
    elseif additions ~= "" then
        lesson:setText(n, before .. "\n" .. additions)
    end
end

local function artifactInfo(artifact: W.Artifact)
    -- Only append effects.
    local text = T.skill_text
    local item, id = C.item, artifact.id
    local function append(note: string)
        local before = artifact.description
        if #before + 1 + #note <= 639 and not string.find(before, note, 1, true) then
            artifact.description = before .. "\n" .. note
        end
    end

    if id == item.emblemOfCognizance then
        if G.enabled("weekly_dividend") then append(text.dividend()) end
    elseif id == item.charmOfMana or id == item.talismanOfMana or id == item.mysticOrbOfMana then
        if G.enabled("mana_artifacts") then append(text.restore({percent = 3 * (id - item.charmOfMana + 1)})) end
    elseif id == item.statesmansMedal then
        if G.enabled("diplomatic_prices") then append(text.prices({rate = "10%"})) end
    elseif id == item.garnitureOfInterference or id == item.surcoatOfCounterpoise or id == item.bootsOfPolarity then
        if G.enabled("resistance_set") then append(T.resistance_set.artifactHint({bonus = resistanceBonus()})) end
        if id == item.surcoatOfCounterpoise and G.enabled("elemental_ward") then append(text.ward()) end
    elseif id == item.ringOfVitality or id == item.ringOfLife or id == item.vialOfLifeblood or id == item.elixirOfLife then
        if not G.enabled("life_relics") then return end
        local weight = if id == item.elixirOfLife then 5 elseif id == item.vialOfLifeblood then 2 else 1
        local gain = G.measure("health", 0, {of = "life_relics", rank = weight, high = 100})
        local relics = T.life_relics
        append(if weight == 5 then relics.elixirHint({gain = gain}) else relics.componentHint({gain = gain}))
    elseif id == item.badgeOfCourage then
        if G.enabled("careers") then append(text.career()) end
    elseif id == item.armorOfTheDamned then
        if G.enabled("damned_armor") then append(text.armor()) end
    elseif id == item.ogresClubOfHavoc then
        if G.enabled("club_of_havoc") then append(text.stun()) end
    elseif id == item.vampiresCowl then
        if G.enabled("vampire_cowl") then append(text.cowl()) end
    end
end

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    for id = 0, if G.enabled("advanced_classes") then -1 else C.skill.last do
        local skill = W.game:skill(id)
        if not skill then continue end
        for rank = 1, 3 do skillInfo(skill, rank) end
    end
    for id = 0, C.item.blankHorn do
        local artifact = W.game:artifact(id)
        if artifact then artifactInfo(artifact) end
    end
end

return table.freeze({describe = describe})
