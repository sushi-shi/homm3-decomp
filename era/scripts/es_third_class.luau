--!strict
--@setting 20
-- ERA Scripts 733. The setting is the percentage chance of a class skill.
local api = require("./api")

-- One row per faction, then one per path. Attack, defense, power,
-- knowledge, warrior skills, wanderer skills and magic skills.
local rates = {
    {3,3,3,3,3,2,3}, {2,4,3,3,3,3,2}, {1,2,4,5,2,2,4},
    {4,3,3,2,3,3,2}, {2,2,4,4,2,3,3}, {3,2,4,3,3,2,3},
    {5,3,2,2,3,3,2}, {1,5,3,3,3,2,3}, {2,3,3,4,2,4,2},
    {3,3,1,1,6,4,2}, {2,2,2,2,4,4,4}, {1,1,3,3,2,4,6},
}
local paths = {1,0,1,1,1,1,0,2,2,0,0,1,0,1,2,2,2,2,1,0,0,1,0,0,2,2,2,0}
local classSkills = {
    6,4,24, 23,2,26, 1,18,7, 19,9,14, 12,21,17, 22,13,25, 20,3,15, 27,0,16, 10,11,8,
}
local forbidden = {
    18,8,19, 14,10,20, 14,27,22, 16,9,27, 13,16,9, 15,16,9, 21,16,23, 14,26,1, 26,19,27,
}
local names = {
    "Knight", "Chaplain", "Cleric", "Ranger", "Pathfinder", "Druid",
    "Duke", "Alchemist", "Wizard", "Demonologist", "Apostate", "Heretic",
    "Ghoul", "Doomed", "Necromancer", "Overlord", "Outlaw", "Warlock",
    "Barbarian", "Raider", "Hexer", "Beastmaster", "Wanderer", "Witch",
    "Elemetalist", "Planeswalker", "Enchanter",
}

local function identity(e: api.ClassIdentity, r: api.ClassIdentityResult)
    if api.profile.advanced_classes~=nil then return end
    local a = e.ability
    if a == 0 then
        r.path = paths[e.subject + 1] or 1
        r.removeBook = e.subject == 27
    elseif a == 3 then
        r.path = 2
    elseif a == 1 or a == 4 or a == 6 or a == 7 then
        r.path = 0
    else
        r.path = 1
    end
    r.name = names[(e.profession // 2) * 3 + r.path + 1]
end

local function machine(skill: number): boolean
    return skill == 10 or skill == 20 or skill == 27
end

local function offer(e: api.SkillChoices, r: api.SkillChoicesResult, chance: number)
    local faction, path = rates[e.faction+1], rates[10+e.path]
    local index = 3*e.faction + e.path + 1
    local function draw(roll: number, offset: number, n: number): number
        -- The source draws 0..99 modulo 19. The last bin takes the rest.
        local x = roll % 19
        for i = 1, n-1 do
            x -= faction[offset+i] + path[offset+i]
            if x < 0 then return i-1 end
        end
        return n-1
    end
    r.primary = draw(e.rolls[0], 0, 4)
    local used = 0
    for i = 0, 27 do if e.mastery[i] > 0 then used += 1 end end
    local seen: {[number]: boolean} = {}
    local warfare = false
    local function eligible(i: number): boolean
        if seen[i] or e.mastery[i] >= 3 or (warfare and machine(i)) then return false end
        if e.mastery[i] > 0 then return true end
        return used < e.limit and i ~= forbidden[index] and not (i == 5 and e.land)
            and not (i == 12 and e.faction ~= 4) and not (i == 6 and e.faction == 4)
    end
    -- First try the preferred mastery. Zero means new in this path.
    -- Minus one means any new skill.
    local priorities = {{2,1,0,-1}, {1,0,2,-1}, {0,1,2,-1}}
    for slot = 0, 2 do
        local group = draw(e.rolls[slot+1], 4, 3)
        local skill = -1
        local preferred = classSkills[index]
        if slot == 0 and e.rolls[4] < chance and eligible(preferred) then
            skill = preferred
        else
            for _, goal in priorities[slot+1] do
                local pool: {number} = {}
                for i = 0, 27 do
                    if eligible(i) and e.mastery[i] == math.max(0, goal)
                        and (goal ~= 0 or paths[i+1] == group) then
                        table.insert(pool, i)
                    end
                end
                if #pool > 0 then
                    skill = pool[e.picks[slot] % #pool + 1]
                    break
                end
            end
        end
        r.options[slot] = skill
        if skill >= 0 then
            seen[skill] = true
            warfare = warfare or (e.warfare and machine(skill))
        end
    end
    r.selected = if not e.human and r.options[e.ai] >= 0 then e.ai else 0
end
return { onClassIdentity = identity, onSkillChoices = offer }
