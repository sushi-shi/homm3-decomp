--!strict
--@option always
-- Spell Research 1.4 (gem_spell_research.erm). Each town has one list of
-- spells for each guild level. The lists are shuffled when the map starts and
-- never filled again. The engine saves the lists and keeps the spell under
-- research away from heroes until the player ends the research.
local api=require("./api")
local core=require("./gem_core")
local shuffle=require("./framework").shuffle
local say=require("./text_gem_gem_spell_research").say
local town=require("./ids").town

local maximum=require("./adventure_spells").maximum
local hero=require("./ids").hero

local function labels(e:api.GuildQuote,r:api.GuildLabels)
    r.enabled=core.enabled(e.options,core.flag.research)
    r.maximum=maximum(e.faction)
    r.help=say("srm.help.head")..say("srm.help.body")..say("srm.help.ask")
    r.greeting=say("srm.help.head")..say("srm.help.body")..say("srm.help.info")
    r.head=say("srm.help.levelSpellsHead")
    r.leave=say("srm.hints.leave_mg")
    for level=1,5 do r.levels[level-1].title=say("srm.help.levelSpells",{guild=level}) end
end

local function seed(e:api.GuildAction,r:api.GuildActionResult)
    if e.level==0 then return end
    r.commit=true
    if e.stage=="seed" then
        for i=0,5 do r.locked[i]=e.current[i]>=0 and e.required[i] end
    end
    if e.level>maximum(e.faction) then return end
    local limit=if e.library then 7-e.level else 6-e.level
    local deck:{number}={}
    if e.stage=="library" then
        -- The new library shows the spell it kept. That spell leaves the list.
        local hidden,found=e.current[6-e.level],false
        for i=0,e.prior.count-1 do
            local spell=e.prior.cards[i]
            if not found and spell==hidden and hidden>=0 then
                found=true
            else
                table.insert(deck,spell)
            end
        end
    else
        local used:{[number]:boolean}={}
        -- A compulsory Library spell stays in reserve until construction.
        for i=0,5 do
            if i<limit or r.locked[i] then used[e.current[i]]=true end
        end
        for spell=0,69 do
            if e.eligible[spell] and not used[spell] then table.insert(deck,spell) end
        end
        shuffle(deck)
        -- A Tower without its library offers the hidden spell first.
        local hidden=if e.faction==town.tower and not e.library then e.current[limit] else -1
        if hidden>=0 and not r.locked[limit] then
            local at=table.find(deck,hidden)
            if at then table.remove(deck,at) end
            table.insert(deck,1,hidden)
        end
    end
    r.deck.count=#deck
    for i,spell in deck do r.deck.cards[i-1]=spell end
end

local function terms(e:api.GuildShelf,r:api.GuildTerms)
    local open=e.slot==e.active
    local name={spellName=e.name}
    if e.permanent then
        r.hint=say("srm.hints.is_researched",name)
        r.popup=say("srm.scroll_texts.cant_change",name)
        return
    end
    local cost=e.level*2
    local price={[0]=0,cost,0,cost,cost,cost,1000}
    local canPay=true
    for i=0,6 do canPay=canPay and e.wallet[i]>=price[i] end
    r.open=open
    r.popup=if open then say("srm.scroll_texts.rolled_scroll") else say("srm.scroll_texts.can_change",name)
    r.hint=if e.active>=0 then say(if open then "srm.hints.is_researching" else "srm.hints.another_researh",name)
        elseif e.spent then say("srm.hints.was_researching",name)
        elseif not e.turn then e.name
        elseif not canPay then say("srm.hints.no_resources",name)
        elseif e.owned then say("srm.hints.do_research",name)
        else e.name
    r.title=say(if open then "srm.main.cant_learn" else "srm.main.can_learn")
    r.about=say(if open then "srm.main.or_complete_it_for_free" else "srm.main.can_research_for_pay")
    r.notice=say(if e.active>=0 and not open then "srm.main.two_rsrchs_frbdn"
        elseif e.spent then "srm.main.this_turn_was_research"
        elseif canPay then "srm.main.available" else "srm.main.no_resources")
    r.pay=say(if open then "srm.hints.pay_and_continue" else "srm.hints.pay_and_start")
    r.finish=say("srm.hints.complete_for_free")
    r.cancel=say("srm.hints.cancel")
    for i=0,6 do r.price[i]=price[i] end
    if not e.turn or not e.owned then return end
    if e.spent or not canPay or (e.active>=0 and not open) or e.deck.count==0 then return end
    r.offers=if e.level==5 or e.deck.count<2 then 1 else 2
    r.head=say(if r.offers==2 then "srm.spell_choice.head" else "srm.spell_choice.head_one_spell")
    r.accept=say("srm.spell_choice.accept_hint")
    r.decline=say("srm.spell_choice.decline_hint")
end

local function quote(e:api.GuildQuote,r:api.GuildQuoteResult)
    if e.view=="hall" then
        labels(e,r.labels)
    elseif e.view=="shelf" then
        terms(e.shelf,r.terms)
    elseif e.view=="book" and not e.hasBook and e.hero>=0 then
        -- In Birth of a Barbarian, Yog occupies Solmyr's hero slot.
        if e.campaignId==14 and e.hero==hero.solmyr then
            r.sale="reject"
            return
        end
        local poor=e.gold<e.cost
        r.bookPrice=e.cost
        r.sale=if poor then "poor" else "offer"
        r.message=say(if poor then "srm.main.cant_buy" else "srm.main.can_buy",{cost=e.cost})
    end
end

local function action(event:api.GuildAction,r:api.GuildActionResult)
    if event.stage~="choose" then
        seed(event,r)
        return
    end
    local e=event.shelf
    if not e.turn or not e.owned or e.permanent then return end
    if event.choose==-1 then
        if event.finish and e.active==e.slot then
            r.commit,r.permanent,r.spell=true,true,e.spell
        end
        return
    end
    local count=event.offers
    if event.choose>=count or count>e.deck.count then return end
    r.commit,r.permanent=true,event.finish
    r.spell=e.deck.cards[event.choose]
    r.deck.count=e.deck.count
    -- The old spell, then the declined one go to the end of the list.
    for i=count,e.deck.count-1 do r.deck.cards[i-count]=e.deck.cards[i] end
    r.deck.cards[e.deck.count-count]=e.spell
    if count==2 then r.deck.cards[e.deck.count-1]=e.deck.cards[1-event.choose] end
end

local function command(e:api.ScreenCommand,r:api.ScreenCommandResult)
    if e.screen~="guild" or e.role~="guildSpell" or not e.down then return end
    if e.device=="right" or e.device=="left" and e.covered then
        r.action="inspect"
    elseif e.device=="left" then
        r.action="research"
    end
end

return {onGuildQuote=quote,onGuildAction=api.at(40,action),onScreenCommand=api.at(40,command)}
