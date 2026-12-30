--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local Names = require("./landmark_sites")
local words = require("../api/text").palace_of_dreams

local gold, mithril = C.resource.gold, C.resource.mithril
-- The day a computer's hero last played.
local played = State.hero("palace_of_dreams.played")

local function worth(hero: W.Hero, _: W.Object): number
    local owner = hero.owner
    local coins = if owner then owner:resource(gold) else 0
    if played:get(hero) == W.game.day or coins < 5000 then return 0 end
    return if coins >= G.measure("cost", 0, {low = 1}) then 100 else 0
end

-- Artifacts above the lowest class that this map lets a hero find.
local function prizes(): {W.Artifact}
    local pool: {W.Artifact} = {}
    for id = C.item.centaursAxe, C.item.gateKey do
        local one = W.game:artifact(id)
        if one and not one.banned and not one.disabled and one.quality > C.quality.special then
            table.insert(pool, one)
        end
    end
    return pool
end

local function draw(pool: {W.Artifact}?): {number}
    local reels: {number} = {}
    local odds = if pool then math.clamp(8 - #pool // 100, 4, 8) else 15
    for i = 1, 3 do
        if pool then
            local choice = pool[1 + G.roll(0, #pool - 1)]
            if choice.quality == C.quality.relic and G.roll(0, 1) == 1 then
                choice = pool[1 + G.roll(0, #pool - 1)]
            end
            reels[i] = choice.id
        else
            reels[i] = G.roll(C.resource.wood, if G.enabled("mithril") then mithril else gold)
        end
    end
    -- Nudge each reel in order. A copied symbol can carry to the next reel.
    for i = 1, 3 do
        if G.roll(0, odds) == 0 then reels[i] = reels[if i == 1 then 3 else i - 1] end
    end
    return reels
end

local function award(hero: W.Hero, owner: W.Player, artifacts: boolean, prize: C.Id): string
    if artifacts and hero:stow(prize) then
        return words.wonArtifact({artifact = G.name("artifact", prize)})
    end
    local resource = if artifacts then gold else prize
    local reward: number
    if artifacts then
        local one = W.game:artifact(prize)
        reward = math.max(1000, if one then one.price else 0)
    elseif prize == gold then
        reward = G.measure("reward", G.roll(0, 100), {rank = W.game.day})
    else
        reward = W.game.day // 7 + 4 + G.roll(0, 4)
    end
    local amount = math.min(reward, Names.maxInt - owner:resource(resource))
    owner:give(resource, amount)
    return words.wonResources({amount = amount, resource = Names.goods[resource + 1]})
end

-- The machines on which a hero can play.
export type Slots = number
local slots = table.freeze({resource = 1, artifact = 2})

local function visit(hero: W.Hero, _: W.Object, owner: W.Player): boolean
    local human, ui = owner.human, W.ui
    local stake = G.measure("cost", 0, {low = 1})
    local spins = G.measure("limit", 0, {low = 1, high = 255})
    local fee = G.measure("duration", 0)
    if hero.movement < fee or owner:resource(gold) < stake then
        return Site.refuse(words.entranceFee({movement = fee, stake = stake}))
    end
    local pool = prizes()
    local artifacts = #pool > 0 and hero.packRoom > 0
    if human then
        local rows = if #pool > 0 then {words.resources(), words.artifacts()} else {words.resources()}
        local machine: Slots? = ui:pick(words.enter({movement = fee, stake = stake}), rows)
        if not machine then return true end
        artifacts = machine == slots.artifact
    else
        played:set(hero, W.game.day)
    end
    hero.movement -= fee
    ui:refresh()

    for number = 1, spins do
        if human then
            local question = words.spin({number = number, spins = spins, stake = stake})
            if artifacts and hero.packRoom == 0 then question ..= "\n" .. words.packFull() end
            if not ui:ask(question) then break end
        end
        local reels = draw(if artifacts then pool else nil)
        if not owner:take(gold, stake) then break end
        local win = reels[1] == reels[2] and reels[1] == reels[3]
        local pictures: {number} = {}
        for _, symbol in ipairs(reels) do
            table.insert(pictures, if artifacts then C.picture.artifact else symbol)
            table.insert(pictures, if artifacts then symbol else 0)
        end
        local result = if win then award(hero, owner, artifacts, reels[1]) else words.noMatch()
        ui:refresh()
        -- Three names of artifacts would run into each other.
        ui:message(result, pictures, if artifacts then {" ", " ", " "} else nil)
        if owner:resource(gold) < stake or number == spins then break end
        if not human and G.roll(0, 1) == 0 then break end
    end
    return true
end

return Site.define("palace_of_dreams", {{
    subtype = C.landmark.palace, name = words.name, hint = words.hint, worth = worth, visit = visit,
}})
