--!strict
--@library
-- WoG 50. Only replace fields mentioned by the option.
local api = require("./api")

local function change(e: api.Creature, r: api.CreatureResult)
    local id = e.id
    if id == 2 then
        r.attack = 7
        r.defense = 4
    elseif id == 3 then
        r.attack = 7
        r.defense = 5
    elseif id == 4 then
        r.maxDamage = 7
    elseif id == 5 then
        r.hitPoints = 30
        r.maxDamage = 7
        r.cost[6] = 275
    elseif id == 13 then
        r.cost[5] = 2
    elseif id == 16 then
        r.minDamage = 3
    elseif id == 17 then
        r.defense = 8
        r.minDamage = 3
    elseif id == 19 then
        r.defense = 6
    elseif id == 21 then
        r.attack = 10
        r.cost[6] = 300
    elseif id == 25 then
        r.attack = 16
        r.defense = 15
        r.cost[6] = 1000
    elseif id == 26 then
        r.speed = 12
        r.cost[6] = 2500
    elseif id == 30 then
        r.hitPoints = 20
        r.defense = 8
        r.morale = false
    elseif id == 31 then
        r.hitPoints = 20
        r.defense = 10
        r.morale = false
    elseif id == 33 then
        r.defense = 12
    elseif id == 36 then
        r.hitPoints = 45
        r.cost[6] = 600
    elseif id == 37 then
        r.hitPoints = 50
        r.attack = 13
        r.defense = 13
        r.cost[6] = 750
    elseif id == 40 then
        r.hitPoints = 200
        r.speed = 8
        r.cost[6] = 2500
    elseif id == 42 then
        r.flying = true
    elseif id == 43 then
        r.flying = true
    elseif id == 44 then
        r.hitPoints = 15
        r.speed = 6
    elseif id == 45 then
        r.hitPoints = 15
        r.speed = 8
    elseif id == 47 then
        r.minDamage = 4
    elseif id == 49 then
        r.attack = 12
        r.defense = 12
        r.cost[6] = 300
    elseif id == 50 then
        r.minDamage = 8
        r.maxDamage = 14
        r.twice = true
    elseif id == 51 then
        r.hitPoints = 50
        r.attack = 14
        r.defense = 14
        r.minDamage = 8
        r.maxDamage = 14
        r.twice = true
    elseif id == 54 then
        r.hitPoints = 175
    elseif id == 55 then
        r.hitPoints = 225
    elseif id == 59 then
        r.attack = 6
        r.defense = 6
    elseif id == 60 then
        r.hitPoints = 20
    elseif id == 61 then
        r.hitPoints = 20
        r.attack = 8
        r.defense = 8
        r.cost[6] = 250
    elseif id == 68 then
        r.defense = 20
        r.cost[6] = 2000
    elseif id == 69 then
        r.attack = 22
        r.defense = 20
        r.cost[6] = 3500
    elseif id == 72 then
        r.hitPoints = 15
    elseif id == 73 then
        r.hitPoints = 15
    elseif id == 74 then
        r.cost[6] = 275
    elseif id == 75 then
        r.cost[6] = 300
    elseif id == 76 then
        r.hitPoints = 30
        r.shots = 6
        r.cost[6] = 350
    elseif id == 77 then
        r.hitPoints = 35
        r.shots = 12
        r.cost[6] = 400
    elseif id == 80 then
        r.maxDamage = 22
        r.speed = 8
    elseif id == 81 then
        r.hitPoints = 90
        r.defense = 16
        r.maxDamage = 22
        r.cost[6] = 1100
    elseif id == 82 then
        r.hitPoints = 200
        r.cost[6] = 2700
    elseif id == 86 then
        r.hitPoints = 12
    elseif id == 87 then
        r.hitPoints = 12
        r.cost[6] = 150
    elseif id == 88 then
        r.noMeleePenalty = true
    elseif id == 89 then
        r.attack = 9
        r.defense = 6
        r.cost[6] = 200
        r.noMeleePenalty = true
    elseif id == 93 then
        r.hitPoints = 75
        r.cost[6] = 850
    elseif id == 95 then
        r.hitPoints = 80
    elseif id == 96 then
        r.attack = 16
        r.defense = 18
        r.cost[6] = 2000
    elseif id == 97 then
        r.attack = 18
        r.defense = 22
        r.cost[6] = 4000
    elseif id == 99 then
        r.hitPoints = 7
    elseif id == 100 then
        r.hitPoints = 15
    elseif id == 106 then
        r.hitPoints = 40
        r.cost[6] = 350
    elseif id == 107 then
        r.hitPoints = 50
        r.cost[6] = 425
    elseif id == 108 then
        r.hitPoints = 75
    elseif id == 109 then
        r.hitPoints = 90
        r.cost[6] = 1200
    elseif id == 112 then
        r.flying = true
    elseif id == 113 then
        r.maxDamage = 10
    elseif id == 114 then
        r.minDamage = 5
        r.maxDamage = 8
    elseif id == 115 then
        r.minDamage = 4
        r.maxDamage = 6
    elseif id == 120 then
        r.speed = 5
        r.cost[6] = 900
        r.flying = true
    elseif id == 121 then
        r.hitPoints = 90
        r.speed = 6
        r.cost[6] = 1300
        r.flying = true
    elseif id == 123 then
        r.defense = 12
        r.minDamage = 4
        r.maxDamage = 6
        r.cost[6] = 350
    elseif id == 125 then
        r.attack = 12
        r.defense = 12
        r.cost[6] = 450
    elseif id == 127 then
        r.attack = 10
        r.defense = 10
        r.cost[6] = 300
        r.flying = true
    elseif id == 129 then
        r.minDamage = 5
        r.maxDamage = 8
    elseif id == 130 then
        r.growth = 1
        r.cost[6] = 2000
    elseif id == 131 then
        r.defense = 21
        r.speed = 20
        r.growth = 1
        r.cost[6] = 3000
    elseif id == 133 then
        r.morale = false
    elseif id == 134 then
        r.attack = 26
        r.defense = 26
        r.minDamage = 40
        r.maxDamage = 60
        r.cost[6] = 12000
    elseif id == 135 then
        r.maxDamage = 75
    elseif id == 136 then
        r.maxDamage = 16
    elseif id == 137 then
        r.low = 10
        r.high = 16
        r.town = 1
    elseif id == 139 then
        r.hitPoints = 2
    elseif id == 140 then
        r.hitPoints = 25
        r.attack = 7
        r.defense = 7
        r.minDamage = 3
        r.maxDamage = 7
        r.cost[6] = 200
        r.tier = 2
        r.town = 6
    elseif id == 141 then
        r.hitPoints = 40
        r.attack = 8
        r.defense = 10
        r.minDamage = 5
        r.maxDamage = 10
        r.tier = 3
        r.town = 4
    elseif id == 142 then
        r.attack = 10
        r.minDamage = 4
        r.speed = 8
        r.cost[6] = 250
    elseif id == 143 then
        r.hitPoints = 15
        r.cost[6] = 125
    elseif id == 144 then
        r.cost[6] = 550
        r.town = 7
    elseif id == 150 then
        r.speed = 19
        r.cost[6] = 20000
        r.cost[5] = 15
        r.freeAttack = false
        r.mindImmune = true
    elseif id == 151 then
        r.attack = 37
        r.defense = 37
        r.speed = 17
        r.cost[6] = 16000
        r.cost[4] = 15
    elseif id == 152 then
        r.attack = 34
        r.defense = 34
        r.cost[6] = 20000
        r.cost[5] = 15
    elseif id == 153 then
        r.hitPoints = 450
        r.attack = 36
        r.defense = 38
        r.speed = 18
        r.cost[6] = 18000
        r.cost[1] = 15
    elseif id == 154 then
        r.minDamage = 50
        r.attack = 32
        r.defense = 38
        r.speed = 15
        r.cost[6] = 14000
        r.cost[1] = 10
    elseif id == 155 then
        r.attack = 35
        r.defense = 35
        r.speed = 16
        r.cost[6] = 16000
        r.cost[3] = 15
    elseif id == 156 then
        r.attack = 26
        r.defense = 32
        r.speed = 10
        r.cost[6] = 16000
        r.cost[4] = 10
        r.flying = false
    elseif id == 157 then
        r.attack = 28
        r.defense = 30
        r.minDamage = 40
        r.maxDamage = 70
        r.speed = 8
        r.cost[6] = 14000
        r.cost[3] = 10
    elseif id == 158 then
        r.attack = 33
        r.defense = 33
        r.cost[6] = 10000
        r.cost[1] = 10
    elseif id == 159 then
        r.hitPoints = 10
        r.attack = 6
        r.defense = 6
        r.minDamage = 2
        r.maxDamage = 4
        r.cost[6] = 350
        r.town = 4
        r.fireImmune = false
        r.undead = true
    elseif id == 164 then
        r.hitPoints = 80
        r.attack = 16
        r.defense = 11
        r.minDamage = 15
        r.maxDamage = 25
        r.speed = 7
        r.town = 8
        r.fireImmune = false
    elseif id == 165 then
        r.hitPoints = 100
        r.attack = 12
        r.defense = 18
        r.minDamage = 10
        r.maxDamage = 18
        r.town = 8
        r.fireImmune = false
    elseif id == 166 then
        r.hitPoints = 70
        r.attack = 15
        r.defense = 13
        r.minDamage = 8
        r.maxDamage = 28
        r.speed = 8
        r.town = 8
        r.fireImmune = false
    elseif id == 167 then
        r.hitPoints = 90
        r.attack = 14
        r.defense = 15
        r.minDamage = 12
        r.maxDamage = 20
        r.speed = 6
        r.town = 8
        r.fireImmune = false
    elseif id == 168 then
        r.speed = 10
        r.wide = true
        r.flying = true
        r.alive = true
        r.king = true
        r.twice = true
        r.dragon = true
        r.breath = false
    elseif id == 169 then
        r.cost[6] = 700
        r.town = 0
        r.twice = true
    elseif id == 170 then
        r.hitPoints = 30
        r.defense = 15
        r.minDamage = 10
        r.maxDamage = 16
        r.shots = 24
        r.tier = 4
        r.town = 2
        r.cost[6] = 750
        r.mindImmune = true
    elseif id == 171 then
        r.hitPoints = 25
        r.attack = 16
        r.defense = 12
        r.maxDamage = 12
        r.shots = 12
        r.tier = 4
        r.town = 5
        r.cost[6] = 750
    elseif id == 172 then
        r.attack = 18
        r.defense = 16
        r.minDamage = 20
        r.maxDamage = 25
        r.town = 3
        r.alive = true
    elseif id == 192 then
        r.hitPoints = 20
        r.defense = 7
        r.cost[6] = 300
        r.noMeleePenalty = true
    elseif id == 193 then
        r.maxDamage = 13
    end
end

local labels: {[number]: string} = {
    [2] = "{at+ de+}",
    [3] = "Shoots twice.\n{at+ de+}",
    [4] = "Retaliates twice.\n{dh+}",
    [5] = "Unlimited retaliations.\n{hp+ dh+}",
    [11] = "Jousting bonus.\n{Shield.}",
    [12] = "Hates Devils.\n{Prot Water.}",
    [13] = "+1 morale. Resurrects allies. Hates Devils. {Prot Water.}",
    [16] = "20% magic resistance.\n{dl+}",
    [17] = "40% magic resistance.\n{Slayer. de+ dl+}",
    [19] = "Shoots twice.\n{de+}",
    [21] = "Magic damper.\n{Air Shield. at+}",
    [24] = "Resistance aura. Blinding attack.\n{Magic Mirror.}",
    [25] = "Resistance aura. Blinding attack.\n{Magic Mirror. at+ de+}",
    [26] = "Immune to spell levels 1-3.\n{Poison attack. sp+}",
    [27] = "Immune to spell levels 1-4.\n{Petrify attack.}",
    [30] = "{No morale.}\n{hp+ de+}",
    [31] = "{No morale.}\n{hp+ de+}",
    [33] = "Damage from spells reduced 75%.\n{de+}",
    [36] = "Hates Efreet.\n{hp+}",
    [37] = "Spellcaster: Random benefit. Hates Efreet. {hp+ at+ de+}",
    [40] = "Mind immune. {Lightning attack.}\n{Prot Air. hp+ sp+}",
    [41] = "No melee penalty. Mind immune. Hates Black Dragons. {Prot Air}",
    [42] = "{Flying}",
    [43] = "Magic channel.\n{Flying}",
    [44] = "{hp+ sp+}",
    [45] = "Fireball attack.\n{hp+ sp+}",
    [47] = "3-headed attack. Enemies cannot retaliate.\n{dl+}",
    [49] = "{at+ de+}",
    [50] = "{Strikes twice.}\n{dl- dh-}",
    [51] = "Summons demons. {Strikes twice.}\n{at+ de+ dl- dh-}",
    [54] = "-1 luck. No retal. Hates Angels. {True Teleport. Prot Fire. hp+}",
    [55] = "-1 luck. No retal. Hates Angels. {True Teleport. Prot Fire. hp+}",
    [58] = "Undead. {Disease.}",
    [59] = "Undead. Disease.\n{at+ de+}",
    [60] = "Undead. Regenerating. \n{Paralyzing attack. hp+}",
    [61] = "Undead. Regenerating. Drains enemy mana.\n{Paralyzing attack. hp+}",
    [68] = "Undead.  -1 to enemy morale. {Sorrow attack (burns retal). de+}",
    [69] = "Undead.  -1 to enemy morale.  Can Age. {Ethereal at+ de+}",
    [72] = "Strike and return.\n{hp+}",
    [73] = "Strike and return. No enemy retaliation. {hp+}",
    [74] = "No melee penalty.\n{Weakness shot.}",
    [75] = "No melee penalty.\n{Weakness shot.}",
    [76] = "No melee penalty. Stone gaze. {hp+ sh+}",
    [77] = "No melee penalty. Stone gaze. {hp+ sh+}",
    [80] = "{Paralyzing venom.}{dh+ sp+}",
    [81] = "Paralyzing venom.\n{hp+ de+ dh+}",
    [82] = "Immune to spell levels 1-3.\n{Fireball attack. hp+}",
    [83] = "Immune to spell levels 1-5. Hates Titans. {Acid attack.}",
    [86] = "{hp+}",
    [87] = "Strikes twice.\n{hp+}",
    [88] = "{No melee penalty.}",
    [89] = "{No melee penalty.}\n{at+ de+}",
    [93] = "Lightning strike. {Prot Air.}\n{hp+}",
    [95] = "Attacks siege walls.\n{hp+}",
    [96] = "Ignores 40% Defense. {2 Retals.}\n{Protection from Earth. at- de+}",
    [97] = "Ignores {40%} Defense. {2 Retals.}\n{Protection from Earth. at+ de+}",
    [99] = "{hp+}",
    [100] = "{Diseased arrows. hp+}",
    [101] = "{Diseased arrows}",
    [106] = "Petrifying attack.\n{hp+}",
    [107] = "Petrifying attack.\n{hp+}",
    [108] = "{Caustic Venom.}\n{hp+}",
    [109] = "Poisonous.\n{hp+}",
    [110] = "Attacks all adjacent enemies. No retaliation. {Heals.}",
    [111] = "Attacks all adjacent enemies. No retaliation. {Heals. at+ de+}",
    [112] = "Meteor immune. Lightning:x2. {Flying.}  {Autocaster.}",
    [113] = "Lightning immune. Meteor shower:x2. {Autocaster.} {dh+}",
    [114] = "Fire immune. Ice:x2.\n{Autocaster. dl+ dh+}",
    [115] = "Ice immune. Fire:x2.\n{Autocaster.} {dl+ dh-}",
    [120] = "Radius attack. No retaliation. Mind spell immunity. {Flying.}",
    [121] = "Radius attack. No retaliation. Spell immunity. {Flying. hp+}",
    [123] = "Ice immune. Fire:x2.\n{Autocaster.} {de+ dl+ dh-}",
    [125] = "Lightning immune. Meteor:x2. {Autocaster. at+ de+}",
    [127] = "Meteor immune. Lightning:x2. {Flying. Autocaster. at+ de+}",
    [129] = "Fire immune. Ice:x2.\n{Autocaster. dl+ dh+}",
    [130] = "Breath attack.  Fire spell immunity.  {Fire Shield.}",
    [131] = "Breath attack.  Fire spell immunity.  Rebirth. {Fire Shield. sp-}",
    [132] = "Immune to spell levels 1-3. Fear.\n{Ice Bolt attack.}",
    [133] = "Crystal generation.\n{Magic Arrow attack}",
    [134] = "Offensive spell caster.\n{at+ de+ dl+ dh+}",
    [135] = "Spits Acid. {Retaliates twice.} {dh+}",
    [136] = "No melee penalty. Group spell caster.\n{dh+}",
    [139] = "{hp+}",
    [140] = "{Can Frenzy.}\n{hp+ at+ de+ dl+ dh+ L3}",
    [141] = "Undead. {Curses attackers.  L4} {Fire:x2 hp+ at+ de+ dl+ dh+}",
    [142] = "Desert guide.\n{Immune to Slow.} {at+ dl+ sp+}",
    [143] = "Spying. {Retaliates twice.}\n{hp+}",
    [144] = "{Regenerates lost units.}",
    [150] = "+2 morale. Resurrect x2. No Fear {Mind Immune. Prot Water. sp+}",
    [151] = "Spell immunity. Fearless. Can blind. +1 Gem/day. {at+ de+ sp+}",
    [152] = "Shoot twice. Fearless. Air shield. Thunderclap. {Prot Air. at+ de+}",
    [153] = "-2 luck. Petrify. No retal. {Prot} {Fire. Teleport. at+ de+ hp+ sp+}",
    [154] = "Undead. -2 enemy morale. Drains life. Age. {at+ de+ dl+ sp+}",
    [155] = "Spell immunity. Fear. Gets back. Fearless. Darkness. {at+ de+ sp+}",
    [156] = "Ignores {40%} Defense. {3 Retals.} +2 luck. {Prot Earth. at+ de+ sp+}",
    [157] = "Radius att. Acid. Regeneration. Fearless. {at+ de+ dl+ dh+ sp+}",
    [158] = "Fire immunity. Slayer. Rebirth always. Fire Shield. {at+ de+}",
    [159] = "Creates Ghosts. {Daily losses.} {Magic:x2 hp+ at- de- dl+ dh+ sp-}",
    [164] = "Elemental. Prot Fire.\n{hp+ at+ de- dl+ dh+ sp+}",
    [165] = "Elemental. Prot Earth.\n{hp+ AT- de+ dh+}",
    [166] = "Elemental. Prot Air.\n{at+ de+ dl- dh+ sp+}",
    [167] = "Elemental. Prot Water.\n{hp+ at+ de+ dl+ dh+ sp+}",
    [168] = "{Strikes twice. Retaliates twice.} {Alive. sp+}",
    [169] = "Magic Mirror. Fearless. No melee penalty. {Shoots twice.}",
    [170] = "Air shield. {Mind Immune. Dispel} {arrows. hp+ de+ dl+ dh+ sh- L5}",
    [171] = "Fire shield. {Explosive arrows.} {hp+ at+ de+ dh+ sh- L5}",
    [172] = "Death stare breath. No fear. Mind immune. {at+ de+ dl+ dh+}",
    [192] = "Shoots twice. Merry. No Melee Penalty.\n{hp+ de+}",
}

local function description(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and labels[e.id] then r.text = labels[e.id] end
end

return {change=change, description=description}
