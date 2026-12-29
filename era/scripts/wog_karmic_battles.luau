--!strict
--@setting 1
--@script 40
--@option 38=setting
-- WoG 38. Set to 2 for Tougher Karmic Battles.
local api = require("./api")
local conf = require("./difficulty_options")
local rules = require("./karmic")

local function multiplier(options: api.Challenge, setting: number): number
    return if bit32.btest(conf.guards(options), 16) then 2 else setting
end

local function troops(e: api.BattleDeploy, r: api.BattleDeployResult, setting: number)
    if e.stage == "reinforce" then rules.troops(e, r, multiplier(e.options, setting)) end
end

local function reward(e: api.BattleReward, r: api.BattleRewardResult, setting: number)
    if e.stage == "defeat" or e.stage == "adventure" then
        rules.reward(e, r, multiplier(e.options, setting))
    end
end

return {
    onBattlePrepare = api.at(430, rules.begin),
    onBattleDeploy = api.at(270, troops),
    onBattleReward = api.at(350, reward),
}
