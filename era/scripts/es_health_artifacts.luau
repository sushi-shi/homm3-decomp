--!strict
--@option 743
-- ERA Scripts 743 by Algor. Count each ring type once.
local api = require("./api")
local a = require("./ids").artifact
local say = require("./text_es743").say
local labels: { [number]: string } = {
    [a.ringOfVitality] = "es.743.desc1",
    [a.ringOfLife] = "es.743.desc2",
    [a.vialOfLifeblood] = "es.743.desc3",
}

local function health(e: api.Health, r: api.HealthResult)
    r.extra = 0
    if not e.living then
        r.percent = 0
    elseif e.elixir then
        r.percent = 25
    else
        r.percent = (if e.vitality then 5 else 0) + (if e.life then 5 else 0)
            + (if e.lifeblood then 10 else 0)
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "artifact" and labels[e.id] then r.text = say(labels[e.id]) end
end

return { onHealth = health, onDescription = describe }
