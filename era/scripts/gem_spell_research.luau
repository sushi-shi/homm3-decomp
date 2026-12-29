--!strict
-- Spell Research 1.4. One queue per town and spell level, one open slot
-- per town. The engine saves the actual spell and withholds it from heroes
-- until the player completes research.
local api=require("./api")
local core=require("./gem_core")
local random=require("./framework")
local town=require("./ids").town

local function rules(e:api.ResearchRules,r:api.ResearchRulesResult)
    r.enabled=core.enabled(e.options,core.flag.research) and not (e.faction==town.conflux and e.grail)
    r.maximum=if e.faction==town.castle then 4 elseif e.faction==town.fortress or e.faction==town.stronghold then 3 else 5
    r.help="{Spell research}\n\nClick a scroll to replace it. Each attempt costs 1,000 gold and twice the spell level in mercury, sulfur, crystal and gems. One paid attempt per town each day. Building is unaffected.\n\nChoose one of two spells, or a single spell at level 5. Continue another day or finish for free. Heroes can learn the spell only after you finish, when the slot becomes permanent. Only one slot can be open at a time.\n\nRight-click the research button to see available spells."
end

local function pool(e:api.GuildPool,r:api.GuildPoolResult)
    local limit=6-e.level
    local reserved=e.faction==town.tower and not e.library
    local extra=if reserved then e.current[limit] else -1
    if e.faction==town.tower and e.library then limit+=1 end
    local used:{[number]:boolean}={}
    for i=0,limit-1 do used[e.current[i]]=true end
    local deck={}
    local function add(id:number)
        if id>=0 and e.eligible[id] and not used[id] then
            table.insert(deck,id)
            used[id]=true
        end
    end
    -- A new Tower Library makes the old reserve a live scroll. A mod
    -- changing spell restrictions also removes stale offers on reload.
    if e.prior.count==0 then add(extra) end
    for i=0,e.prior.count-1 do add(e.prior.cards[i]) end
    local fresh={}
    for spell=0,69 do
        if e.eligible[spell] and not used[spell] then table.insert(fresh,spell) end
    end
    random.shuffle(fresh,random.seedFor({e.seed,e.town,e.faction,e.level}))
    for _,spell in fresh do add(spell) end
    r.deck.count=#deck
    for i,spell in deck do r.deck.cards[i-1]=spell end
end

local function study(e:api.GuildResearch,r:api.GuildResearchResult)
    local inProgress=e.slot==e.active
    r.spell=e.spell
    r.deck.count=e.deck.count
    for i=0,e.deck.count-1 do r.deck.cards[i]=e.deck.cards[i] end
    if e.permanent or e.spell<0 or (e.deck.count==0 and not inProgress) then
        r.hint="Permanent"
        r.notice="This spell cannot be replaced."
        return
    elseif not e.owned then
        r.hint="Visiting"
        r.notice="Only this town's owner may research here."
        return
    elseif e.active>=0 and not inProgress then
        r.hint="Another spell is under research"
        r.notice="Finish the current research before replacing another spell."
        return
    end
    r.open=inProgress
    if inProgress and e.finish and e.choose==-1 then
        r.commit=true
        r.permanent=true
        return
    end
    if e.spent or e.deck.count==0 then
        r.hint=if inProgress then "Under research" else "Already researched today"
        r.notice=if e.spent then "This town has already paid for research today." else "No other spell is available."
        return
    end
    local cost=e.level*2
    local canPay=true
    for _,resource in {1,3,4,5,6} do
        local charge=if resource==6 then 1000 else cost
        canPay=canPay and e.wallet[resource]>=charge
    end
    r.hint=if inProgress then "Under research" elseif canPay then "Click to research" else "Insufficient resources"
    r.notice=string.format("%s1,000 gold and %d each of mercury, sulfur, crystal and gems.",
        if canPay then "Research costs " else "You need ",cost)
    if not canPay then return end
    r.offers=if e.level==5 then 1 else math.min(2,e.deck.count)
    if e.choose<0 or e.choose>=r.offers then return end
    local selected=e.deck.cards[e.choose]
    if selected<0 or selected==e.spell then return end
    r.commit=true
    r.permanent=e.finish
    r.spell=selected
    for _,resource in {1,3,4,5} do r.price[resource]=cost end
    r.price[6]=1000
    -- Move the previous spell, then the declined offer, to the back.
    for i=r.offers,e.deck.count-1 do r.deck.cards[i-r.offers]=e.deck.cards[i] end
    r.deck.cards[e.deck.count-r.offers]=e.spell
    if r.offers==2 then r.deck.cards[e.deck.count-1]=e.deck.cards[1-e.choose] end
end

return {onResearchRules=rules,onGuildPool=pool,onGuildResearch=study}
