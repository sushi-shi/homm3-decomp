--!strict
--@library
-- WoG 198 and 199. Hero-specific changes and the corresponding English notices.
local api = require("./api")
local say = require("./text_wog_41").say

local function prepare(e: api.HeroStart, r: api.HeroStartResult, setting: number)
    if api.profile.advanced_classes~=nil or not bit32.btest(setting, 2) then return end
    local p = e.policy
    if e.hero == 3 then
        r.skill[5] = 3
    elseif e.hero == 4 then
        if not p.estates and not p.estatesII then r.skill[13] = 2 end
    elseif e.hero == 6 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 3,1,1,1
        r.machines[0] = true
    elseif e.hero == 8 then
        r.machines[2] = true
    elseif e.hero == 9 then
        r.skill[4] = 0
        r.skill[6] = 1
    elseif e.hero == 10 then
        r.skill[16] = 1
        r.skill[13] = 0
    elseif e.hero == 11 then
        r.skill[7] = 0
        r.skill[16] = 2
        if not p.specialty then r.spell[2] = true end
        if not p.specialty then r.spell[37] = true end
    elseif e.hero == 13 then
        if not p.specialty and not p.eagle then r.skill[11] = 3 end
    elseif e.hero == 14 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,2,2
    elseif e.hero == 17 then
        if not p.resistance and not p.resistanceII then r.skill[26] = 2 end
    elseif e.hero == 19 then
        r.skill[4] = 0
        r.skill[6] = 2
    elseif e.hero == 20 then
        if not p.resistance and not p.resistanceII then r.skill[26] = 3 end
    elseif e.hero == 22 then
        if not p.resistance and not p.resistanceII then r.skill[26] = 2 end
    elseif e.hero == 23 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 1,1,1,1
    elseif e.hero == 25 then
        r.skill[10] = 0
        r.skill[16] = 2
        r.skill[7] = 1
    elseif e.hero == 27 then
        r.machines[2] = true
        r.spell[0] = false
        r.spell[41] = true
    elseif e.hero == 28 then
        if not p.eagle then r.skill[11] = 3 end
    elseif e.hero == 29 then
        r.skill[9] = 0
        r.skill[15] = 1
        r.spell[5] = true
    elseif e.hero == 30 then
        if not p.specialty then r.skill[16] = 1 end
        if not p.specialty then r.spell[2] = true end
        if not p.specialty then r.spell[37] = true end
    elseif e.hero == 36 then
        r.machines[0] = true
        r.skill[20] = 1
        r.skill[8] = 0
    elseif e.hero == 40 then
        r.skill[7] = 1
        r.skill[15] = 1
        r.spell[17] = true
    elseif e.hero == 45 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,1,3
        r.skill[25] = 0
        r.skill[7] = 2
    elseif e.hero == 46 then
        r.skill[4] = 0
        r.skill[6] = 1
    elseif e.hero == 49 then
        r.skill[18] = 0
        r.skill[22] = 1
    elseif e.hero == 54 then
        r.skill[2] = 0
        r.skill[20] = 2
        r.machines[0] = true
    elseif e.hero == 57 then
        r.skill[18] = 0
        r.skill[14] = 1
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 1,1,1,2
    elseif e.hero == 59 then
        r.skill[16] = 1
        r.skill[10] = 0
        r.skill[7] = 0
        r.skill[6] = 1
    elseif e.hero == 63 then
        if not p.specialty then r.skill[7] = 2 end
        if not p.specialty then r.skill[6] = 2 end
        if not p.specialty then r.spell[15] = true end
        if not p.specialty then r.spell[2] = true end
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 1,1,1,2
    elseif e.hero == 65 then
        r.machines[0] = true
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 2,1,2,1
    elseif e.hero == 72 then
        if not p.specialty then r.skill[17] = 1 end
        if not p.specialty then r.skill[18] = 0 end
        if p.specialty then r.spell[47] = true end
        r.spell[2] = true
        r.spell[12] = true
    elseif e.hero == 73 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,1,2
    elseif e.hero == 76 then
        r.spell[39] = false
        r.spell[46] = true
    elseif e.hero == 77 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,1,2,2
    elseif e.hero == 81 then
        r.machines[0] = true
    elseif e.hero == 85 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 1,1,1,1
    elseif e.hero == 88 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,1,2
        r.skill[18] = 0
        r.skill[7] = 2
    elseif e.hero == 91 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,2,2
        r.spell[62] = true
        r.spell[38] = false
    elseif e.hero == 93 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,1,2
        r.skill[3] = 1
        r.skill[7] = 1
    elseif e.hero == 95 then
        if not p.specialty then r.skill[17] = 1 end
    elseif e.hero == 97 then
        r.skill[20] = 0
        r.skill[1] = 1
    elseif e.hero == 105 then
        if not p.specialty then r.skill[7] = 2 end
        if not p.specialty then r.skill[6] = 2 end
    elseif e.hero == 106 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 1,1,1,1
    elseif e.hero == 108 then
        if not p.specialty then r.machines[0] = true end
    elseif e.hero == 118 then
        r.machines[0] = true
        if not p.specialty then r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 3,1,1,1 end
    elseif e.hero == 120 then
        if not p.specialty then r.skill[7] = 0 end
        if not p.specialty then r.skill[16] = 1 end
        if not p.specialty then r.skill[14] = 1 end
        if not p.specialty then r.spell[62] = true end
    elseif e.hero == 121 then
        r.spell[41] = true
    elseif e.hero == 122 then
        r.skill[5] = 3
    elseif e.hero == 123 then
        r.machines[2] = true
    elseif e.hero == 124 then
        if not p.specialty then r.skill[17] = 1 end
    elseif e.hero == 128 then
        r.machines[0] = true
    elseif e.hero == 129 then
        if not p.estates and not p.estatesII and not p.neutral then r.skill[13] = 0 end
        if not p.estates and not p.estatesII and not p.neutral then r.skill[19] = 2 end
    elseif e.hero == 130 then
        r.machines[0] = true
    elseif e.hero == 131 then
        if p.neutral then r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 1,0,1,1 end
    elseif e.hero == 132 then
        r.skill[2] = 0
        if not p.specialty then r.skill[24] = 1 end
        if p.specialty then r.skill[22] = 2 end
    elseif e.hero == 133 then
        if not p.estates and not p.estatesII and not p.neutral then r.skill[13] = 0 end
        if not p.estates and not p.estatesII and not p.neutral then r.skill[23] = 1 end
    elseif e.hero == 136 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,2,3
        if not p.specialty then r.spell[2] = true end
    elseif e.hero == 137 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,2,3
    elseif e.hero == 138 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,2,3
    elseif e.hero == 139 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,2,3
        r.skill[7] = 0
    elseif e.hero == 140 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,2,3
        if not p.specialty then r.skill[14] = 2 end
        if not p.specialty then r.spell[2] = true end
    elseif e.hero == 141 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,2,3
    elseif e.hero == 142 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,2,3
    elseif e.hero == 143 then
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 0,0,2,3
        r.skill[7] = 0
    elseif e.hero == 144 then
        r.skill[6] = 1
        r.primary[0],r.primary[1],r.primary[2],r.primary[3] = 1,1,1,1
    end
end

local function bonus(e: api.LegacyBonus, r: api.LegacyBonusResult, setting: number)
    if api.profile.advanced_classes~=nil or not bit32.btest(setting, 2) then return end
    local p = e.policy
    if e.hero == 3 then
        r.gold += 300
        r.movement += 200
    elseif e.hero == 5 then
        if not p.specialty then r.gold += 200 end
    elseif e.hero == 6 then
        if not p.specialty then r.gold += 150 end
    elseif e.hero == 7 then
        if not p.specialty then r.gold += 250 end
    elseif e.hero == 10 then
        if not p.specialty then r.mana += 3 end
        if not p.specialty then r.gold += 150 end
    elseif e.hero == 11 then
        if not p.specialty then r.mana += 3 end
    elseif e.hero == 12 then
        if not p.specialty then r.gold += 250 end
    elseif e.hero == 13 then
        if not p.specialty then r.mana += 3 end
    elseif e.hero == 19 then
        if not p.specialty then r.gold += 200 end
    elseif e.hero == 24 then
        r.experience += 200
    elseif e.hero == 29 then
        if not p.specialty then r.mana += 3 end
        if not p.specialty then r.gold += 200 end
    elseif e.hero == 31 then
        if not p.specialty then r.gold += 200 end
    elseif e.hero == 33 then
        if not p.specialty then r.mana += 4 end
    elseif e.hero == 39 then
        if not p.specialty then r.gold += 100 end
    elseif e.hero == 43 then
        if not p.specialty then r.mana += 3 end
    elseif e.hero == 59 then
        if not p.specialty then r.mana += 3 end
    elseif e.hero == 63 then
        if not p.specialty then r.gold += 150 end
    elseif e.hero == 101 then
        if not p.specialty then r.gold += 200 end
    elseif e.hero == 121 then
        if not p.specialty then r.mana += 4 end
    elseif e.hero == 122 then
        r.gold += 300
        r.movement += 200
    elseif e.hero == 129 then
        if not p.specialty and not p.neutral then r.gold += 150 end
    elseif e.hero == 133 then
        if not p.specialty and not p.neutral then r.gold += 150 end
    elseif e.hero == 135 then
        if not p.specialty and not p.neutral and not p.learning then r.experience += 225 end
        if not p.specialty and not p.neutral and p.learning then r.experience += 150 end
    end
end

-- The names of the specialties stay, also where a specialty is another one now.
-- Only the texts of lines 507 to 535 change.
local function champion(e: api.Champion, r: api.ChampionResult, setting: number)
    if api.profile.advanced_classes~=nil or not bit32.btest(setting, 2) then return end
    local p = e.policy
    if e.hero == 17 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,16,16,17
            if not p.resistance and not p.resistanceII then r.detail = say(137019) end
        end
    elseif e.hero == 22 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,24,3,2,1
        end
    elseif e.hero == 34 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,31,32,33
            r.detail = say(137034)
        end
    elseif e.hero == 37 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,38,3,1,1
        end
    elseif e.hero == 49 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,52,3,3,0
        end
    elseif e.hero == 55 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,50,2,3,1
        end
    elseif e.hero == 64 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,58,58,59
            r.detail = say(137117)
        end
    elseif e.hero == 65 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,62,2,2,0
        end
    elseif e.hero == 67 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,60,3,3,3
            r.detail = say(137110)
        end
    elseif e.hero == 68 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,66,3,3,0
        end
    elseif e.hero == 76 then
        r.kind,r.target,r.alternate,r.upgrade = 6,56,56,57
        r.detail = say(137104)
    elseif e.hero == 77 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,64,64,65
            r.detail = say(137109)
        end
    elseif e.hero == 86 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,80,1,3,1
        end
    elseif e.hero == 96 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,91,94,95
            r.detail = say(137111)
        end
    elseif e.hero == 99 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,92,1,3,1
            r.detail = say(137113)
        end
    elseif e.hero == 108 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,88,88,89
            r.detail = say(137077)
        end
    elseif e.hero == 119 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,108,0,3,1
        end
    elseif e.hero == 132 then
        if not p.specialty and not p.neutral then
            r.kind,r.target = 0,24
            r.detail = say(137107)
        end
    elseif e.hero == 133 then
        if not p.specialty and not p.neutral then
            r.kind,r.target,r.alternate,r.upgrade = 6,113,113,125
            r.detail = say(137106)
        end
    elseif e.hero == 134 then
        if not p.specialty and not p.neutral then
            r.kind,r.target = 0,22
            r.detail = say(137105)
        end
    elseif e.hero == 135 then
        if not p.specialty and not p.neutral then
            -- Kalt's experience comes from his daily blessing. Keep his
            -- picture and description without assigning a resource index.
            r.kind,r.target = -1,-1
            r.detail = say(137115)
        end
    end
end

-- Lines 43 to 155, the notes of the right click on the portrait.
local always: {[number]: number} = {
    [3]=137001, [6]=137005, [8]=137009, [9]=137010, [10]=137011, [11]=137013, [14]=137018, [19]=137021,
    [23]=137024, [24]=137025, [25]=137026, [27]=137027, [29]=137029, [30]=137030, [32]=137032, [36]=137036,
    [40]=137041, [45]=137042, [46]=137043, [49]=137044, [54]=137045, [57]=137046, [59]=137047, [73]=137058,
    [76]=137059, [81]=137060, [85]=137063, [88]=137066, [91]=137067, [93]=137068, [97]=137071, [106]=137076,
    [118]=137078, [122]=137084, [123]=137085, [128]=137088, [130]=137090, [144]=137103,
}
-- Without and with the Hero Specialization Boost.
local plain: {[number]: number} = {
    [5]=137003, [7]=137007, [12]=137015, [31]=137031, [33]=137033, [34]=137034, [37]=137037, [39]=137039,
    [63]=137048, [64]=137049, [65]=137051, [67]=137052, [68]=137054, [72]=137056, [77]=137061, [86]=137064,
    [95]=137069, [96]=137070, [99]=137072, [101]=137074, [105]=137075, [108]=137077, [119]=137079,
    [120]=137081, [121]=137083, [124]=137086, [132]=137091,
}
local boosted: {[number]: number} = {
    [5]=137004, [7]=137008, [12]=137016, [34]=137035, [37]=137038, [39]=137040, [64]=137116, [65]=137050,
    [67]=137053, [68]=137055, [72]=137057, [77]=137062, [86]=137065, [99]=137073, [119]=137080,
    [121]=137082, [124]=137087, [132]=137092,
}
-- What follows the text of the hero.
local added: {[number]: number} = {[136]=137099, [139]=137100, [143]=137102}
local addedPlain: {[number]: number} = {[6]=137006, [10]=137012, [11]=137014, [140]=137101}

local function noteOf(h: number, p: api.FactionPolicy): number
    local noEstates = not p.estates and not p.estatesII
    local noResistance = not p.resistance and not p.resistanceII
    local own = not p.specialty and not p.neutral
    if h >= 136 and h <= 143 then return 137098 end
    if h == 4 and noEstates then return 137002 end
    if h == 13 and not p.eagle and not p.specialty then return 137017 end
    if h == 17 and noResistance then return if p.specialty then 137020 else 137019 end
    if h == 20 and noResistance then return 137022 end
    if h == 22 and noResistance then return 137023 end
    if h == 28 and not p.eagle then return 137028 end
    if h == 129 and noEstates and not p.neutral then return 137089 end
    if h == 131 and p.neutral then return 137118 end
    if h == 133 and own then return 137094 end
    if h == 133 and noEstates and not p.neutral then return 137093 end
    if h == 134 and own then return 137095 end
    if h == 135 and own then return if p.learning then 137097 else 137096 end
    return always[h] or (if p.specialty then boosted[h] else plain[h]) or 137000
end

local function hint(e: api.HeroNote, r: api.HeroNoteResult, setting: number)
    if api.profile.advanced_classes~=nil or not bit32.btest(setting, 2) then return end
    local h, p = e.hero, e.policy
    if h == 140 and not p.specialty then r.biography = say(137114) end
    if h == 129 and not p.neutral and not p.estates and not p.estatesII then r.biography = say(137108) end
    r.notice = say(noteOf(h, p))
    local more = added[h] or (if p.specialty then nil else addedPlain[h])
    if more then r.notice ..= say(more) end
end

local function recruits(e: api.Recruits, r: api.RecruitsResult, setting: number)
    if not bit32.btest(setting, 4) then return end
    if e.hero == 0 then
        r.unit[2],r.low[2],r.high[2] = 3,1,1
    elseif e.hero == 1 then
        r.unit[2],r.low[2],r.high[2] = 3,1,2
    elseif e.hero == 2 then
        r.unit[2],r.low[2],r.high[2] = 4,1,3
    elseif e.hero == 3 then
        r.unit[2],r.low[2],r.high[2] = 115,1,3
    elseif e.hero == 4 then
        r.unit[2],r.low[2],r.high[2] = 1,1,2
    elseif e.hero == 5 then
        r.unit[2],r.low[2],r.high[2] = 1,2,3
    elseif e.hero == 6 then
        r.unit[2],r.low[2],r.high[2] = 2,1,2
    elseif e.hero == 7 then
        r.unit[2],r.low[2],r.high[2] = 1,1,4
    elseif e.hero == 16 then
        r.unit[2],r.low[2],r.high[2] = 3,1,2
    elseif e.hero == 17 then
        r.unit[0],r.low[0],r.high[0] = 17,5,6
        r.unit[1],r.low[1],r.high[1] = 17,4,6
        r.unit[2],r.low[2],r.high[2] = 17,4,6
    elseif e.hero == 18 then
        r.unit[2],r.low[2],r.high[2] = 18,1,2
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 19 then
        r.unit[2],r.low[2],r.high[2] = 22,1,1
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 20 then
        r.unit[2],r.low[2],r.high[2] = 16,2,4
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 21 then
        r.unit[1],r.low[1],r.high[1] = 18,2,3
        r.unit[2],r.low[2],r.high[2] = 19,1,1
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 22 then
        r.unit[2],r.low[2],r.high[2] = 16,1,4
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 23 then
        r.unit[2],r.low[2],r.high[2] = 18,1,1
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 24 then
        r.unit[2],r.low[2],r.high[2] = -1,0,0
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 25 then
        r.unit[2],r.low[2],r.high[2] = -1,0,0
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 26 then
        r.unit[2],r.low[2],r.high[2] = -1,0,0
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 27 then
        r.unit[2],r.low[2],r.high[2] = -1,0,0
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 28 then
        r.unit[2],r.low[2],r.high[2] = -1,0,0
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 29 then
        r.unit[2],r.low[2],r.high[2] = -1,0,0
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 30 then
        r.unit[2],r.low[2],r.high[2] = -1,0,0
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 31 then
        r.unit[2],r.low[2],r.high[2] = -1,0,0
        r.unit[0],r.low[0],r.high[0] = 14,13,17
    elseif e.hero == 34 then
        r.unit[2],r.low[2],r.high[2] = 33,1,1
    elseif e.hero == 64 then
        r.unit[0],r.low[0],r.high[0] = 59,4,5
        r.unit[1],r.low[1],r.high[1] = 59,4,5
        r.unit[2],r.low[2],r.high[2] = 59,4,5
    elseif e.hero == 71 then
        r.unit[1],r.low[1],r.high[1] = -1,0,0
        r.unit[2],r.low[2],r.high[2] = -1,0,0
    elseif e.hero == 87 then
        r.unit[1],r.low[1],r.high[1] = -1,0,0
        r.unit[2],r.low[2],r.high[2] = -1,0,0
    elseif e.hero == 112 then
        r.unit[1],r.low[1],r.high[1] = 98,10,15
        r.unit[2],r.low[2],r.high[2] = 98,10,15
    elseif e.hero == 114 then
        r.unit[0],r.low[0],r.high[0] = 100,4,5
        r.unit[1],r.low[1],r.high[1] = 100,3,5
        r.unit[2],r.low[2],r.high[2] = 101,1,1
    elseif e.hero == 122 then
        r.unit[2],r.low[2],r.high[2] = 115,1,3
    end
end

return table.freeze({prepare=prepare,bonus=bonus,champion=champion,hint=hint,recruits=recruits})
