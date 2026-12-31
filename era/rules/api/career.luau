--!strict
-- A career: a path that a hero takes for life, and a rank in it that the
-- skills, the items and the deeds of the moment give. One feature with the
-- role `careers` says how both come about. This module asks the player, keeps
-- the answer in saved fields and shows the title.
local C = require("./catalog")
local E = require("./events")
local State = require("./state")
local W = require("./world")

-- A path by the number that the rule gives it, or `C.saved.none`.
export type Path = C.Saved

-- "chosen" is the path the hero took, none before the choice. "path" and
-- "level" are what counts of it today, none and 0 while it is suspended.
-- "title" stands where the game names the class, unless it is empty. "about"
-- is what a right click on that name tells.
export type Standing = {
    read chosen: Path, read path: Path, read level: C.Amount, read title: string, read about: string,
}
export type Rules = {
    -- How the hero would stand with a path.
    read stand: (hero: W.Hero, chosen: Path) -> Standing,
    -- The path to take now, or the one from before. Only with `ask` somebody
    -- can answer a question.
    read choose: (hero: W.Hero, now: Standing, ask: boolean) -> Path,
    -- The player watches a hero reach a new rank or path.
    read promoted: ((hero: W.Hero, now: Standing, before: {read path: Path, read level: C.Amount}) -> ())?,
}

type Kept = State.Saved<W.Hero, Path>
local chosen, waits = State.hero("careers.path") :: Kept, State.hero("careers.delay")
local shownPath, shownLevel = State.hero("careers.shownPath") :: Kept, State.hero("careers.shownLevel")

export type Option = {read path: Path, read label: string}
export type Delay = {read levels: number, read label: string}

-- Let the player choose. Cancel asks again with the next level, and each delay
-- offers to wait for more of them.
local function choose(hero: W.Hero, prompt: string, options: {Option}, later: string, delays: {Delay}?): Path
    local rows: {string}, more = {}, delays or {}
    for _, option in ipairs(options) do table.insert(rows, option.label) end
    for _, delay in ipairs(more) do table.insert(rows, delay.label) end
    table.insert(rows, later)
    local row = W.ui:radio(prompt, rows, #rows) or #rows
    if row <= #options then return options[row].path end
    local delay = more[row - #options]
    waits:set(hero, hero.level + (if delay then delay.levels else 1))
    return 0
end

-- The standing of this moment.
local function stand(rules: Rules, hero: W.Hero): Standing
    return rules.stand(hero, math.max(0, chosen:get(hero)))
end

-- Look again whether another path is open, and remember what the hero has.
local function review(rules: Rules, hero: W.Hero, ask: boolean): Standing
    local now = stand(rules, hero)
    if waits:get(hero) <= hero.level then
        local path = rules.choose(hero, now, ask)
        if path ~= now.chosen then now = rules.stand(hero, path) end
    end
    local before = {path = shownPath:get(hero), level = shownLevel:get(hero)}
    chosen:set(hero, now.chosen)
    shownPath:set(hero, now.path)
    shownLevel:set(hero, now.level)
    if ask and rules.promoted and (now.level > before.level or (now.path ~= 0 and now.path ~= before.path)) then
        rules.promoted(hero, now, before)
    end
    return now
end

-- The handlers of a career. A hero is looked at when a level begins and ends,
-- each morning, on the hero screen and as a map starts.
local function bind(rules: Rules)
    local function present(hero: W.Hero): boolean
        return hero.owner ~= nil and hero.owner.present
    end
    local function level(hero: W.Hero, setup: boolean)
        if not setup and hero.owner then review(rules, hero, present(hero)) end
    end
    local function prepared(_: E.MapPrepared, _r: E.MapPreparedResult)
        for _, hero in ipairs(W.game.heroes) do
            if hero.owner then review(rules, hero, false) end
        end
    end
    local function morning(e: E.TurnStarted, _: E.TurnStartedResult)
        if not e.player then return end
        for _, hero in ipairs(e.player.heroes) do review(rules, hero, false) end
    end
    local function gained(e: E.LevelGained, _: E.LevelGainedResult) level(e.hero, e.setup) end
    local function settled(e: E.LevelSettled, _: E.LevelSettledResult) level(e.hero, e.setup) end
    local function opened(e: E.ScreenOpened, _: E.ScreenOpenedResult)
        if e.hero and present(e.hero) then review(rules, e.hero, true) end
    end
    -- HeroText for the "class".
    local function title(e: E.HeroText, r: E.HeroTextResult)
        local now = stand(rules, e.hero)
        if now.title ~= "" then r.title = now.title end
    end
    -- A right click on the name or the class.
    local function inspect(e: E.Clicked, r: E.ClickedResult)
        if not e.hero then return end
        r.handled = true
        W.ui:popup(stand(rules, e.hero).about)
    end
    return table.freeze({
        prepared = prepared, morning = morning, gained = gained, settled = settled, opened = opened,
        title = title, inspect = inspect,
    })
end

return table.freeze({bind = bind, choose = choose, stand = stand, review = review})
