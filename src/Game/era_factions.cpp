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
#include "era_party.h"
#include "era_charter.h"
#include "era_cells.h"
#include "era_options.h"
#include "era_rules.h"
#include "soundmgr.h"
#include "era_editor.h"
#include "era_specialty.h"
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
    if (!gpGame || !running() || gpGame->sMapHeader.numTeams)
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
    if (!running() || gpGame->sMapHeader.numTeams)
        return;
    for (int i = 0; i < kNumPlayers; ++i) {
        int team = read(StartingAlliance, i);
        if (team == -1)
            gpGame->sMapHeader.teamInfo[i] = -1;
        else if (team > 0 && team <= kNumPlayers)
            gpGame->sMapHeader.teamInfo[i] = char(team - 1);
    }
}

// The map already resolved these objectives before the team editor ran.
// Keep a designated opponent hostile and a protected hero/town on the
// sole human team. Reject a bad partition before changing any sight.
bool playableTeams(const int* teams)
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

static void activate(int color, int team, int days);

static bool ensurePlayer(int player)
{
    if (player<0 || !gpGame->playerDead[player])
        return true;
    int team=freeTeam();
    if (team<0)
        return false;
    activate(player,team,7);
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
bool handTown(town& city, int recipient)
{
    const int id = city.id, giver = city.playerOwner;
    hero* guard = gpGame->GetHero(city.garrisonHero);
    hero* guest = gpGame->GetHero(city.occupyingHero);
    if ((guard && (guard->playerOwner != giver || guard == guest)) || (guest && guest->playerOwner != giver))
        return false;
    if (recipient != NO_PLAYER) {
        const playerData& to = gpGame->player[recipient];
        if (to.numTowns >= playerData::TOWN_SLOT_COUNT || (guest && to.numHeroes >= maxHeroes()))
            return false;
    }
    if (guest && !assignHero(*guest, recipient))
        return false;

    // ClaimTown clears the defending army, which belongs to the garrison
    // hero when present. The town's own guards are a separate army.
    armyGroup& defenders = city.get_army();
    const armyGroup guards = defenders;
    s_handover = true;
    gpGame->ClaimTown(id, recipient, false, false);
    s_handover = false;
    defenders = guards;
    if (guard) {
        guard->playerOwner = char(recipient);
        gpGame->heroAllocInfo[guard->id] = char(recipient);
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

bool vacant(int color)
{
    return gpGame->playerDead[color] && !gpGame->player[color].numHeroes && !gpGame->player[color].numTowns;
}

int vacantColor()
{
    int color = kNumPlayers - 1;
    while (color >= 0 && !vacant(color))
        --color;
    return color;
}

int freeTeam()
{
    int used[kNumPlayers], count = 0;
    for (int player = 0; player < kNumPlayers; ++player) {
        if (gpGame->playerDead[player])
            continue;
        int id = gpGame->sMapHeader.teamInfo[player];
        if (std::find(used, used + count, id) == used + count)
            used[count++] = id;
    }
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

// A tavern must respect this player's availability bit. NO_PLAYER asks for a
// hero who comes another way. Nobody can take a reserved or deployed one.
static bool freeFor(int id, int player)
{
    return gpGame->heroAllocInfo[id] == hero::HERO_AVAILABILITY_FREE &&
           (player == NO_PLAYER || gpGame->m_heroPoolMap[id][player]) && available(id);
}

// The new player keeps the personality of the seat; nothing is drawn for it.
static void activate(int color, int team, int days)
{
    playerData& p = gpGame->player[color];
    gpGame->playerDead[color] = false;
    gpGame->sMapHeader.teamInfo[color] = char(team);
    p.isHuman = false;
    p.iDeathCountDown = (signed char)days;
    for (int i = 0; i < NUM_RESOURCES; ++i)
        p.resources[i] = 0;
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

bool unplacedExtensionHero(int id)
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

void offerExtensionHeroes()
{
    if (extensionHeroes())
        for (int id=eHeroSirMullich; id<kNumHeroes; ++id)
            if (unplacedExtensionHero(id))
                gpGame->heroAllocInfo[id]=hero::HERO_AVAILABILITY_FREE;
}

bool offerHero(int id, int player)
{
    if (!unplacedExtensionHero(id))
        return false;
    gpGame->m_heroPoolMap[id].reset();
    gpGame->m_heroPoolMap[id].set(player);
    gpGame->heroAllocInfo[id]=hero::HERO_AVAILABILITY_FREE;
    return true;
}

bool canRecruit(int id, int player)
{
    return freeFor(id, player);
}

bool enterPlayer(int color, int days, int ally)
{
    const int team = ally < 0 ? freeTeam() : gpGame->sMapHeader.teamInfo[ally];
    if (!vacant(color) || team < 0)
        return false;
    activate(color, team, days);
    return true;
}

bool captureTown(town& site, int player)
{
    // CA:O goes the way of a conquest: the troops that held the town are gone.
    // At map start the game suppresses capture records. The CA:O
    // receiver still puts each transfer in the other players' replay.
    if (gbInNewGameSetup)
        gpGame->record_claim_town(site.id, player);
    gpGame->ClaimTown(site.id, player, false, false);
    site.builtThisTurn = 0;
    playerData& p = gpGame->player[player];
    if (p.currTown < 0)
        p.currTown = site.id;
    return site.playerOwner == player;
}

bool stationHero(town& site, hero& who)
{
    const int player = site.playerOwner;
    if (unsigned(player) >= kNumPlayers || site.occupyingHero >= 0 || !available(who.id) ||
        gpGame->player[player].numHeroes >= playerData::HERO_SLOT_COUNT)
        return false;
    if (!who.heroArmy.HasCreatures())
        gpGame->SetRandomHeroArmies(who.id, false, false);
    // HE:P/O puts the hero in the roster without changing the map's
    // starting hero count or recording a hire.
    who.assignMapPosition(player, site.get_location(), true);
    site.occupyingHero = who.id;
    gpGame->SetVisibility(who.mapX,who.mapY,who.mapZ,player,who.GetVisibility(),false);
    if (gpGame->player[player].currHero < 0)
        gpGame->player[player].currHero = who.id;
    return true;
}

bool freeHero(const hero& who, int color)
{
    if (unsigned(color) >= kNumPlayers || !available(who.id) || !gpGame->m_heroPoolMap[who.id][color] ||
        who.id != gpGame->GetHero(THeroID(who.id))->id || who.is_on_map() || who.playerOwner != NO_PLAYER)
        return false;
    for (int i = 0; i < kNumPlayers; ++i) {
        const playerData& other = gpGame->player[i];
        if (!gpGame->playerDead[i] && (other.recruits[0] == who.id || other.recruits[1] == who.id))
            return false;
    }
    return true;
}

bool hireHero(town& site, hero& who, int gold)
{
    const int color = site.playerOwner;
    if (unsigned(color) >= kNumPlayers || site.occupyingHero >= 0 || !site.HasBuilding(TAVERN_ID, false) ||
        !gpAdvManager || !gpAdvManager->advWindow)
        return false;
    playerData& player = gpGame->player[color];
    const type_point spot = site.get_location();
    const NewmapCell* cell = gpGame->get_cell(spot);
    if ((player.recruits[0] != who.id && player.recruits[1] != who.id) || who.playerOwner != NO_PLAYER ||
        who.is_on_map() || player.FindHero(who.id) >= 0 || player.resources[GOLD] < gold ||
        player.numHeroes >= min(maxHeroes(), int(playerData::HERO_SLOT_COUNT)) ||
        cell->type != TOWN || !cell->is_trigger || gpGame->GetTownId(spot.x, spot.y, spot.z) != site.id)
        return false;
    player.resources[GOLD] += gHeroGoldCost - gold;
    site.hire(&who, color);
    return true;
}

bool clearLand(const NewmapCell& c)
{
    return c.GroundSet < eTerrainWater && c.Passable && !c.IsBlocked && !c.is_trigger && c.type == NOTHING;
}

bool idleHero(int id)
{
    return freeFor(id, NO_PLAYER);
}

bool enlistHero(hero& who, int player, const type_point& at)
{
    if (!canReserveHero(who.id) || gpGame->heroAllocInfo[who.id] != hero::HERO_AVAILABILITY_FREE ||
        gpGame->playerDead[player] ||
        gpGame->player[player].numHeroes >= maxHeroes() || !clearLand(*gpGame->get_cell(at)))
        return false;
    settleHero(who, player, at);
    if (gpGame->IsHuman(player))
        gpGame->SetVisibility(at.x, at.y, at.z, player, who.GetVisibility(), false);
    who.maxMobility = who.currMobility = who.GetMobility();
    return true;
}

} // namespace Era
