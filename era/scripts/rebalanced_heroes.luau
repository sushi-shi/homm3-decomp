--!strict
--@library
-- WoG 198 and 199. Hero-specific changes and the corresponding English notices.
local api = require("./api")

local function prepare(e: api.HeroStart, r: api.HeroStartResult, setting: number)
    if api.profile.advanced_classes~=nil or not bit32.btest(setting, 2) then return end
    local p = e.policy
    if e.hero == 3 then
        r.skill[5] = 3
    elseif e.hero == 4 then
        if not p.resistanceII and not p.estates then r.skill[13] = 2 end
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
        if not p.specialty and not p.estates and not p.estatesII then r.skill[11] = 3 end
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
        if not p.eagle then r.spell[11] = true end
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
        if not p.specialty then r.movement += 200 end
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

local function champion(e: api.Champion, r: api.ChampionResult, setting: number)
    if api.profile.advanced_classes~=nil or not bit32.btest(setting, 2) then return end
    local p = e.policy
    if e.hero == 17 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,16,16,17
            r.title,r.detail = "Dwarves","Ufretin starts with an extra level of Resistance because this secondary skill is quite weak normally.  He also starts with the ability to upgrade Dwarves to Battle Dwarves instead of his standard Dwarf specialty."
        end
    elseif e.hero == 22 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,24,3,2,1
            r.title,r.detail = "Unicorns","Unicorns gain +3 Attack, +2 Defense and +1 Damage."
        end
    elseif e.hero == 34 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,31,32,33
            r.title,r.detail = "Golems","Josephine starts with the ability to upgrade Obsidian Gargoyles and Stone Golems to Iron Golems."
        end
    elseif e.hero == 37 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,38,3,1,1
            r.title,r.detail = "Nagas","Nagas gain +3 Attack, +1 Defense and +1 Damage."
        end
    elseif e.hero == 49 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,52,3,3,0
            r.title,r.detail = "Efreet","Efreet gain +3 Attack, +3 Defense and +0 Damage."
        end
    elseif e.hero == 55 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,50,2,3,1
            r.title,r.detail = "Pit Fiends","Pit Fiends gain +2 Attack, +3 Defense and +1 Damage."
        end
    elseif e.hero == 64 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,58,58,59
            r.title,r.detail = "Walking Dead","Straker can now upgrade Walking Dead into Zombies."
        end
    elseif e.hero == 65 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,62,2,2,0
            r.title,r.detail = "Vampires","Vampires gain +2 Attack, +2 Defense and +0 Damage."
        end
    elseif e.hero == 67 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,60,3,3,3
            r.title,r.detail = "Wights","Charna gives +3AS, +3DS and +3 Dmg. to Wights/Wraiths."
        end
    elseif e.hero == 68 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,66,3,3,0
            r.title,r.detail = "Black Knights","Black Knights gain +3 Attack, +3 Defense and +0 Damage."
        end
    elseif e.hero == 76 then
        r.kind,r.target,r.alternate,r.upgrade = 6,56,56,57
        r.title,r.detail = "Skeletons","Thant's New Specialty: Can Upgrade Skeletons into Skeleton Warriors."
    elseif e.hero == 77 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,64,64,65
            r.title,r.detail = "Liches","Xsi's New Specialty: Can Upgrade Liches into Power Liches."
        end
    elseif e.hero == 86 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,80,1,3,1
            r.title,r.detail = "Manticores","Manticores gain +1 Attack, +3 Defense and +1 Damage."
        end
    elseif e.hero == 96 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,91,94,95
            r.title,r.detail = "Cyclopes","Yog's New Specialty: Can Upgrade Ogre-Magi & Cyclopes into Cyclops Kings."
        end
    elseif e.hero == 99 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,92,1,3,1
            r.title,r.detail = "Rocs","Shiva gives +1 AS, +3 DS and +1 Dmg. to Rocs/Thunderbirds."
        end
    elseif e.hero == 108 then
        if not p.specialty then
            r.kind,r.target,r.alternate,r.upgrade = 6,88,88,89
            r.title,r.detail = "Orcs","Zubin's New Specialty: Can Upgrade Orcs into Orc Chieftains."
        end
    elseif e.hero == 119 then
        if not p.specialty then
            r.kind,r.target,r.attack,r.defense,r.damage = 4,108,0,3,1
            r.title,r.detail = "Hydras","Hydras gain +0 Attack, +3 Defense and +1 Damage."
        end
    elseif e.hero == 132 then
        if not p.specialty and not p.neutral then
            r.kind,r.target = 0,24
            r.title,r.detail = "Intelligence","Monere receives a 5% per level bonus to his Intelligence percentage."
        end
    elseif e.hero == 133 then
        if not p.specialty and not p.neutral then
            r.kind,r.target,r.alternate,r.upgrade = 6,113,113,125
            r.title,r.detail = "Elementals","Erdamon's New Specialty: Can Upgrade Earth into Magma Elementals."
        end
    elseif e.hero == 134 then
        if not p.specialty and not p.neutral then
            r.kind,r.target = 0,22
            r.title,r.detail = "Offense","Fiur receives a 5% per level bonus to his Offense percentage."
        end
    elseif e.hero == 135 then
        if not p.specialty and not p.neutral then
            r.kind,r.target = -1,-1
            r.title,r.detail = "Experience","Kalt receives bonus experience each day as his specialty."
        end
    end
end

local function hint(e: api.HeroNote, r: api.HeroNoteResult, setting: number)
    if api.profile.advanced_classes~=nil or not bit32.btest(setting, 2) then return end
    local p = e.policy
    r.notice = "No abilities have been changed by Rebalanced Hero Abilities."
    if e.hero == 140 and not p.specialty then r.biography = "At an early age, Inteus' mastery of fire earned him a spot with a troupe of entertainers.  Some believed he was the son of a Fire Elemental.  One night, he felt a calling and left his profession.  Now he serves the Conflux." end
    if e.hero == 129 and not p.neutral and not p.estates and not p.estatesII then r.biography = "Living around the Erathian Capitol for many years Thunar learned extensive skills.  Her curiosity and respect of mortals gained her a place in the Conflux." end
    if e.hero == 3 then
        r.notice = "Sylvia starts with Expert Navigation (boosted from Basic) and two blessings, 300 gold/day and 200 movement/day (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)."
    elseif e.hero == 4 then
        if not p.estates and not p.estatesII then r.notice = "Lord Haart the Knight starts with Adv. Estates as long as no Estates scripts are active." end
    elseif e.hero == 5 then
        if not p.specialty then r.notice = "As well as her standard Swordsman/Crusader specialty, Sorsha gets a 200 gold/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Sorsha starts with the Hero Specialization Boost's Swordsman/Crusader specialty as shown by right-clicking on the specialty icon)." end
    elseif e.hero == 6 then
        r.notice = "As well as his standard Ballista specialty, Christian starts with +1 Attack and -1 Defense (so the Ballista does more damage)."
        if not p.specialty then r.notice ..= " " .. "Christian also starts with a 150 gold/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
    elseif e.hero == 7 then
        if not p.specialty then r.notice = "As well as her standard Cavalier/Champion specialty, Tyris gets a 250 gold/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Tyris starts with the Hero Specialization Boost's Cavalier/Champion specialty as shown by right-clicking on the specialty icon)." end
    elseif e.hero == 8 then
        r.notice = "Rion always starts with a First Aid Tent."
    elseif e.hero == 9 then
        r.notice = "Adela starts with Leadership instead of Diplomacy."
    elseif e.hero == 10 then
        r.notice = "Cuthbert starts with Water Magic instead of Estates."
        if not p.specialty then r.notice ..= " " .. "He also starts with two blessings, 3 extra mana/day and 150 gold/day, as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
    elseif e.hero == 11 then
        r.notice = "Due to her bio, and also because her specialty is quite weak, Adelaide starts with Advanced Water Magic instead of Advanced Wisdom."
        if not p.specialty then r.notice ..= " " .. "She also starts with Visions and Cure and a 3 extra mana/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
    elseif e.hero == 12 then
        if not p.specialty then r.notice = "As well as his standard Monk/Zealot specialty, Ingham starts with a 250 gold/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Ingham starts with the Hero Specialization Boost's Monk/Zealot specialty as shown by right-clicking on the specialty icon)." end
    elseif e.hero == 13 then
        if not p.eagle and not p.specialty then r.notice = "Sanya starts with Expert Eagle Eye and a 3 extra mana/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
    elseif e.hero == 14 then
        r.notice = "Loynis starts with 1 less primary skill point because he starts with Prayer."
    elseif e.hero == 17 then
        if not p.resistance and not p.resistanceII and not p.specialty then r.notice = "Ufretin starts with an extra level of Resistance because this secondary skill is quite weak normally.  He also starts with the ability to upgrade Dwarves to Battle Dwarves instead of his standard Dwarf specialty." end
        if not p.resistance and not p.resistanceII and p.specialty then r.notice = "Ufretin starts with an extra level of Resistance because this secondary skill is quite weak normally." end
    elseif e.hero == 19 then
        r.notice = "Ryland starts with an extra level of Leadership instead of one level of Diplomacy and one of Leadership."
    elseif e.hero == 20 then
        if not p.resistance and not p.resistanceII then r.notice = "Thorgrim starts with an extra level of Resistance because this secondary skill is quite weak normally." end
    elseif e.hero == 22 then
        if not p.resistance and not p.resistanceII then r.notice = "Clancy starts with an extra level of Resistance because by itself it is normally quite weak." end
    elseif e.hero == 23 then
        r.notice = "Kyrre starts with 2 less primary skill points because the Logistics specialty is one of the most powerful."
    elseif e.hero == 24 then
        r.notice = "Coronius starts with a 200 experience/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)."
    elseif e.hero == 25 then
        r.notice = "Uland starts with Adv. Water Magic and Bas. Wisdom instead of Adv. Wisdom and Bas. Ballistics)."
    elseif e.hero == 27 then
        r.notice = "Gem starts with Bless instead of Summon Boat, so it doesn't break some maps. =)  Also making sure that Gem starts with a First Aid Tent."
    elseif e.hero == 28 then
        if not p.eagle then r.notice = "Malcom starts with Expert Eagle Eye." end
    elseif e.hero == 29 then
        r.notice = "Melodia starts with Basic Wisdom and Air Magic instead of Basic Wisdom and Basic Luck."
    elseif e.hero == 30 then
        r.notice = "Alagar starts with Basic Water Magic, and Visions and Cure (see his bio - matches learning with Vori elves =)."
    elseif e.hero == 31 then
        if not p.specialty then r.notice = "Aeris starts with a 200 gold/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
    elseif e.hero == 32 then
        r.notice = "No change by Rebalanced Hero Abilities (Piquedram starts with the Hero Specialization Boost's Stone/Obsidian Gargoyle specialty as shown by right-clicking on the specialty icon)."
    elseif e.hero == 33 then
        if not p.specialty then r.notice = "Thane starts with 4 extra mana/day (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
    elseif e.hero == 34 then
        if not p.specialty then r.notice = "Josephine starts with the ability to upgrade Obsidian Gargoyles and Stone Golems to Iron Golems." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Josephine starts with the Hero Specialization Boost's Stone/Iron Golems specialty as shown by right-clicking on the specialty icon)." end
    elseif e.hero == 36 then
        r.notice = "Torosar starts with Artillery instead of Mysticism.  Torosar always starts with a Ballista."
    elseif e.hero == 37 then
        if not p.specialty then r.notice = "Fafner gives +3 AS, +1 DS and +1 Dmg. to Nagas/Naga Queens." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Fafner starts with the Hero Specialization Boost's Naga/N.Queens specialty as shown by right-clicking on the specialty icon)." end
    elseif e.hero == 39 then
        if not p.specialty then r.notice = "In addition to her standard Genie/Master Genie specialty, Iona gets a 100 gold/day blessing." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Iona starts with the Hero Specialization Boost's Genie/Master Genie specialty as shown by right-clicking on the specialty icon)." end
    elseif e.hero == 40 then
        r.notice = "Astral has Basic Wisdom and Air Magic instead of Advanced Wisdom.  Astral also starts with Lightning Bolt."
    elseif e.hero == 45 then
        r.notice = "Solmyr starts with Advanced Wisdom instead of Basic Wisdom and Basic Sorcery."
    elseif e.hero == 46 then
        r.notice = "Cyra starts with Leadership instead of Diplomacy."
    elseif e.hero == 49 then
        r.notice = "Rashka starts with Offense instead of Scholar, more in keeping with his bio."
    elseif e.hero == 54 then
        r.notice = "Pyre now starts with Advanced Artillery instead of Basic Logistics and Basic Artillery (No starting Logistics except for Logistics specialists)."
    elseif e.hero == 57 then
        r.notice = "Xyron starts with Fire Magic since he delights with everything to do with fire and lava.  He also starts with Magic Arrow."
    elseif e.hero == 59 then
        r.notice = "Olema now starts with Water Magic and Leadership (instead of Ballistics and Wisdom) and a 3 extra mana/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)."
    elseif e.hero == 63 then
        if not p.specialty then r.notice = "Xarfax starts with Adv. Wisdom and Leadership.  Xarfax also starts with Magic Arrow and Visions and a 150 gold/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
    elseif e.hero == 64 then
        if not p.specialty then r.notice = "Instead of his standard Walking Dead specialty, Straker starts with the ability to upgrade Walking Dead into Zombies." end
        if p.specialty then r.notice = "No changes from Rebalancing Hero Abilities (Straker starts with the Hero Specialization Boost's Walking Dead/Zombie specialty as shown by left- or right-clicking on the specialty icon)." end
    elseif e.hero == 65 then
        if p.specialty then r.notice = "Vokial starts with +1 Attack and -1 Defense for the Ballista effect.  (Vokial also starts with the Hero Specialization Boost's Vampire/Vampire Lord specialty as shown by right-clicking on the specialty icon)." end
        if not p.specialty then r.notice = "Vokial starts with +1 Attack and -1 Defense for the Ballista effect." end
    elseif e.hero == 67 then
        if not p.specialty then r.notice = "Charna gives +3AS, +3DS and +3 Dmg. to Wights/Wraiths." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Charna starts with the Hero Specialization Boost's Wight/Wraith specialty as shown by right-clicking on the specialty icon)." end
    elseif e.hero == 68 then
        if not p.specialty then r.notice = "Tamika gives +3AS and +3DS to Black Knights/Dread Knights." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Tamika starts with the Hero Specialization Boost's Black Knight/Dread Knight specialty as shown by right-clicking on the specialty icon)." end
    elseif e.hero == 72 then
        if not p.specialty then r.notice = "Septienna starts with Necromancy & Earth Magic instead of Basic Necromancy and Basic Scholar.  She also starts with Visions and Force Field." end
        if p.specialty then r.notice = "Septienna starts with Force Field, Visions and Disrupting Ray spell." end
    elseif e.hero == 73 then
        r.notice = "Aislinn starts with 2 less primary skill points because she starts with a powerful L4 spell."
    elseif e.hero == 76 then
        r.notice = "Instead of Thant's Animate Dead specialty, Thant has the unique ability to Upgrade Skeletons to Skeleton Warriors.  This is a replacement for his Animate Dead spell and specialty - which proved to be *extremely* powerful when Commanders are turned on and the hero had a Soul Eater Commander with maxed Magic Power."
    elseif e.hero == 77 then
        if not p.specialty then r.notice = "Instead of her Stone Skin specialty, Xsi can now Upgrade Liches into Power Liches, and she also starts with +1DS & -1AS, reflecting her \"ability to resist physical damage\" as a Necromancer." end
        if p.specialty then r.notice = "No change from Rebalanced Hero Abilities (Xsi starts with her upgraded version of Stone Skin which also gets cast automatically by Hero Specialization Boost)." end
    elseif e.hero == 81 then
        r.notice = "Arlach always starts with a Ballista."
    elseif e.hero == 85 then
        r.notice = "Gunnar starts with two less primary skill points because Logistics is such a powerful specialty."
    elseif e.hero == 86 then
        if not p.specialty then r.notice = "Synca gives +1AS, +3DS, and +1 Dmg. to Manticores." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Synca starts with the Hero Specialization Boost's Manticore/Scorpicore specialty as shown by right-clicking on the specialty icon.)" end
    elseif e.hero == 88 then
        r.notice = "Alamar starts with 2 less primary skill points because Resurrection is a very powerful spell, only slightly less powerful than Animate Dead.  Alamar also starts with one more level of Wisdom instead of Basic Scholar and Basic Wisdom."
    elseif e.hero == 91 then
        r.notice = "Jeddite starts with 1 less primary skill point, and Blind instead of Resurrection."
    elseif e.hero == 93 then
        r.notice = "Deemer starts with Basic Scouting and Basic Wisdom instead of Advanced Scouting."
    elseif e.hero == 95 then
        if not p.specialty then r.notice = "Darkstorn starts with an extra secondary skill (Earth Magic) because his regular specialty is quite weak." end
    elseif e.hero == 96 then
        if not p.specialty then r.notice = "Yog starts with the ability to upgrade Ogre Magi and Cyclops into Cyclops Kings." end
    elseif e.hero == 97 then
        r.notice = "Gurnisson starts with the Ballista specialty, which adds attack and defense to all Ballistas in a hero's army.  However, because having both a Stronghold Commander (extra Ballistas) and a Ballista specialty is really powerful, he starts with Basic Archery instead of Artillery.  (This still relates to his ability to improve ranged creatures/machines. =)"
    elseif e.hero == 99 then
        if not p.specialty then r.notice = "Shiva gives +1AS, +3DS, 1Dmg. to Rocs/Thunderbirds." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Shiva starts with the Hero Specialization Boost's Roc/Thunderbird specialty as shown by right-clicking on the specialty icon.)" end
    elseif e.hero == 101 then
        if not p.specialty then r.notice = "Krellion starts with a 200 gold/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
    elseif e.hero == 105 then
        if not p.specialty then r.notice = "Vey now starts with Advanced Wisdom and Advanced Leadership because her regular specialty is quite weak." end
    elseif e.hero == 106 then
        r.notice = "Dessa starts with 1 less primary skill point because Logistics is one of the most powerful specialties."
    elseif e.hero == 108 then
        if not p.specialty then r.notice = "Zubin's New Specialty: Can Upgrade Orcs into Orc Chieftains." end
    elseif e.hero == 118 then
        r.notice = "Gerwulf always starts with a Ballista.  He also starts with more Attack for the benefit of Ballista damage."
    elseif e.hero == 119 then
        if not p.specialty then r.notice = "Broghild gives +3DS and +1Dmg. to Wyverns/Wyvern Monarchs." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Broghild starts with the Hero Specialization Boost's Wyvern/Wyvern Monarch specialty as shown by right-clicking on the specialty icon." end
    elseif e.hero == 120 then
        if not p.specialty then r.notice = "Mirlanda starts with Basic Water Magic and Basic Fire Magic.  \"She has learned to walk a fine line between good and evil.\"  She also starts with Blind." end
    elseif e.hero == 121 then
        if p.specialty then r.notice = "Rosic starts with Bless and the Hero Specialization Boost's Mysticism bonus (as shown by right-clicking on the specialty icon)." end
        if not p.specialty then r.notice = "Rosic starts with Bless and a 4 extra mana/day blessing (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
    elseif e.hero == 122 then
        r.notice = "Voy starts with Expert Navigation (boosted from Basic), and two blessings, 300 gold/day and 200 movement/day."
    elseif e.hero == 123 then
        r.notice = "Verdish always starts with a First Aid Tent."
    elseif e.hero == 124 then
        if not p.specialty then r.notice = "Merist starts with an extra skill (Earth Magic) because she normally has quite a weak specialty." end
        if p.specialty then r.notice = "No change by Rebalanced Hero Abilities (Merist has the Hero Specialization Boost's Stone Skin specialty as shown by right-clicking on the specialty icon)." end
    elseif e.hero == 128 then
        r.notice = "Pasis always starts with a Ballista."
    elseif e.hero == 129 then
        if not p.estates and not p.estatesII and not p.neutral then r.notice = "Thunar has Basic Estates replaced by an extra level of Tactics." end
    elseif e.hero == 130 then
        r.notice = "Ignissa always starts with a Ballista."
    elseif e.hero == 131 then
        if p.neutral then r.notice = "Lacus starts with only three primary skill points when Neutral Town is active because Advanced Tactics and the +2 speed specialty is a very powerful starting combination, even more powerful than Sir Mullich's +2 speed and Leadership." end
    elseif e.hero == 132 then
        if not p.specialty then r.notice = "Monere starts with Offense and Intelligence instead of Offense and Logistics because Logistics is one of the most powerful secondary skills, and Monere will probably not get as high Knowledge (or bonus Spell Points) as a magic class." end
        if p.specialty then r.notice = "Monere starts with Advanced Offense (instead of Basic Offense and Basic Logistics), because Logistics is one of the most powerful secondary skills." end
    elseif e.hero == 133 then
        if not p.estates and not p.estatesII and not p.neutral then r.notice = "Erdamon has Basic Estates replaced by Basic Armorer." end
        if not p.specialty and not p.neutral then r.notice = "Erdamon can upgrade Earth Elementals into Magma." end
    elseif e.hero == 134 then
        if not p.specialty and not p.neutral then r.notice = "Fiur now starts with a +5% per level bonus to his Offense percentage (instead of the Fire Elemental bonus) so his biography rings true." end
    elseif e.hero == 135 then
        if not p.specialty and not p.neutral and not p.learning then r.notice = "Kalt's New Specialty: Receives 225 bonus experience per day (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
        if not p.specialty and not p.neutral and p.learning then r.notice = "Kalt's New Specialty: Receives 150 bonus experience per day (as shown by left- or right-clicking on the icon two spaces right from the specialty icon)." end
    elseif e.hero == 136 then
        r.notice = "Elementalists start with the same number of primary skill points as all the rest of the magic heroes."
        r.notice ..= " " .. "Luna also starts with Visions."
    elseif e.hero == 137 then
        r.notice = "Elementalists start with the same number of primary skill points as all the rest of the magic heroes."
    elseif e.hero == 138 then
        r.notice = "Elementalists start with the same number of primary skill points as all the rest of the magic heroes."
    elseif e.hero == 139 then
        r.notice = "Elementalists start with the same number of primary skill points as all the rest of the magic heroes."
        r.notice ..= " " .. "And since Labetha starts with one of the most valuable secondary skills and a powerful version of Stone Skin, she starts with just Earth Magic."
    elseif e.hero == 140 then
        r.notice = "Elementalists start with the same number of primary skill points as all the rest of the magic heroes."
        if not p.specialty then r.notice ..= " " .. "Inteus also starts with Advanced Fire Magic and Visions because Fire Magic is generally weaker than other schools of magic." end
    elseif e.hero == 141 then
        r.notice = "Elementalists start with the same number of primary skill points as all the rest of the magic heroes."
    elseif e.hero == 142 then
        r.notice = "Elementalists start with the same number of primary skill points as all the rest of the magic heroes."
    elseif e.hero == 143 then
        r.notice = "Elementalists start with the same number of primary skill points as all the rest of the magic heroes."
        r.notice ..= " " .. "And since Grindan starts with one of the most powerful secondary skills plus receives 350 gold/day, he starts with just Earth Magic."
    end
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
