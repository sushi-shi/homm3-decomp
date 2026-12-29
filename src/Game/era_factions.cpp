#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "herotraits.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "netmsg.h"
#include "cursor.h"
#include "era.h"
#include "era_ranks.h"
#include "era_difficulty.h"
#include "era_factions.h"
#include "era_bounty_windows.h"
#include "era_party.h"
#include "era_charter.h"
#include "era_cells.h"
#include "era_options.h"
#include "soundmgr.h"
#include "era_editor.h"
#include "era_mortality.h"
#include "spelldefs.h"
#include "era_sites.h"
#include "era_abyss.h"
#include "era_dialog.h"
#include "era_window.h"
#include "armygrp.h"
#include "army.h"
#include "cmbtmgr.h"
#include "adventuremapwindow.h"
#include "advmgr.h"
#include "struct.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <algorithm>
#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
// Keep the encounter separate from the recruitable hero's inventory,
// experience and map identity. No player slot is reserved for the guest.
static const hero* s_leader;
static bool available(int id);

WanderingLeader::WanderingLeader() : m_previous(s_leader), m_guest(NULL)
{
    s_leader=NULL;
}

WanderingLeader::~WanderingLeader()
{
    release();
    s_leader=m_previous;
}

hero* WanderingLeader::choose(const armyGroup& troops)
{
    if (!handles(onNeutralLeader))
        return NULL;
    NeutralLeader e={{0}};
    challenge(e.options);
    NeutralLeaderResult r={0};
    if (!emit(e,r) || !r.lead)
        return NULL;
    int pool[kNumHeroes],count=0;
    for (int id=0;id<kNumHeroes;++id)
        if (gpGame->heroAllocInfo[id]==hero::HERO_AVAILABILITY_FREE &&
            gpGame->sMapHeader.m_availableHeroes[id] && gpGame->m_heroPoolMap[id].count() && available(id))
            pool[count++]=id;
    if (!count)
        return NULL;
    const THeroID selected=THeroID(pool[Random(0,count-1)]);
    m_guest=new hero(*gpGame->GetHero(selected));
    hero& h=*m_guest;
    h.playerOwner=NO_PLAYER;
    h.m_mapIdentifier=0;
    h.heroArmy=troops;
    h.flags=0;
    h.moraleBonus=h.luckBonus=0;
    int i;
    for (i=0;i<kNumArtifactSlots;++i)
        h.clearArtifactSlot(TArtifactSlot(i));
    for (i=0;i<HERO_BACKPACK_CAPACITY;++i)
        h.clearBackpackSlot(i);
    memset(h.m_lockedSlotCounts,0,sizeof(h.m_lockedSlotCounts));
    h.setPlace(eArtifactSlotSpellbook,type_artifact(eArtifactSpellbook));
    h.clear_spellbook();
    const int growth=min(20,(e.options.day-1)/14);
    h.Level=short(1+growth*2);
    h.experience=0;
    for (i=0;i<kNumPrimarySkills;++i)
        h.SetPrimarySkill(i,akHeroClassTraits[h.hero_class].m_initialPrimarySkill[i]+growth);
    h.mana=short(min(SHRT_MAX,h.GetMaxMana()));
    const SpellID spells[]={akHeroTraits[selected].m_startingSpell,eSpellMagicBolt,
        eSpellShield,eSpellBloodLust,eSpellTailWind,eSpellLightningBolt};
    for (i=0;i<sizeof(spells)/sizeof(spells[0]);++i)
        if (unsigned(spells[i])<kNumSpells && !gpGame->m_spellDisabledInfo[spells[i]])
            h.AddSpell(spells[i]);
    s_leader=m_guest;
    return m_guest;
}

void WanderingLeader::release()
{
    if (!m_guest)
        return;
    if (gpCombatManager && gpCombatManager->Heroes[1]==m_guest)
        gpCombatManager->Heroes[1]=NULL;
    delete m_guest;
    m_guest=NULL;
    s_leader=NULL;
}

bool randomLeader()
{
    return s_leader != NULL;
}

// The header writes team labels only on maps that started with alliances.
// Preserve live labels for the other maps, including unused seats. Positive
// values remain compatible with the original choices stored in old saves.
void saveTeams()
{
    if (!gpGame || !handles(onAlliances) || gpGame->sMapHeader.numTeams)
        return;
    for (int i = 0; i < kNumPlayers; ++i) {
        int team = gpGame->sMapHeader.teamInfo[i];
        store(StartingAlliance, i, team < 0 ? -1 : team + 1);
    }
}

// OW:T changes the color's team and leaves the map's team count alone.
void setTeams(const int* teams)
{
    NewSMapHeader& map = gpGame->sMapHeader;
    for (int i = 0; i < kNumPlayers; ++i)
        if (teams[i] >= 0)
            map.teamInfo[i] = char(teams[i]);
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        gpGame->ResetVisibility(MAP_WIDTH/2,MAP_HEIGHT/2,z,-1,MAP_WIDTH+MAP_HEIGHT);
    gpGame->ResetAllPlayerVisibility();
}

void restoreTeams()
{
    if (!handles(onAlliances) || gpGame->sMapHeader.numTeams)
        return;
    for (int i = 0; i < kNumPlayers; ++i) {
        int team = read(StartingAlliance, i);
        if (team == -1)
            gpGame->sMapHeader.teamInfo[i] = -1;
        // Hidden Enemies can use label 8 when seven teams are taken.
        else if (team > 0 && team <= kNumPlayers + 1)
            gpGame->sMapHeader.teamInfo[i] = char(team - 1);
    }
}

// The map already resolved these objectives before the team editor ran.
// Keep a designated opponent hostile and a protected hero/town on the
// sole human team. Reject a bad partition before changing any sight.
static bool playableTeams(const int* teams)
{
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    const LossConditionStruct& lose = gpGame->sMapHeader.m_lossCondition;
    int enemy = NO_PLAYER, protect = NO_PLAYER;
    if (win.Type == eVCDefeatHero && unsigned(win.HeroID) < kNumHeroes)
        enemy = gpGame->GetHero(win.HeroID)->playerOwner;
    if (win.Type == eVCCaptureTown) {
        const town* site = gpGame->GetTown(gpGame->GetTownId(win.TownX,win.TownY,win.TownZ));
        if (site)
            enemy = site->playerOwner;
    }
    if (lose.Type == eLCLoseHero && unsigned(lose.HeroID) < kNumHeroes)
        protect = gpGame->GetHero(lose.HeroID)->playerOwner;
    if (lose.Type == eLCLoseTown) {
        const town* site = gpGame->GetTown(gpGame->GetTownId(lose.TownX,lose.TownY,lose.TownZ));
        if (site)
            protect = site->playerOwner;
    }
    int mask = 0;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (gpGame->playerDead[i])
            continue;
        if (unsigned(teams[i]) >= kNumPlayers)
            return false;
        mask |= 1 << teams[i];
        if (gpGame->IsHuman(i) &&
            ((unsigned(enemy) < kNumPlayers && teams[enemy] == teams[i]) ||
             (unsigned(protect) < kNumPlayers && teams[protect] != teams[i])))
            return false;
    }
    return (mask & (mask-1)) != 0;
}

// One row for each player that can be marked: a bit in the answer.
static int askMarks(const AlliancesResult& r)
{
    Box box;
    BoxResult marked;
    beginBox(box,BoxCheck,r.title);
    box.count = kNumPlayers;
    int mask = 0, i;
    for (i = 0; i < kNumPlayers; ++i)
        strcpy(box.rows[i],r.options[i]);
    showBox(box,marked);
    for (i = 0; i < kNumPlayers; ++i)
        mask |= marked.marks[i] ? 1 << i : 0;
    return mask;
}

void chooseTeams()
{
    if (!handles(onAlliances))
        return;
    Alliances initial;
    memset(&initial, 0, sizeof(initial));
    int i;
    for (i = 0; i < kNumPlayers; ++i) {
        initial.active[i] = !gpGame->playerDead[i];
        initial.human[i] = gpGame->IsHuman(i);
        initial.teams[i] = -1;
    }
    Alliances e = initial;
    for (;;) {
        AlliancesResult r;
        memset(&r, 0, sizeof(r));
        if (!emit(e,r))
            return;
        switch (r.ask) {
        case 2: {
            const char* rows[kNumPlayers];
            for (i = 0; i < kNumPlayers; ++i)
                rows[i] = r.options[i];
            e.answer = askRadio(r.title,rows,kNumPlayers,0);
            if (e.answer < 0 || e.answer >= kNumPlayers || !rows[e.answer][0])
                return;
            e.step = 2;
            break;
        }
        case 3:
            for (i = 0; i < kNumPlayers; ++i)
                e.teams[i] = r.teams[i];
            e.total = r.total;
            e.left = r.left;
            e.round = r.round;
            strcpy(e.text, r.text);
            e.answer = askMarks(r);
            break;
        case 4:
            if (!playableTeams(r.teams)) {
                NormalDialog("These teams conflict with the map's victory or loss conditions.",NORMAL_DIALOG_DEFAULT);
                e = initial;
                break;
            }
            NormalDialog(r.title, NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                setTeams(r.teams);
                return;
            }
            // A declined proposal must leave both team labels and sight alone.
            e = initial;
            break;
        default:
            return;
        }
    }
}

static bool queryTransfer(NewmapCell* cell, int player, Transfer& e, TransferResult& r)
{
    if (!handles(onTransfer) || !cell || !canUncover(cell) || player < 0 || player >= kNumPlayers ||
        gpGame->playerDead[player])
        return false;
    e.object = cell->get_map_object();
    e.subtype = cell->objectIndex;
    e.capture = capturesSites();
    e.player = player;
    int id = cell->get_map_extraInfo();
    switch (e.object) {
    case TOWN: {
        if (id < 0 || id >= gpGame->townPool.size())
            return false;
        const town& city = *gpGame->GetTown(id);
        e.owner = city.playerOwner;
        const LossConditionStruct& loss = gpGame->sMapHeader.m_lossCondition;
        const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
        const bool protectedTown =
            (loss.Type == eLCLoseTown && id == gpGame->GetTownId(loss.TownX,loss.TownY,loss.TownZ)) ||
            (win.Type == eVCCaptureTown && id == gpGame->GetTownId(win.TownX,win.TownY,win.TownZ));
        const bool protectedHero = (loss.Type == eLCLoseHero && unsigned(loss.HeroID) < kNumHeroes &&
            (city.garrisonHero == loss.HeroID || city.occupyingHero == loss.HeroID)) ||
            (win.Type == eVCDefeatHero && unsigned(win.HeroID) < kNumHeroes &&
            (city.garrisonHero == win.HeroID || city.occupyingHero == win.HeroID));
        if (e.owner == player && (protectedTown || protectedHero)) {
            strcpy(r.refusal,"This town or one of its heroes is a scenario objective.");
            r.creature = eCreatureNone;
            return true;
        }
        if ((city.garrisonHero != eHeroNone && unsigned(city.garrisonHero) >= kNumHeroes) ||
            (city.occupyingHero != eHeroNone && unsigned(city.occupyingHero) >= kNumHeroes))
            return false;
        if (city.garrisonHero >= 0) {
            const hero* guard = gpGame->GetHero(city.garrisonHero);
            strncpy(e.resident, guard->name[0] ? guard->name : "Unnamed hero", sizeof(e.resident)-1);
        }
        if (city.occupyingHero >= 0) {
            const hero* guest = gpGame->GetHero(city.occupyingHero);
            strncpy(e.visitor, guest->name[0] ? guest->name : "Unnamed hero", sizeof(e.visitor)-1);
        }
        break;
    }
    case MINE: case LIGHTHOUSE:
        if (id < 0 || id >= gpGame->minePool.size())
            return false;
        e.owner = gpGame->GetMine(id)->playerOwner;
        break;
    case CREATURE_GENERATOR_1: case CREATURE_GENERATOR_4:
        if (id < 0 || id >= gpGame->generatorPool.size())
            return false;
        e.owner = gpGame->generatorPool[id].get_owner();
        e.subtype = gpGame->generatorPool[id].genType;
        if (e.owner == player && e.object == CREATURE_GENERATOR_1 && e.subtype >= 80 &&
            e.subtype <= 88 && plugins() && !engine().normalDwellings) {
            strcpy(r.refusal,"A level-eight dwelling pledged to a town cannot be transferred.");
            r.creature = 150 + e.subtype-80;
            return true;
        }
        break;
    case GARRISON: case GARRISON2:
        if (id < 0 || id >= gpGame->garrisonPool.size())
            return false;
        e.owner = gpGame->GetGarrison(id)->playerOwner;
        break;
    case MYSTICAL_GARDEN: case WATER_WHEEL: case WINDMILL: case Warehouse:
        if (!e.capture || cell->object_type_index < 0)
            return false;
        e.owner = harvestOwner(cell);
        break;
    default:
        return false;
    }
    for (int i = 0; i < kNumPlayers; ++i)
        e.active[i] = !gpGame->playerDead[i];
    r.creature = eCreatureNone;
    return emit(e,r);
}

static void changeLord(THeroID id, int recipient, bool visiting)
{
    if (id < 0)
        return;
    hero* who = gpGame->GetHero(id);
    if (recipient < 0) {
        who->Deallocate(true,false);
        return;
    }
    if (visiting) {
        playerData& from = gpGame->player[who->playerOwner];
        playerData& to = gpGame->player[recipient];
        int pos = from.FindHero(id);
        for (int i = pos; i < from.numHeroes-1; ++i)
            from.heroes[i] = from.heroes[i+1];
        from.heroes[--from.numHeroes] = eHeroNone;
        if (from.currHero == id)
            from.currHero = eHeroNone;
        to.heroes[to.numHeroes++] = id;
    }
    who->playerOwner = char(recipient);
    gpGame->heroAllocInfo[id] = char(recipient);
    gpGame->m_heroPoolMap[id][recipient] = true;
    gpGame->SetVisibility(who->mapX,who->mapY,who->mapZ,recipient,who->GetVisibility(),false);
}

static void activate(int color,int team,const Bonus& grant,int days);

static bool ensurePlayer(int player)
{
    if (player<0 || !gpGame->playerDead[player])
        return true;
    int team=freeTeam();
    if (team<0)
        return false;
    Bonus empty={0};
    activate(player,team,empty,7);
    return true;
}

static bool s_handover;

bool handover()
{
    return s_handover;
}

bool editOwner(hero* who,town* city,int player)
{
    if (player < -1 || player>=kNumPlayers)
        return false;
    bool full=player>=0 && gpGame->player[player].numHeroes>=maxHeroes();
    if (city) {
        int prior=city->playerOwner;
        if (prior==player || (city->occupyingHero>=0 &&
            (full || unsigned(prior)>=8 || gpGame->player[prior].FindHero(city->occupyingHero)<0 ||
             gpGame->GetHero(city->occupyingHero)->playerOwner!=prior)) ||
            (city->garrisonHero>=0 && gpGame->GetHero(city->garrisonHero)->playerOwner!=prior))
            return false;
        if (!ensurePlayer(player))
            return false;
        changeLord(city->occupyingHero,player,true);
        changeLord(city->garrisonHero,player,false);
        // CA:O (casdem.cpp 1914-1934) claims the town without checking
        // victory. ClaimTown clears its army even when this is a cheat.
        s_handover=true;
        gpGame->ClaimTown(city->id,player,false,false);
        s_handover=false;
        return true;
    }
    if (!who || full || unsigned(who->playerOwner)>=8 || who->playerOwner==player ||
        gpGame->player[who->playerOwner].FindHero(who->id)<0)
        return false;
    for (int i=0;i<gpGame->townPool.size();++i)
        if (gpGame->townPool[i].occupyingHero==who->id || gpGame->townPool[i].garrisonHero==who->id)
            return false;
    if (!ensurePlayer(player))
        return false;
    changeLord(who->id,player,true);
    if (player==giCurPlayer && player>=0)
        gpGame->player[player].currHero=who->id;
    return true;
}

bool passHero(hero* who,int owner)
{
    if (owner < 0) {
        if (unsigned(who->playerOwner)<kNumPlayers)
            who->Deallocate(true,false);
        return true;
    }
    // A town below the hero keeps its lord.
    town* below=NULL;
    for (int i=0;i<gpGame->townPool.size() && !below;++i)
        if (gpGame->townPool[i].occupyingHero==who->id)
            below=&gpGame->townPool[i];
    if (below)
        below->occupyingHero=eHeroNone;
    bool changed=editOwner(who,NULL,owner);
    if (below)
        below->occupyingHero=who->id;
    return changed;
}

bool passTown(town* city,int owner)
{
    // The garrison hero goes with the town, a visiting hero does not.
    THeroID guest=city->occupyingHero;
    city->occupyingHero=eHeroNone;
    bool changed=editOwner(NULL,city,owner);
    city->occupyingHero=guest;
    return changed;
}

// HE:O with a single argument (wog-erm.cpp 6766-6800). Check the new
// roster before removing a hero from the old one. Ownership and the
// allocation entry change together, without a reveal or a tavern update.
bool assignHero(hero& who, int owner)
{
    if (owner < NO_PLAYER || owner >= kNumPlayers || unsigned(who.id) >= kNumHeroes)
        return false;
    playerData* to = owner == NO_PLAYER ? NULL : &gpGame->player[owner];
    if (to && to->numHeroes >= playerData::HERO_SLOT_COUNT)
        return false;
    if (who.playerOwner != NO_PLAYER) {
        if (unsigned(who.playerOwner) >= kNumPlayers)
            return false;
        playerData& from = gpGame->player[who.playerOwner];
        int pos = from.FindHero(who.id);
        if (pos < 0)
            return false;
        for (int i = pos; i < from.numHeroes - 1; ++i)
            from.heroes[i] = from.heroes[i+1];
        from.heroes[--from.numHeroes] = eHeroNone;
        if (from.currHero == who.id)
            from.currHero = from.numHeroes ? from.heroes[0] : eHeroNone;
    }
    if (to)
        to->heroes[to->numHeroes++] = who.id;
    who.playerOwner = (signed char)owner;
    gpGame->heroAllocInfo[who.id] = (signed char)owner;
    return true;
}

// A garrison hero belongs to the town and occupies no field slot. A visitor
// must fit the recipient's roster before anything about the town can change.
static bool giveTown(int id, int giver, int recipient, const TransferResult& offer)
{
    const THeroID resident = gpGame->GetTown(id)->garrisonHero;
    const THeroID visitor = gpGame->GetTown(id)->occupyingHero;
    std::string warning;
    if (recipient == NO_PLAYER)
        warning = (resident >= 0 || visitor >= 0) ? offer.dismiss : "Release this town and its troops to neutral?";
    else {
        warning = "Give this town, its troops and all resident heroes to ";
        warning += gpGame->GetPlayerName(recipient);
        warning += "?";
        if (resident >= 0) warning += std::string("\nGarrison   ") + gpGame->GetHero(resident)->name;
        if (visitor >= 0) warning += std::string("\nVisitor   ") + gpGame->GetHero(visitor)->name;
    }
    if (warning.empty())
        return false;
    NormalDialog(warning.c_str(),NORMAL_DIALOG_YESNO);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT || giCurPlayer != giver ||
        !handles(onTransfer) || gpGame->playerDead[giver] || id >= gpGame->townPool.size() ||
        (recipient >= 0 && gpGame->playerDead[recipient]))
        return false;
    town& city = *gpGame->GetTown(id);
    if (city.id != id || city.playerOwner != giver || city.garrisonHero != resident ||
        city.occupyingHero != visitor || gpGame->player[giver].FindTown(id) < 0)
        return false;
    hero* guard = gpGame->GetHero(resident);
    hero* guest = gpGame->GetHero(visitor);
    if ((guard && (guard->playerOwner != giver || guard == guest)) ||
        (guest && guest->playerOwner != giver))
        return false;
    if (recipient != NO_PLAYER) {
        const playerData& to = gpGame->player[recipient];
        if (to.numTowns >= playerData::TOWN_SLOT_COUNT ||
            (guest && to.numHeroes >= maxHeroes())) {
            if (offer.full[0])
                NormalDialog(offer.full, NORMAL_DIALOG_DEFAULT);
            return false;
        }
    }
    if (guest && !assignHero(*guest, recipient))
        return false;

    // ClaimTown clears the defending army, which belongs to the garrison
    // hero when present. The town's own guards are a separate army.
    armyGroup& defenders = city.get_army();
    const armyGroup guards = defenders;
    store(GivenTown, id, read(GivenTown, id) | 1 << giver);
    s_handover = true;
    gpGame->ClaimTown(id, recipient, false, false);
    s_handover = false;
    defenders = guards;
    if (guard) {
        guard->playerOwner = char(recipient);
        gpGame->heroAllocInfo[resident] = char(recipient);
        if (recipient == NO_PLAYER)
            guard->Deallocate(true,false);
    }
    if (guest && recipient == NO_PLAYER) {
        city.occupyingHero = eHeroNone;
        guest->Deallocate(true,false);
    } else if (guest) {
        gpGame->SetVisibility(guest->mapX,guest->mapY,guest->mapZ,recipient,guest->GetVisibility(),false);
    }
    if (city.IsCapitol() && recipient != NO_PLAYER) {
        Uncovered uncovered(gpGame->get_cell(city.get_location()));
        city.destroy_extra_capitol();
    }
    return true;
}

bool transferOwner(NewmapCell* cell, int player, int recipient)
{
    Transfer e = {0};
    TransferResult r = {0};
    if (!queryTransfer(cell,player,e,r) || !r.allow || recipient < -1 || recipient >= kNumPlayers ||
        recipient == player || (recipient < 0 ? !r.neutral :
            (!r.recipient[recipient] || !e.active[recipient])))
        return false;
    int id = cell->get_map_extraInfo();
    switch (e.object) {
    case TOWN:
        return giveTown(id,player,recipient,r);
    case MINE: case LIGHTHOUSE: {
        armyGroup& defenders = gpGame->GetMine(id)->m_guards;
        if (recipient == -1 && e.object == MINE && defenders.armies[0] == eCreatureNone)
            for (int i = 1; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
                if (defenders.armies[i] != eCreatureNone && defenders.numTroops[i] > 0) {
                    defenders.Swap(i,&defenders,0);
                    break;
                }
        gpGame->ClaimMine(id,recipient,const_normal_action);
        break;
    }
    case CREATURE_GENERATOR_1: case CREATURE_GENERATOR_4:
        gpGame->ClaimGenerator(id,recipient);
        break;
    case GARRISON: case GARRISON2: {
        gpGame->ClaimGarrison(id,recipient);
        break;
    }
    default:
        setHarvestOwner(cell,recipient);
        break;
    }
    return true;
}

bool offerTransfer(NewmapCell* cell)
{
    if (!handles(onTransfer) || !cell || gpCurPlayer != gpGame->GetLocalPlayer())
        return false;
    NewmapCell* trigger = cell->get_trigger_cell();
    if (!trigger)
        trigger = cell;
    Transfer e = {0};
    TransferResult r = {0};
    if (!queryTransfer(trigger,giCurPlayer,e,r))
        return false;
    if (*r.refusal) {
        std::vector<type_dialog_resource> pictures;
        if (r.creature >= 0)
            addPicture(pictures,RES_MONSTER,r.creature);
        showPictures(r.refusal,pictures,false);
        return true;
    }
    if (!r.allow)
        return false;
    // The chooser can run nested handlers. Only transfer the same object
    // under the same player's control after returning to the map.
    NewmapCell* base = gpGame->worldMap.cell(0,0,0);
    int index = int(trigger - base);
    u32 id = trigger->get_map_extraInfo();
    if (handles(onDivest) && (trigger->type == CREATURE_GENERATOR_1 || trigger->type == CREATURE_GENERATOR_4)) {
        const char* actions[] = {"Transfer ownership", "Divest and leave guards"};
        const int action = choose("What should happen to this dwelling?",actions,2);
        if (giCurPlayer != e.player || gpGame->worldMap.cell(0,0,0) != base || action < 0)
            return true;
        if (action == 1)
            return false; // Continue to the ordinary divest command for this click.
    }
    const int recipient = askPlayer(r.prompt,giCurPlayer,AllFlags,r.neutral ? r.neutralName : NULL);
    if (recipient == e.player || giCurPlayer != e.player || gpGame->worldMap.cell(0,0,0) != base)
        return true;
    trigger = gpGame->worldMap.cell(0,0,0) + index;
    if (canUncover(trigger) && trigger->get_map_object() == e.object && trigger->get_map_extraInfo() == id)
        transferOwner(trigger,e.player,recipient);
    return true;
}

int vacantColor()
{
    for (int i = kNumPlayers - 1; i >= 0; --i) {
        const playerData& p = gpGame->player[i];
        if (gpGame->playerDead[i] && !p.IsHuman() && !p.numHeroes && !p.numTowns)
            return i;
    }
    return -1;
}

int freeTeam(bool hidden)
{
    int used[kNumPlayers], count = 0;
    for (int player = 0; player < kNumPlayers; ++player) {
        if (gpGame->playerDead[player])
            continue;
        int id = gpGame->sMapHeader.teamInfo[player];
        if (std::find(used, used + count, id) == used + count)
            used[count++] = id;
    }
    // ES_763_GetHiddenEnemiesAlliance uses 8 as an unallied team label,
    // even when one of the ordinary numbers is free. It is never a player slot.
    if (hidden && count >= 7)
        return 8;
    for (int team = kNumPlayers - 1; team >= 0; --team) {
        if (std::find(used, used + count, team) == used + count)
            return team;
    }
    return -1;
}

static bool inTavern(int id)
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (gpGame->player[i].recruits[0] == id || gpGame->player[i].recruits[1] == id)
            return true;
    return false;
}

bool canReserveHero(int id)
{
    if (unsigned(id) >= kNumHeroes)
        return false;
    const hero* who = gpGame->GetHero(THeroID(id));
    return who->id == id && who->playerOwner < 0 && !who->is_on_map() &&
           gpGame->heroAllocInfo[id] != hero::HERO_AVAILABILITY_PRISON && !inTavern(id);
}

static bool available(int id)
{
    return canReserveHero(id) && gpGame->heroPool[id].mapX < 0;
}

// Anyone can open a newly placed prison. Draw only ordinary heroes the
// map permits every player to recruit. The campaign can also reserve a
// hero after applying the map header.
int freePrisoner()
{
    int pool[eHeroSirMullich];
    int count = 0;
    for (int id = 0; id < eHeroSirMullich; ++id)
        if (gpGame->heroAllocInfo[id] == hero::HERO_AVAILABILITY_FREE &&
            gpGame->sMapHeader.m_availableHeroes[id] &&
            gpGame->m_heroPoolMap[id].count() == kNumPlayers && available(id))
            pool[count++] = id;
    return count ? pool[Random(0, count - 1)] : -1;
}

int availableHero(int first, int last, int except)
{
    int pool[kNumHeroes];
    int count = 0;
    for (int i = first; i <= last && i < kNumHeroes; ++i)
        if (i != except && available(i))
            pool[count++] = i;
    return count ? pool[Random(0, count - 1)] : -1;
}

// A tavern must respect this player's availability bit. Invaders arrive
// without using a tavern, but cannot take a reserved or deployed hero.
static bool freeFor(int id, int except, int player)
{
    return id != except && gpGame->heroAllocInfo[id] == hero::HERO_AVAILABILITY_FREE &&
           (player == NO_PLAYER || gpGame->m_heroPoolMap[id][player]) && available(id);
}

int spareHero(int except, int player)
{
    if (player != NO_PLAYER && unsigned(player) >= kNumPlayers)
        return -1;
    int pool[kNumHeroes];
    int count = 0;
    for (int i = 0; i < kNumHeroes; ++i)
        if (freeFor(i, except, player))
            pool[count++] = i;
    return count ? pool[Random(0, count - 1)] : -1;
}

// OW:I/D/T/R change the player and team label in place. In particular
// OW:T never changes the map's original count of teams or available seats.
static void revive(int color, int team, const Bonus& grant, int days)
{
    playerData& p = gpGame->player[color];
    gpGame->playerDead[color] = false;
    gpGame->sMapHeader.teamInfo[color] = char(team);
    p.isHuman = false;
    p.iDeathCountDown = (signed char)days;
    int resources[] = { grant.wood, grant.mercury, grant.ore, grant.sulfur,
                        grant.crystal, grant.gems, grant.gold };
    for (int i = 0; i < NUM_RESOURCES; ++i)
        p.resources[i] = resources[i];
}

// The new player keeps the personality of the seat; nothing is drawn for it.
static void activate(int color, int team, const Bonus& grant, int days)
{
    playerData& p = gpGame->player[color];
    revive(color, team, grant, days);
    if (!gpGame->sMapHeader.PlayerSlotAttributes[color].CanBeComputer &&
        !gpGame->sMapHeader.PlayerSlotAttributes[color].CanBeHuman &&
        gpGame->sMapHeader.numPlayers < kNumPlayers)
        ++gpGame->sMapHeader.numPlayers;
    gpGame->sMapHeader.PlayerSlotAttributes[color].CanBeComputer = true;
    gpGame->sMapHeader.PlayerSlotAttributes[color].CanBeHuman = false;
    gpGame->sMapHeader.PlayerSlotAttributes[color].legal_alignments = (1 << kNumTownTypes) - 1;
    if (gpGame->sMapHeader.numTeams <= team)
        gpGame->sMapHeader.numTeams = char(team + 1);
    p.color = (signed char)color;
    p.isLocal = true;
    p.currHero = eHeroNone;
    p.currTown = -1;
}

// HE:P then HE:O. With no owner, JumpHero (common.cpp 1552) just restores
// and covers the map cells. The transfer leaves visibility and replay alone.
void placeUnownedHero(hero& who, int owner, type_point point)
{
    who.restore_cell();
    who.mapX = point.x;
    who.mapY = point.y;
    who.mapZ = point.z;
    who.obscure_cell();
    assignHero(who, owner);
}

// Options 725, 763 and 106 follow the placement with OW:A.
void settleHero(hero& who, int owner, type_point point)
{
    if (unsigned(owner) >= kNumPlayers || gpGame->player[owner].numHeroes >= playerData::HERO_SLOT_COUNT)
        return;
    placeUnownedHero(who, owner, point);
    if (who.playerOwner == owner)
        gpGame->player[owner].currHero = who.id;
}

// The day's first message for each human player: who the tyrant is.
void tyrantNotice(int player)
{
    int color = read(TyrantPlayer, 0) - 1;
    if (!handles(onTyrant) || color < 0 || gpGame->get_current_turn() != 1 || !gpGame->player[player].IsLocalHuman())
        return;
    Tyrant e = { gpGame->sSetup.difficulty, 1, maxHeroes() };
    if (gColors[color])
        strncpy(e.name, gColors[color], sizeof(e.name) - 1);
    TyrantResult r = {0};
    if (!emit(e, r) || !r.message[0])
        return;
    launch_sample("Graveyard.wav");
    NormalDialog(r.message, NORMAL_DIALOG_DEFAULT, -1, -1, RES_COLOR, color,
                 -1, 0, -1, 0, -1, 0);
}

// Standalone maps normally exclude the whole special roster. A map that
// enabled particular special heroes has made its own selection.
static bool defaultExtensionMask()
{
    if (gbInCampaign)
        return false;
    for (int id=eHeroSirMullich; id<kNumHeroes; ++id)
        if (akHeroTraits[id].m_special && gpGame->sMapHeader.m_availableHeroes[id])
            return false;
    return true;
}

static bool unplacedExtensionHero(int id)
{
    const NewSMapHeader& map = gpGame->sMapHeader;
    const THeroID which = THeroID(id);
    if (!available(id) || gpGame->m_heroPoolMap[id].count()!=kNumPlayers ||
            gpGame->heroExtraPool[id].location.x>=0 ||
            map.m_heroPlayerSetups.find(which)!=map.m_heroPlayerSetups.end() ||
            std::find(map.m_placeholders.begin(),map.m_placeholders.end(),which)!=map.m_placeholders.end())
        return false;
    if (map.m_availableHeroes[id])
        return gpGame->heroAllocInfo[id]==hero::HERO_AVAILABILITY_FREE;
    return gpGame->heroAllocInfo[id]==hero::HERO_AVAILABILITY_RESERVED &&
        akHeroTraits[id].m_special && defaultExtensionMask();
}

void offerExtensionHeroes(int tyrant)
{
    const bool everyone = extensionHeroes();
    if (!everyone && unsigned(tyrant)>=kNumPlayers)
        return;
    for (int id=eHeroSirMullich; id<kNumHeroes; ++id) {
        if (!unplacedExtensionHero(id))
            continue;
        if (!everyone) {
            gpGame->m_heroPoolMap[id].reset();
            gpGame->m_heroPoolMap[id].set(tyrant);
        }
        gpGame->heroAllocInfo[id]=hero::HERO_AVAILABILITY_FREE;
    }
}

void foundKingdom()
{
    if (!handles(onTyrant))
        return;
    const int color = vacantColor();
    const int team = freeTeam();
    if (color < 0 || team < 0) {
        offerExtensionHeroes(-1);
        return;
    }
    Tyrant e = { gpGame->sSetup.difficulty, 0, maxHeroes() };
    if (gColors[color])
        strncpy(e.name, gColors[color], sizeof(e.name) - 1);
    int i;
    // Reserve actual neutral holdings before reviving a seat. A covered
    // gate or a town with a resident hero cannot host a starting leader.
    int towns[playerData::TOWN_SLOT_COUNT];
    bool tavern = false;
    for (i = 0; i < gpGame->townPool.size(); ++i) {
        const town& site = gpGame->townPool[i];
        if (site.playerOwner != NO_PLAYER || site.garrisonHero >= 0 || site.occupyingHero >= 0 ||
            site.id != i || !site.get_location().is_valid())
            continue;
        const NewmapCell& gate = *gpGame->get_cell(site.get_location());
        if (!gate.is_trigger || gate.type != TOWN || gate.extraInfo != i)
            continue;
        if (e.towns == playerData::TOWN_SLOT_COUNT) {
            offerExtensionHeroes(-1);
            return;
        }
        towns[e.towns++] = i;
        if (site.HasBuilding(TAVERN_ID,false) || site.can_build(TAVERN_ID))
            tavern = true;
    }
    // Prefer eligible extension heroes. A map without them can still
    // support the new faction using ordinary heroes legal for that seat.
    int queue[kNumHeroes];
    int waiting = 0;
    for (i = 0; i < eHeroSirMullich; ++i)
        if (freeFor(i,-1,color))
            queue[waiting++] = i;
    const int ordinary = waiting;
    for (i = eHeroSirMullich; i < kNumHeroes; ++i)
        if (unplacedExtensionHero(i))
            queue[waiting++] = i;
    TyrantResult r = {0};
    playerData& p = gpGame->player[color];
    if (!tavern || !waiting || !emit(e,r) || !r.take || !r.taverns || r.heroes <= 0) {
        offerExtensionHeroes(-1);
        return;
    }
    activate(color,team,r.resources,-1);
    store(TyrantPlayer, 0, color + 1);
    for (int n = 0; n < e.towns; ++n) {
        const int place = towns[n];
        town& site = gpGame->townPool[place];
        // CA:O goes the way of a conquest: the troops that held the town are gone.
        // At map start the game suppresses capture records. The CA:O
        // receiver still puts each transfer in the other players' replay.
        if (gbInNewGameSetup)
            gpGame->record_claim_town(place, color);
        gpGame->ClaimTown(place, color, false, false);
        site.builtThisTurn = 0;
        if (!site.HasBuilding(TAVERN_ID, false)) {
            if (!site.can_build(TAVERN_ID))
                continue;
            site.create_building(TAVERN_ID);
        }
        if (p.numHeroes >= r.heroes || p.numHeroes >= playerData::HERO_SLOT_COUNT || !waiting)
            continue;
        const int pick = Random(waiting > ordinary ? ordinary : 0,waiting-1);
        const int id = queue[pick];
        queue[pick] = queue[--waiting];
        hero* who = gpGame->GetHero(THeroID(id));
        if (!who->heroArmy.HasCreatures())
            gpGame->SetRandomHeroArmies(THeroID(id), false, false);
        // HE:P/O puts the hero in the roster without changing the map's
        // starting hero count or recording a hire. Sight is updated below.
        who->assignMapPosition(color, site.get_location(), true);
        site.occupyingHero = who->id;
    }
    p.currTown = towns[0];
    if (p.numHeroes)
        p.currHero = p.heroes[0];
    if (r.mines)
        for (i = 0; i < gpGame->minePool.size(); ++i) {
            mine& source = gpGame->minePool[i];
            const type_point at(source.mapX,source.mapY,source.mapZ);
            if (source.playerOwner != NO_PLAYER || unsigned(source.type) >= NUM_RESOURCES ||
                source.is_abandoned || source.m_guards.HasCreatures() || depleted(i) || !at.is_valid())
                continue;
            const NewmapCell* gate = gpGame->get_cell(at);
            if (gate->get_map_object() == MINE && gate->get_map_extraInfo() == i)
                source.playerOwner = color;
        }
    if (r.unguarded)
        for (i = 0; i < gpGame->generatorPool.size(); ++i) {
            generator& site = gpGame->generatorPool[i];
            if (site.get_owner() == NO_PLAYER && !site.guards.HasCreatures())
                site.set_owner(color);
        }
    offerExtensionHeroes(color);
    gpGame->ResetAllPlayerVisibility();
}

static bool openField(const NewmapCell& c)
{
    return c.GroundSet < eTerrainWater && c.Passable && !c.IsBlocked && !c.is_trigger && c.type == NOTHING;
}

// Last open square in the original left-to-right scan below the gate.
//         . . T . .
//         + + + + +
//         + + + + +
//         + + + + +
bool stageArmy(const town& site, type_point& destination)
{
    bool found = false;
    const int left = max(0, site.mapX - 2), right = min(MAP_WIDTH - 1, site.mapX + 2);
    const int top = site.mapY + 1, bottom = min(MAP_HEIGHT - 1, site.mapY + 3);
    if (unsigned(site.mapZ) >= gpGame->GetNumMapLevels())
        return false;
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            const NewmapCell* cell = gpGame->worldMap.cell(x, y, site.mapZ);
            if (openField(*cell)) {
                destination = type_point(x, y, site.mapZ);
                found = true;
            }
        }
    }
    return found;
}

// The original draws the spells and the artifact first, then adds the
// experience, and hands everything over after it.
static void equip(hero* who, const RaidResult& raid)
{
    int choices[kNumArtifacts], count = 0;
    int i;
    for (i = 10; i <= 69 && i < kNumSpells; ++i)
        if (!gpGame->m_spellDisabledInfo[i] && akSpellTraits[i].m_level <= raid.maxLevel)
            choices[count++] = i;
    int spells[10], learned = 0, gift = -1;
    for (i = 0; i < raid.spells && i < 10 && count; ++i)
        spells[learned++] = choices[Random(0, count - 1)];
    if (raid.equipment) {
        count = 0;
        for (i = 7; i <= 122; ++i) {
            const TArtifactTraits& t = akArtifactTraits[i];
            if (!t.m_disabled && !gpGame->reservedArtifactInfo[i] &&
                t.m_class >= ArtifactClassTreasure && t.m_class <= ArtifactClassMinor &&
                t.m_comboType < 0)
                choices[count++] = i;
        }
        if (count)
            gift = choices[Random(0, count - 1)];
    }
    if (raid.experience)
        who->GiveExperience(raid.experience, true, false);
    if (!who->IsWieldingArtifact(eArtifactSpellbook))
        who->GiveArtifact(eArtifactSpellbook, false, false);
    for (i = 0; i < learned; ++i)
        who->AddSpell(SpellID(spells[i]));
    // HE:A4 uses both checks of GiveArtifact (common.cpp 4607-4622).
    if (gift >= 0)
        who->GiveArtifact(TArtifact(gift));
    // A specialty in Intelligence does not count here.
    static const int percent[] = { 100, 125, 150, 200 };
    who->mana = short(who->GetPrimarySkill(ePriSkillKnowledge) *
        percent[who->SSLevel[eSecSkillIntelligence]] / 10);
}

// Slots that nothing is drawn for keep the hero's own troops.
static bool armyFor(const hero& who, const RaidResult& raid, armyGroup& troops)
{
    int faction = who.hero_class / 2;
    if (faction < 0 || faction >= kNumTownTypes)
        return false;
    RaiderArmy e = { raid.weeks, raid.tier };
    RaiderArmyResult r = {{0}};
    int i;
    for (i = 0; i < 7; ++i) {
        e.base[i] = gDwellingType[faction][i];
        e.upgrades[i] = gDwellingType[faction][7 + i];
        if (!unitAvailable(e.base[i]) || !unitAvailable(e.upgrades[i]))
            return false;
        e.growth[i] = akCreatureTypeTraits[e.base[i]].growthRate;
        e.upgradeGrowth[i] = akCreatureTypeTraits[e.upgrades[i]].growthRate;
        r.creatures[i] = -1;
    }
    if (!emit(e, r))
        return false;
    troops = who.heroArmy;
    for (i = 0; i < 7; ++i) {
        if (r.creatures[i] >= 0 && !r.counts[i])
            troops.Dismiss(i);
        if (!r.counts[i])
            continue;
        if (!unitAvailable(r.creatures[i]))
            return false;
        troops.armies[i] = TCreatureType(r.creatures[i]);
        troops.numTroops[i] = r.counts[i];
    }
    return troops.HasCreatures();
}

void invaders()
{
    if (!handles(onRaid) || gpGame->day != 1 || gpGame->month <= 1)
        return;
    int color = kNumPlayers - 1;
    while (color >= 0 && (!gpGame->playerDead[color] ||
           gpGame->player[color].numHeroes || gpGame->player[color].numTowns))
        --color;
    if (color < 0)
        return;
    int team = read(InvaderTeam, 0) - 1;
    if (team < 0 || team >= kNumPlayers)
        team = freeTeam(true);
    playerData& p = gpGame->player[color];
    int day = gpGame->get_current_turn();
    int left = 0;
    for (int id = 0; id < kNumHeroes; ++id)
        left += freeFor(id, -1, NO_PLAYER);
    for (int i = 0; i < gpGame->townPool.size() && left > 0 && p.numHeroes < maxHeroes(); ++i) {
        town& site = gpGame->townPool[i];
        type_point point;
        if (!stageArmy(site, point))
            continue;
        Raid e = { day, site.playerOwner >= 0 && gpGame->IsHuman(site.playerOwner), site.playerOwner < 0,
                   site.IsCastle(), gpGame->sSetup.difficulty, Random(0, 99) };
        RaidResult raid = {0};
        if (!emit(e, raid) || !raid.invade)
            continue;
        int id = spareHero(-1, NO_PLAYER);
        if (id < 0)
            break;
        hero* who = gpGame->GetHero(THeroID(id));
        armyGroup troops;
        if (!armyFor(*who, raid, troops))
            continue;
        --left;
        if (gpGame->playerDead[color]) {
            revive(color, team, raid.resources, raid.days);
            if (team != 8)
                store(InvaderTeam, 0, team + 1);
        }
        settleHero(*who, color, point);
        for (int n = 0; n < 7; ++n)
            if (troops.armies[n] != who->heroArmy.armies[n] || troops.numTroops[n] != who->heroArmy.numTroops[n])
                setStack(who->heroArmy, n, troops.armies[n], troops.numTroops[n]);
        equip(who, raid);
        who->maxMobility = who->currMobility = who->GetMobility();
    }
}
}

namespace Era {
// The leader needs a clear centre and at least six clear neighbours.
//   1 4 7
//   2 @ 8
//   3 6 9
bool rogueSite(type_point point)
{
    if (point.x < 1 || point.y < 1 || point.x >= MAP_WIDTH-1 || point.y >= MAP_HEIGHT-1 ||
        point.z < 0 || point.z >= gpGame->GetNumMapLevels())
        return false;
    int count = 0;
    for (int i = 0; i < 9; ++i) {
        const NewmapCell& c = *gpGame->worldMap.cell(point.x+i/3-1, point.y+i%3-1, point.z);
        if (openField(c))
            ++count;
        else if (i == 4)
            return false;
    }
    return count >= 7;
}

static void equipRogue(hero& h, int day, int items)
{
    const THeroSpecificAbility& a = akHeroSpecificAbilities[h.id];
    // Option 788 stores its four curses as spell specialties numbered
    // 0 through 3. They do not teach the adventure spell with that number.
    const bool aura = read(Reborn, h.id) && a.m_type == eHeroAbilitySpell && unsigned(a.m_subject) < 4;
    RogueKit e = { day, h.GetPrimarySkill(ePriSkillKnowledge), h.SSLevel[eSecSkillWisdom],
                   a.m_type, aura ? -1 : a.m_subject, h.IsWieldingArtifact(eArtifactSpellbook) != 0 };
    RogueKitResult r = {0};
    if (!emit(e, r))
        return;
    if (r.book && !e.book)
        h.GiveArtifact(eArtifactSpellbook, false, false);
    int i;
    const bool specialist = e.specialty == eHeroAbilitySpell && unsigned(e.subject) < kNumSpells;
    if (r.learns && (specialist || h.IsWieldingArtifact(eArtifactSpellbook))) {
        if (specialist)
            h.AddSpell(a.m_subject);
        int pool[kNumSpells], count = 0;
        for (int spell = 0; spell < kNumSpells; ++spell)
            if ((akSpellTraits[spell].m_flags & SPELL_FLAG_COMBAT) && akSpellTraits[spell].m_level <= r.maxLevel &&
                !gpGame->m_spellDisabledInfo[spell])
                pool[count++] = spell;
        for (i = 0; i < r.spells && count; ++i)
            h.AddSpell(pool[Random(0, count-1)]);
    }
    const int minimum = h.GetPrimarySkill(ePriSkillKnowledge)*10;
    if (h.mana < minimum)
        h.mana = short(minimum);
    for (i = 0; i < items; ++i) {
        RogueGift gift = { day };
        RogueGiftResult prize = { ArtifactClassTreasure };
        if (!emit(gift, prize))
            return;
        int id = randomArtifact(prize.rarity);
        if (id >= 0)
            h.GiveArtifact(TArtifact(id), false, false);
    }
}

// The original's three lists: b and g for each place of the board, n for each
// player. A notice is the hero and one, or below zero the color of a gang
// that founded a kingdom.
enum BountyNewsKind { WantedNews, KingdomNews, OverNews };

static int boardSize()
{
    BountyBoard e = { MAP_WIDTH*MAP_HEIGHT*gpGame->GetNumMapLevels() };
    BountyBoardResult r = { 1 };
    emit(e, r);
    return min(r.slots, 8);
}

static int banditSeat()
{
    int p = read(Outlaws, 0) - 1;
    return p < kNumPlayers ? p : -1;
}

static void clearPlace(int place)
{
    int id = read(BanditHero, place) - 1;
    if (id >= 0)
        store(PriceOnHead, id, 0);
    store(BanditHero, place, 0);
}

static void postNotice(int notice)
{
    for (int i = 0; i < kNumPlayers; ++i) {
        const bool audience = !gpGame->playerDead[i] && (notice > 0 || gpGame->IsHuman(i));
        store(WantedNotice, i, audience ? notice : 0);
    }
}

static int freePlace(int places)
{
    for (int i = 0; i < places; ++i)
        if (!read(BanditHero, i))
            return i;
    return -1;
}

static bool news(int kind, const char* name, int reward, BountyNewsResult& r)
{
    BountyNews e = { kind };
    strncpy(e.hero, name, sizeof(e.hero) - 1);
    e.reward = reward;
    return emit(e, r);
}

bool spawnRogue(int owner, int id, type_point point, int day, const BountyResult& rule)
{
    if (id < 0 || id >= kNumHeroes || owner < 0 || owner >= kNumPlayers ||
        !freeFor(id, -1, NO_PLAYER) || !rogueSite(point))
        return false;
    playerData& p = gpGame->player[owner];
    if (p.numHeroes >= maxHeroes())
        return false;
    const int place = freePlace(boardSize());
    if (place < 0)
        return false;
    int i;
    hero& h = gpGame->heroPool[id];
    RogueArmy e = {day};
    for (i = 0; i < 147; ++i)
        e.fight[i] = akCreatureTypeTraits[i].baseFightValue;
    RogueArmyResult r = {{0}};
    if (!emit(e, r))
        return false;
    for (i = 0; i < 4; ++i)
        if (!unitAvailable(r.units[i]) || r.counts[i] <= 0)
            return false;
    if (!revive(&h))
        return false;
    if (rule.experience)
        h.GiveExperience(rule.experience, true, false);
    equipRogue(h, day, rule.equipment);
    if (!freeFor(id, -1, NO_PLAYER) || !rogueSite(point) ||
        p.numHeroes >= maxHeroes() || read(BanditHero, place))
        return false;
    h.heroArmy.Initialize();
    for (i = 0; i < 4; ++i)
        setStack(h.heroArmy, i, r.units[i], r.counts[i]);
    h.maxMobility = h.currMobility = h.GetMobility();
    // HE:P moves an unowned hero and HE:O only changes the roster. By the
    // first reveal OW:T has removed the vacant slot from its old team.
    if (gpGame->playerDead[owner])
        revive(owner, -1, rule.grant, 127);
    else
        gpGame->sMapHeader.teamInfo[owner] = -1;
    settleHero(h, owner, point);
    p.iDeathCountDown = 127;
    h.patrolX = point.x;
    h.patrolY = point.y;
    h.patrolRadius = char(rule.patrol);
    store(Outlaws, 0, owner+1);
    store(OutlawDay, 0, rule.nextDay);
    store(BanditHero, place, id+1);
    store(PriceOnHead, id, rule.reward);
    postNotice(id+1);
    return true;
}

static void supplyRogue(hero& h)
{
    RogueDay e = {0};
    int i;
    for (i = 0; i < 7; ++i)
        e.tier[i] = -1;
    RogueDayResult r = {{0}};
    if (!emit(e, r))
        return;
    playerData& p = gpGame->player[h.playerOwner];
    int add[] = {r.grant.wood, r.grant.mercury, r.grant.ore, r.grant.sulfur,
                 r.grant.crystal, r.grant.gems, r.grant.gold};
    for (i = 0; i < 7; ++i)
        if (p.resources[i] <= INT_MAX-add[i])
            p.resources[i] += add[i];
    if (h.experience <= INT_MAX - r.experience)
        h.GiveExperience(r.experience, true, false);
    // Option 725, lines 125-136. A promotion can reseed the stream
    // and change the army before the first occupied slot is read.
    e.phase = 1;
    for (i = 0; i < 7; ++i) {
        int type = h.heroArmy.armies[i];
        e.tier[i] = unitAvailable(type) && h.heroArmy.numTroops[i] > 0 ? akCreatureTypeTraits[type].level : -1;
    }
    RogueDayResult recruits = {{0}};
    if (!emit(e, recruits))
        return;
    for (i = 0; i < 7; ++i)
        if (e.tier[i] >= 0 && h.heroArmy.numTroops[i] <= INT_MAX-recruits.increase[i])
            h.heroArmy.numTroops[i] += recruits.increase[i];
}

// Lines 51 to 356, at the start of each player's day.
static void bountyDay(int player, bool announce)
{
    int seat = banditSeat();
    const int places = boardSize();
    // Option 725 reads c (WoG GetCurDate). The calendar uses three unsigned
    // words and the calculation stays in int beyond Complete's short turn.
    const int day = gpGame->day + (gpGame->week - 1) * DAYS_PER_WEEK +
        (gpGame->month - 1) * DAYS_PER_MONTH;
    const bool human = gpGame->IsHuman(player) != 0;
    int i;
    // A player can leave after a notice was posted. Also discard old
    // notices for a bounty already claimed or a gang no longer in play.
    for (i = 0; i < kNumPlayers; ++i) {
        const int wanted = read(WantedNotice, i);
        const bool expired = wanted > 0 && (seat < 0 || gpGame->heroPool[wanted-1].playerOwner != seat ||
                                             !read(PriceOnHead, wanted-1));
        if (expired || (wanted && gpGame->playerDead[i]))
            store(WantedNotice, i, 0);
    }
    if (seat >= 0 && gpGame->player[seat].numTowns > 0) {
        for (i = 0; i < places; ++i) {
            int id = read(BanditHero, i) - 1;
            if (id >= 0)
                gpGame->heroPool[id].patrolRadius = -1;
            clearPlace(i);
        }
        postNotice(KingdomNotice - seat);
        // Line 78 repeats the team assignment when an outlaw takes a town.
        gpGame->sMapHeader.teamInfo[seat] = -1;
        // 255 days are -1 for the game, no limit.
        gpGame->player[seat].iDeathCountDown = -1;
        store(Outlaws, 0, 0);
        store(OutlawDay, 0, day + 3);
        seat = -1;
    } else if (seat >= 0) {
        int kept = 0;
        for (i = 0; i < places; ++i) {
            int id = read(BanditHero, i) - 1;
            if (id < 0)
                continue;
            if (!gpGame->playerDead[seat] && gpGame->heroPool[id].playerOwner == seat)
                ++kept;
            else
                clearPlace(i);
        }
        if (!kept) {
            postNotice(0);
            store(Outlaws, 0, 0);
            seat = -1;
        }
        if (player == seat)
            for (i = 0; i < places; ++i) {
                int id = read(BanditHero, i) - 1;
                if (id >= 0)
                    supplyRogue(gpGame->heroPool[id]);
            }
    }

    if (seat >= 0) {
        bool other = false;
        for (i = 0; i < kNumPlayers; ++i)
            if (i != seat && i != player && !gpGame->playerDead[i] && !gpGame->OnSameTeam(i, player))
                other = true;
        if (!other) {
            for (i = places - 1; i >= 0; --i) {
                int id = read(BanditHero, i) - 1;
                if (id >= 0 && gpGame->heroPool[id].playerOwner >= 0)
                    gpGame->heroPool[id].Deallocate(true, false);
                clearPlace(i);
            }
            postNotice(0);
            store(Outlaws, 0, 0);
            BountyNewsResult words = {{0}};
            if (human && announce && news(OverNews, "", 0, words) && words.message[0])
                NormalDialog(words.message, NORMAL_DIALOG_DEFAULT);
            return;
        }
    }

    const int notice = read(WantedNotice, player);
    if (notice > 0) {
        hero& h = gpGame->heroPool[notice-1];
        const bool shown = human && announce;
        if (seat >= 0 && h.playerOwner == seat) {
            BountyNewsResult words = {{0}};
            if (shown && !gbGoSolo && news(WantedNews, h.name, read(PriceOnHead, h.id), words))
                showWanted(h, words);
            gpGame->SetVisibility(h.mapX, h.mapY, h.mapZ, player, 3, false);
            if (shown)
                gpAdvManager->showPlace(h.get_location(), 5000);
        }
        store(WantedNotice, player, 0);
    } else if (notice < 0 && human) {
        const int color = KingdomNotice - notice;
        BountyNewsResult words = {{0}};
        if (announce && !gbGoSolo && news(KingdomNews, "", 0, words))
            showKingdom(color, words);
        store(WantedNotice, player, 0);
    }

    if (!human || freePlace(places) < 0)
        return;
    if (seat < 0) {
        for (i = 0; i < kNumPlayers; ++i)
            if (gpGame->playerDead[i] && !gpGame->player[i].numHeroes && !gpGame->player[i].numTowns)
                break;
        if (i == kNumPlayers)
            return;
        seat = i;
    }
    // Invaders may already occupy all eight slots. Try again on a
    // later turn without reserving the color, a hero or a board entry.
    if (gpGame->player[seat].numHeroes >= maxHeroes())
        return;
    Bounty e = { day, read(OutlawDay, 0) };
    BountyResult r = {0};
    if (!emit(e, r) || !r.spawn)
        return;
    int id = spareHero(-1, NO_PLAYER);
    if (id < 0)
        return;
    for (i = 0; i < 30; ++i) {
        int x = Random(1, MAP_WIDTH-2);
        int y = Random(1, MAP_HEIGHT-2);
        type_point point(x, y, Random(0, gpGame->GetNumMapLevels()-1));
        if (rogueSite(point)) {
            spawnRogue(seat, id, point, day, r);
            break;
        }
    }
}

void bountyTurn(int player, bool announce)
{
    if (!handles(onBounty) || player < 0 || player >= kNumPlayers || gpGame->playerDead[player])
        return;
    bountyDay(player, announce);
    // Give each remaining player a chance to see the gang before it moves.
    if (player != banditSeat())
        return;
    for (int i = 0; i < kNumPlayers; ++i) {
        int notice = read(WantedNotice, i);
        if (notice > 0)
            gpGame->heroPool[notice-1].currMobility = 0;
    }
}

// A defeated hero retains his old coordinates. Check the actual cell
// before allowing placement, including heroes already reserved in a tavern.
bool canRecruitCaptive(const hero& who, type_point home)
{
    return unsigned(home.x) < MAP_WIDTH && unsigned(home.y) < MAP_HEIGHT &&
        unsigned(home.z) < gpGame->GetNumMapLevels() && canReserveHero(who.id) &&
        gpGame->heroAllocInfo[who.id] == hero::HERO_AVAILABILITY_FREE &&
        openField(*gpGame->get_cell(home));
}

// Option 725, lines 574 and 584. The roster change is already committed.
void placeCaptive(hero& who, int owner, type_point home)
{
    // A decisive defeat emptied the captive's army.
    if (!who.heroArmy.HasCreatures())
        setStack(who.heroArmy, 0, eCreatureRogue, 1);
    who.patrolX = who.patrolY = hero::kPatrolNone;
    who.patrolRadius = -1;
    who.maxMobility = who.GetMobility();
    who.currMobility = 0;
    who.mapX = home.x;
    who.mapY = home.y;
    who.mapZ = home.z;
    if (owner == giCurPlayer)
        gpAdvManager->TeleportTo(&who, home, "telptout.wav", false, true, false);
    else
        who.obscure_cell();
}

} // namespace Era
