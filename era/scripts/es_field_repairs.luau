--!strict
-- ERA Scripts 744
local api = require("./api")
local ids = require("./ids")
local text = require("./english").es744
local format = require("./messages").format
local skill = ids.skill
local names: {[number]: string} = {
    [skill.ballistics]="Ammo Cart", [skill.artillery]="Ballista", [skill.firstAid]="First Aid Tent",
}
local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.rank > 0 and names[e.id] then
        r.text ..= format(text.desc, {mon=names[e.id]})
    end
end
local function repair(e: api.Repair, r: api.RepairResult)
    local points = e.siege + e.artillery + e.aid
    if (e.ability == 0 and names[e.subject]) or
        ((e.ability == 1 or e.ability == 4) and e.subject >= ids.creature.catapult
            and e.subject <= ids.creature.ammoCart) then points += 1 end
    if points == 0 then return end
    local rate = 220 - 20 * math.min(points, 10)
    local fee = e.cost * rate // 100
    if fee < 0 or fee > e.gold then return end
    r.repair, r.time, r.gold = true, 2 * rate, fee
    r.prompt = format(text.dlg, {hero=e.hero})
end
return { onRepair = repair, onDescription = describe }
