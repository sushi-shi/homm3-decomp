--!strict
local W = require("../api/world")
local C = require("../api/catalog")
local Site = require("../api/site")
local State = require("../api/state")

local paid = State.object("ferry_posts.paid")
local function visit(_: W.Hero, post: W.Object, owner: W.Player): boolean
    if paid:on(post) then return false end
    if not owner:give(C.resource.gold, 300) then return false end
    paid:mark(post, true)
    return true
end

local handler = Site.define("ferry_posts", {{
    subtype = C.landmark.riverPost,
    hint = function(): string return "The first visitor can collect 300 gold." end,
    spent = function(_: W.Hero, post: W.Object): string?
        return if paid:on(post) then "Grant collected." else nil
    end,
    worth = function(_: W.Hero, _post: W.Object): number return 300 end,
    visit = visit,
}})

return table.freeze({look = handler.look, weigh = handler.weigh, visit = handler.visit})
