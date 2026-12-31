#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "objnames.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_none.h"
#include "era_creature_bank.h"
#include "era_bank_rewards.h"
#include "era_dwelling_types.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_career.h"
#include "era_dialog.h"
#include "era_editor.h"
#include "era_input.h"
#include "era_skills.h"
#include "era_undressed.h"
#include "era_trainer.h"
#include "era_buttons.h"
#include "era_window.h"
#include "era_factions.h"
#include "era_commanders.h"
#include "era_garrison.h"
#include "era_sites.h"
#include "era_troops.h"
#include "era_calendar.h"
#include "advmgr.h"
#include "bitmap16.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "inputmgr.h"
#include "message.h"
#include "remote.h"
#include "soundmgr.h"
#include "townmgr.h"
#include "creature_bank.h"
#include "seerhut.h"
#include "era_store.h"
#include "bridge.h"
#include "state.h"
#include "text_compare.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Fields of TrainerState after the switches.
enum { ToolChoice=6, ObjectKind, ObjectSubtype, OwnerChoice };
enum { LastTool=9, Tools };
enum { SwitchedOff=-1, SwitchedOn=1 };  // 0 before anybody uses the switch

static bool s_trainer;
static bool s_coordinates;
// Which of the texts for a refused change applies.
enum Problem { NoProblem=-1, NotPossible, NoHero, HeroAway };
static int s_problem;
// The change worked, but the original plays no sound for it.
static bool s_quiet;

void startTrainer(bool active)
{
    active=active && localDevelopment();
    s_trainer=active && subscribed(onEditDialog,"development_editor");
    // Inspection preferences live for this session, never in the saved game.
    s_coordinates=active && moduleSetting("development_tiles")>0;
    if (s_trainer) {
        store(TrainerState,ShowEvents,false);
        store(TrainerState,Passability,false);
    }
}

bool trainingOption(TrainerOption option)
{
    if (option==Coordinates)
        return s_coordinates;
    return s_trainer && localDevelopment() &&
           (option==Multicast || giCurPlayer==gpGame->GetLocalPlayerGamePos()) && read(TrainerState,option)>0;
}

static int currentTool()
{
    int tool=read(TrainerState,ToolChoice);
    return unsigned(tool)<Tools ? tool : LastTool;
}

struct TileView { int object, subtype, hero, city; };

static TileView inspectTile(const type_point& point)
{
    NewmapCell* tile=gpGame->get_cell(point);
    // A mobile hero is temporarily absent from the cell. An obscuring
    // hero leaves the subtype in place and retains the underlying type.
    TileView e={ tile->get_map_object(), tile->objectIndex, eHeroNone, CatalogIdNone };
    if (tile->type==HERO)
        e.hero=tile->extraInfo;
    else if (gpCurPlayer && gpGame->GetCurrHero() && gpGame->GetCurrHero()->get_location()==point)
        e.hero=gpGame->GetCurrHeroId();
    if (e.object==TOWN) {
        NewmapCell* gate=tile->cell_is_trigger() ? tile : tile->get_trigger_cell();
        if (gate && gate->get_map_object()==TOWN && gate->get_map_extraInfo()<gpGame->townPool.size())
            e.city=gate->get_map_extraInfo();
    }
    return e;
}

// Who stands there: "  Hero #12  Town #3".
static std::string tilePeople(const TileView& tile)
{
    std::string text;
    if (tile.hero>=0)
        text+=format_string("  Hero #%d",tile.hero);
    if (tile.city>=0)
        text+=format_string("  Town #%d",tile.city);
    return text;
}

void tileHint(int x,int y,int z)
{
    if (!s_coordinates || !localDevelopment() || giCurPlayer!=gpGame->GetLocalPlayerGamePos() ||
        !mapExtra || unsigned(x)>=MAP_WIDTH || unsigned(y)>=MAP_HEIGHT ||
        unsigned(z)>=gpGame->GetNumMapLevels() || !(::GetMapExtra(x,y,z)&(1<<giCurPlayer)))
        return;
    const TileView tile=inspectTile(type_point(x,y,z));
    const std::string text=format_string("  (%d,%d,%d)  Object %d/%d",x,y,z,tile.object,tile.subtype)+tilePeople(tile);
    strncat(gText,text.c_str(),sizeof(gText)-1-strlen(gText));
}

// One part of a tinted pixel. "most" is its highest value, "more" the quarters of the color.
static int tinted(int old,int most,int more,bool color)
{
    return (old*(4-more)+(color ? most*more : 0)+2)>>2;
}

// "TrainerX Native.era" draws over each revealed square after its shroud.
// A blocked square gets a quarter of red and at its rim a half, an entrance the
// same of yellow. Others stay as they are.
//
//   +--------+  rim, one pixel: (2 * map + 2 * color) / 4
//   |  32 x  |
//   |     32 |  inside:         (3 * map + color) / 4
//   +--------+
static void tint(int left,int top,bool entrance)
{
    Bitmap16Bit* screen=gpWindowManager->screenBitmap;
    for (int y=max(top,int(ADVENTURE_VIEW_TOP)); y<min(top+32,int(gScreen.mapViewBottom)); ++y) {
        for (int x=max(left,int(ADVENTURE_VIEW_LEFT)); x<min(left+32,int(gScreen.mapViewRight)); ++x) {
            const int more=x==left || x==left+31 || y==top || y==top+31 ? 2 : 1;
            if (TrueColorScreen()) {
                TPixel32& pixel=*screen->GetMap32(x,y);
                pixel=MakePixel32(tinted(RedOfPixel32(pixel),255,more,true),tinted(GreenOfPixel32(pixel),255,more,entrance),
                    tinted(BlueOfPixel32(pixel),255,more,false));
            } else {
                unsigned short& pixel=*screen->GetMap(x,y);
                pixel=static_cast<unsigned short>(tinted(pixel>>11,31,more,true)<<11 |
                    tinted(pixel>>5 & 63,63,more,entrance)<<5 | tinted(pixel & 31,31,more,false));
            }
        }
    }
}

// The marker of the map editor for an event that the player can meet, also under
// a hero. Its square is the right half of the picture.
static void markEvent(int left,int top)
{
    static CSprite* s_event;
    if (!s_event)
        s_event=ResourceManager::TrainerEventMarker();
    const int x=max(left-32,int(ADVENTURE_VIEW_LEFT)),y=max(top,int(ADVENTURE_VIEW_TOP));
    const int width=min(left+32,int(gScreen.mapViewRight))-x,height=min(top+32,int(gScreen.mapViewBottom))-y;
    if (!s_event || width<=0 || height<=0)
        return;
    s_event->DrawAdvObjShadow(0,x-left+32,y-top,width,height,gpWindowManager->screenBitmap,x,y,false);
    s_event->DrawAdvObj(0,x-left+32,y-top,width,height,gpWindowManager->screenBitmap,x,y,false);
}

TrainerOverlay::TrainerOverlay(int level)
    : m_level(level), m_playerBit(0), m_events(trainingOption(ShowEvents)),
      m_pass(trainingOption(Passability))
{
    if ((!m_events && !m_pass) || gbAllBlack || !gpGame || unsigned(level)>=gpGame->GetNumMapLevels())
        return;
    const int player=gpGame->GetLocalPlayerGamePos();
    if (unsigned(player)<kNumPlayers)
        m_playerBit=1<<player;
}

void TrainerOverlay::showMapFlags(int x,int y,int left,int top) const
{
    if (!m_playerBit || unsigned(x)>=MAP_WIDTH || unsigned(y)>=MAP_HEIGHT ||
        !(::GetMapExtra(x,y,m_level) & m_playerBit))
        return;
    const NewmapCell* c=gpGame->worldMap.cell(x,y,m_level);
    if (m_pass && (c->is_trigger || c->IsBlocked))
        tint(left,top,c->is_trigger);
    if (m_events && c->type!=BOAT && c->get_map_object()==EVENT) {
        const u32 extra=c->get_map_extraInfo();
        if (reinterpret_cast<const EventInfo&>(extra).allow_player & m_playerBit)
            markEvent(left,top);
    }
}

static void allowHeroSpell(combatManager& battle,int side)
{
    battle.bSpellsCast[side]=false;
    if (side==battle.currControl && !battle.IsQuickCombat() && battle.mainWindow &&
        battle.Heroes[side] && battle.Heroes[side]->IsWieldingArtifact(eArtifactSpellbook))
        battle.mainWindow->WidgetClearStatus(TCombatWindow::COMBAT_CAST_SPELL_ID,
            widget::WIDGET_DIMMED|widget::WIDGET_UPDATE);
}

void trainerAfterCast(combatManager& battle)
{
    if (battle.giNextAction!=COMBAT_ACTION_CAST_SPELL || !trainingOption(Multicast))
        return;
    const int side=battle.currControl;
    if (unsigned(side)<2 && battle.IsLocalHuman[side] && !battle.IsHuman[1-side])
        allowHeroSpell(battle,side);
}

static bool battleAction(const EditDialogResult& change,bool draw)
{
    if (!gpCombatManager || unsigned(gpCombatManager->currControl)>=2)
        return false;
    combatManager& b=*gpCombatManager;
    int side=b.currControl;
    if (!b.IsLocalHuman[side] || b.bBattleOver)
        return false;
    switch (change.command) {
    case EditMulticast: {
        // Lines 4697 to 4716. Turning off the option leaves the last
        // cast mark as it was when the switch was pressed.
        const bool enable=!trainingOption(Multicast);
        store(TrainerState,Multicast,enable);
        if (enable && b.Heroes[side])
            allowHeroSpell(b,side);
        return true;
    }
    case EditDamage: {
        const int enemy=change.value ? 1-side : side;
        if (draw)
            b.TurnOffHighlighter(true);
        // BM:K deals finite damage to each eligible stack. Only after
        // all the hits does the battle resolve the deaths (4753 to 4763).
        for (int i=0;i<b.numArmies[enemy];++i) {
            army& target=b.Armies[enemy][i];
            if (target.armyType>eCreatureNone && target.numTroops>0 && !Catalog::creatureSiege(target.armyType))
                target.Damage(2000000000);
        }
        b.PowEffect(eSpellEffectNone,true);
        return true;
    }
    }
    return false;
}

static const char* entryName(int command,int id,bool plural)
{
    switch (command) {
    case EditSelectHero:
        return id<kNumHeroes ? gpGame->GetHero(THeroID(id))->get_name() : NULL;
    case EditTroops:
    case EditHenchUnit:
        if (!unitAvailable(id) && !Catalog::creatureSiege(id))
            return NULL;
        return plural ? akCreatureTypeTraits[id].m_plural_name : akCreatureTypeTraits[id].m_name;
    case EditGear:
        // The picture table skips 144 and 145. The typed selector includes
        // their WoG entries "-1" and "-2" (trainer.erm 2357, 2365).
        if (unsigned(id)>=kNumArtifactTypes || !akArtifactTraits[id].m_name || !*akArtifactTraits[id].m_name)
            return NULL;
        return akArtifactTraits[id].m_name;
    case EditScroll: case EditSpells:
        return id<kNumSpells ? akSpellTraits[id].m_name : NULL;
    case EditSkills:
        return id<kNumSecSkills ? akSSkillTraits[id].m_name : NULL;
    }
    return NULL;
}

// A line that starts with a digit is tried as a number first. A name must
// match completely, in capital or small letters.
static int identify(int command,const char* text)
{
    int id;
    if (isdigit((unsigned char)(text[0]))) {
        double number=atof(text);
        id=number<1000 ? int(number) : 1000;
        if (id<kNumCreatureAndSiegeWeaponTypes && entryName(command,id,false))
            return id;
    }
    for (id=0;id<kNumCreatureAndSiegeWeaponTypes;++id)
        for (int plural=0;plural<2;++plural) {
            const char* name=entryName(command,id,plural!=0);
            if (name && *name && !compareIgnoringCase(name,text)) {
                // Two heroes have this name. The living one is not in most games.
                if (command==EditSelectHero && id==eHeroLordHaart &&
                    gpGame->heroAllocInfo[id]==hero::HERO_AVAILABILITY_RESERVED)
                    return eHeroLordHaartLich;
                return id;
            }
        }
    return -1;
}

// A Commander has six skills with ranks up to five and as many places for gear.
enum { MagicPower=4, MostPower=5 };

static bool trainCommander(hero* h,const EditDialogResult& r)
{
    Commander c;
    if (!commanderState(h,c))
        return false;
    int v=r.value;
    switch (r.command) {
    case EditCommander:
        if (v!=CommanderStatusAlive && !(v==CommanderStatusDead && c.status==CommanderStatusAlive))
            return false;
        c.status=v;
        break;
    case EditCommandClass:
        if (unsigned(v)>eTownConflux)
            return false;
        c.status=CommanderStatusAlive;
        c.faction=v;
        break;
    case EditCommandLevel:
        v=max(1,min(74,v));
        c.level=v-1;
        c.experience=hero::GetExperience(v);
        break;
    case EditCommandPower:
        if (unsigned(r.index)>=CommanderSkills || unsigned(v)>MostPower)
            return false;
        // The arrows adjust S4 and S6 by the same step. Alt and
        // the wheel set both absolutely (trainer.erm 2905, 3572).
        if (r.index==MagicPower)
            c.resistanceRank = r.mode==EditDialogResultModeSet ? v :
                max(0,min(int(MostPower),c.resistanceRank+v-c.skills[MagicPower]));
        c.skills[r.index]=v;
        break;
    case EditCommandGear:
        // The object is the item, 0 for none, and the amount its victories.
        if (unsigned(r.index)>=CommanderSkills ||
            (r.object && !Catalog::itemCommanderGear(r.object)))
            return false;
        c.equipment[r.index]=r.object ? r.object : eArtifactNone;
        c.battles[r.index]=min(SHRT_MAX,r.amount);
        break;
    default:
        return false;
    }
    saveCommander(h->id,c);
    return true;
}

// Stack experience belongs to the rules too. These are the limits of
// era/rules/battle/troop_training.luau: what a creature needs for a rank from
// 0 to 10, and for 11 the most that it can hold.
static const char s_points[]="ranks.experience";
enum { HighestRank=10, FullRank };

static int rankNeeds(int unit,int rank)
{
    static const int steps[]={0,1000,2000,3200,4600,6200,8000,10000,12200,14700,17500};
    static const int reserve[]={12250,21000,26250,28000,26250,21000,12250,14700};
    const bool elite=Catalog::creatureNeutralDragon(unit) || unit==eCreatureDracolich || Catalog::creatureEighthLevel(unit) ||
        (unitAvailable(unit) && Catalog::creatureEmissary(unit));
    const int level=akCreatureTypeTraits[unit].level;
    const int tier=elite ? 8 : unsigned(level)<7 ? level+1 : 7;
    const int limit=elite ? 147000 : tier*steps[HighestRank];
    return rank>HighestRank ? limit+reserve[tier-1] : int(i64(steps[rank])*limit/steps[HighestRank]);
}

static int rankAt(int unit,int points)
{
    int rank=0;
    while (rank<FullRank && points>=rankNeeds(unit,rank+1))
        ++rank;
    return rank;
}

static int trainedPlace(const armyGroup& group,int slot)
{
    return unsigned(slot)<armyGroup::ARMY_GROUP_SLOT_COUNT && group.numTroops[slot]>0 &&
        unitAvailable(group.armies[slot]) ? Troops::place(group,slot) : -1;
}

int training(const armyGroup& group,int slot,int& maximum)
{
    const int place=trainedPlace(group,slot);
    maximum=place<0 ? 0 : rankNeeds(group.armies[slot],FullRank);
    return place<0 ? 0 : Troops::get(place,s_points);
}

// Set or add points, or go to a rank.
bool editTraining(hero* who,int slot,int value,bool ranks,bool assign,bool& changedRank)
{
    static const Store::Share average={Store::ShareAverage,0,75};
    changedRank=false;
    bool changed=false;
    for (int i=0;who && i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i) {
        const int place=slot<0 || slot==i ? trainedPlace(who->heroArmy,i) : -1;
        if (place<0)
            continue;
        const int unit=who->heroArmy.armies[i], points=Troops::get(place,s_points), old=rankAt(unit,points);
        const int rank=max(0,min(int(FullRank),value+(assign ? 0 : old)));
        const i64 next=ranks ? rankNeeds(unit,rank) : assign ? i64(value) : i64(points)+value;
        changedRank=changedRank || (ranks && rank!=old);
        Store::share(s_points,average);
        const i64 most=rankNeeds(unit,FullRank);
        const i64 kept=next<0 ? 0 : next>most ? most : next;
        Troops::set(place,s_points,int(kept));
        changed=true;
    }
    return changed;
}

// The record belongs to the rules, see era/rules/heroes/henchmen.luau.
enum { HenchUnit, HenchStatus, HenchExperience, HenchBanner };
static const char* const s_hench[]={"henchman.unit","henchman.status","henchman.experience","henchman.banner"};

static bool henchState(int id,Henchman& n)
{
    if (!providerId("henchmen"))
        return false;
    n.unit=Store::get(s_hench[HenchUnit],Store::ScopeCareer,id)-1;
    n.status=Store::get(s_hench[HenchStatus],Store::ScopeCareer,id);
    n.experience=Store::get(s_hench[HenchExperience],Store::ScopeCareer,id);
    n.banner=Store::get(s_hench[HenchBanner],Store::ScopeCareer,id)-1;
    n.stackXP=Store::get("henchman.training",Store::ScopeHero,id);
    return true;
}

static bool trainHench(hero* h,const EditDialogResult& r)
{
    Henchman n;
    if (!henchState(h->id,n))
        return false;
    if (r.command==EditHenchUnit) {
        if (!unitAvailable(r.value))
            return false;
        Store::set(s_hench[HenchUnit],Store::ScopeCareer,h->id,r.value+1);
        Store::set(s_hench[HenchStatus],Store::ScopeCareer,h->id,HenchmanStatusActive);
    } else
        Store::set(s_hench[HenchExperience],Store::ScopeCareer,h->id,r.value);
    return true;
}

static bool ownsItem(const hero* h,int item)
{
    int i;
    for (i=0;i<kNumArtifactSlots;++i)
        if (h->get_artifact(TArtifactSlot(i)).type==item)
            return true;
    for (i=0;i<HERO_BACKPACK_CAPACITY;++i)
        if (h->get_backpack(i).type==item)
            return true;
    return false;
}

static void removeAll(hero* h,int item)
{
    int i;
    for (i=0;i<kNumArtifactSlots;++i)
        if (h->get_artifact(TArtifactSlot(i)).type==item)
            h->remove_artifact(TArtifactSlot(i));
    for (i=0;i<HERO_BACKPACK_CAPACITY;++i)
        if (h->get_backpack(i).type==item)
            h->clearBackpackSlot(i);
}

static void giveBook(hero* h)
{
    if (!ownsItem(h,eArtifactSpellbook))
        h->GiveArtifact(type_artifact(eArtifactSpellbook),false,false);
}

enum { AllPages=-1, PagePlaces=18 };

// trainer.erm 639-705. A page has 18 places. Free places repeat Magic Arrow
// and Visions; Titan's Lightning Bolt closes the page of Air.
static int trainerSpell(int page,int place)
{
    static const TSpellSchool schools[]={eSchoolAir,eSchoolFire,eSchoolWater,eSchoolEarth};
    int count=0;
    for (int i=0;i<kNumSpells;++i)
        if (i!=eSpellTitansLightningBolt && i!=eSpellMagicBolt && i!=eSpellIdentify &&
            akSpellTraits[i].m_school==schools[page] && count++==place)
            return i;
    if (!page && place==PagePlaces-1)
        return eSpellTitansLightningBolt;
    return (place-count+page%2)%2 ? eSpellIdentify : eSpellMagicBolt;
}

static bool onPage(int page,int spell)
{
    if (spell!=eSpellTitansLightningBolt)
        for (int place=0;place<PagePlaces;++place)
            if (trainerSpell(page,place)==spell)
                return true;
    return false;
}

static void spells(hero* h,int page,bool learn)
{
    if (learn)
        giveBook(h);
    bool changed=false;
    for (int i=0;i<kNumSpells;++i)
        if (page>=0 ? onPage(page,i) : !learn || i!=eSpellTitansLightningBolt) {
            changed=changed || h->is_in_spellbook(SpellID(i))!=learn;
            if (learn)
                h->AddSpell(i);
            else
                h->ForgetSpell(SpellID(i));
        }
    // A page that stays as it is makes no sound (869).
    s_quiet=page>=0 && !changed;
}

// The ordinary sight and darkness operations affect whole teams. Editing
// discovery is private to this player, even when allied to an AI.
static void discovery(int player,bool reveal)
{
    const unsigned short bit=1<<player;
    for (int z=0;z<gpGame->GetNumMapLevels();++z)
        for (int y=0;y<MAP_HEIGHT;++y)
            for (int x=0;x<MAP_WIDTH;++x) {
                unsigned short& bits=*GetMapExtraPtr(x,y,z);
                if (reveal)
                    bits|=bit;
                else
                    bits&=~bit;
            }
}

// As in SetVisibility, include all tile centers within radius + 1/2.
static void sight(int player,int x,int y,int z,int radius)
{
    if (unsigned(x)>=MAP_WIDTH || unsigned(y)>=MAP_HEIGHT || unsigned(z)>=gpGame->GetNumMapLevels())
        return;
    for (int j=max(0,y-radius);j<=min(MAP_HEIGHT-1,y+radius);++j)
        for (int i=max(0,x-radius);i<=min(MAP_WIDTH-1,x+radius);++i)
            if ((i-x)*(i-x)+(j-y)*(j-y)<=radius*(radius+1))
                *GetMapExtraPtr(i,j,z)|=1<<player;
}

static void hideMap(int player)
{
    discovery(player,false);
    int i;
    for (i=0;i<kNumHeroes;++i) {
        const hero& h=gpGame->heroPool[i];
        if (h.playerOwner==player)
            sight(player,h.mapX,h.mapY,h.mapZ,h.GetVisibility());
    }
    for (i=0;i<gpGame->townPool.size();++i) {
        town& city=gpGame->townPool[i];
        if (city.playerOwner!=player)
            continue;
        if (city.townType==eTownTower && city.HasBuilding(HOLY_GRAIL_ID,false) &&
            gpGame->month==1 && gpGame->week==1 && gpGame->day==1) {
            discovery(player,true);
            return;
        }
        const bool tower=city.townType==eTownTower && city.HasBuilding(const_watchtower,false);
        sight(player,city.mapX,city.mapY,city.mapZ,tower ? WATCHTOWER_VISIBILITY_RADIUS : TOWN_VISIBILITY_RADIUS);
    }
    for (i=0;i<gpGame->minePool.size();++i) {
        mine& m=gpGame->minePool[i];
        if (m.playerOwner==player)
            sight(player,m.mapX,m.mapY,m.mapZ,FLAGGED_OBJECT_VISIBILITY_RADIUS);
    }
    for (i=0;i<gpGame->generatorPool.size();++i) {
        generator& g=gpGame->generatorPool[i];
        if (g.get_owner()==player)
            sight(player,g.mapX,g.mapY,g.mapZ,FLAGGED_OBJECT_VISIBILITY_RADIUS);
    }
    for (i=0;i<gpGame->garrisonPool.size();++i) {
        garrison& fort=gpGame->garrisonPool[i];
        if (fort.playerOwner==player)
            sight(player,fort.mapX,fort.mapY,fort.mapZ,FLAGGED_OBJECT_VISIBILITY_RADIUS);
    }
    for (int z=0;z<gpGame->GetNumMapLevels();++z)
        for (int y=0;y<MAP_HEIGHT;++y)
            for (int x=0;x<MAP_WIDTH;++x) {
                const NewmapCell* tile=gpGame->worldMap.cell(x,y,z);
                if (tile->is_trigger && tile->type==SHIPYARD && tile->shipyard_info.owner==player)
                    sight(player,x,y,z,FLAGGED_OBJECT_VISIBILITY_RADIUS);
            }
}

// trainer.erm 428. Alt on the portrait gives everything, Shift takes it away.
static bool supplies(hero* h,int player,bool full)
{
    if (h) {
        for (int j=0;j<armyGroup::ARMY_GROUP_SLOT_COUNT;++j) {
            if (!full && h->heroArmy.armies[j]!=eCreatureNone)
                h->heroArmy.Dismiss(j);
            else if (full && (h->heroArmy.armies[j]==eCreatureNone || h->heroArmy.numTroops[j]<=0))
                h->heroArmy.Add(eCreatureSacredPhoenix,5,j);
        }
        h->currMobility=full ? 1000000 : 0;
        h->mana=full ? 10000 : 0;
        h->flightLevel=full ? eMasteryExpert : eMasteryInvalid;
        spells(h,AllPages,full);
        if (!full && h->IsWieldingArtifact(eArtifactSpellbook)) {
            h->remove_artifact(eArtifactSlotSpellbook);
            h->add_to_backpack(type_artifact(eArtifactSpellbook));
        }
    }
    if (unsigned(player)>=kNumPlayers)
        return true;
    if (full)
        discovery(player,true);
    else
        hideMap(player);
    for (int id=0;id<NUM_RESOURCES;++id)
        gpGame->player[player].resources[id]=full ? (id==GOLD ? 1000000 : 1000) : 0;
    if (hasMithril())
        store(Mithril,player,full ? 1000 : 0);
    return true;
}

// trainer.erm 340. An own hero reaches level 74 in the usual way. Higher and
// lower levels, and the heroes of others, only get the numbers.
static bool changeLevel(hero* h,const EditDialogResult& r,bool ask)
{
    int before=h->Level,normal=min(int(r.level),int(HighestLevel));
    bool own=h->playerOwner==giCurPlayer;
    if (own && normal>before)
        h->GiveExperience(hero::GetExperience(normal)-h->experience,ask,false);
    if (!own || r.level>normal || r.level<before) {
        h->experience=r.level<=HighestLevel ? hero::GetExperience(r.level) : r.amount;
        h->Level=short(r.level);
    }
    return true;
}

// trainer.erm 1340. Items keep their bonus.
static bool restart(hero* h)
{
    h->experience=0;
    h->Level=1;
    for (int skill=0;skill<kNumSecSkills;++skill)
        setRank(h,skill,eMasteryNone);
    Undressed bare(h);
    for (int i=0;i<kNumPrimarySkills;++i)
        h->SetPrimarySkill(i,i<ePriSkillPower ? 0 : 1);
    return true;
}

static bool changeStack(hero* h,const EditDialogResult& r)
{
    armyGroup& group=h->heroArmy;
    if (unsigned(r.index)>=armyGroup::ARMY_GROUP_SLOT_COUNT || group.armies[r.index]==eCreatureNone)
        return false;
    if (r.value<=0)
        group.Dismiss(r.index);
    else {
        group.numTroops[r.index]=r.value;
        Troops::settle(group);
    }
    return true;
}

// trainer.erm 1907. A full army asks which creatures stay.
static bool creatures(hero* h,const EditDialogResult& r,bool ask)
{
    armyGroup& group=h->heroArmy;
    int i;
    if (r.mode==EditDialogResultModeRemove) {
        for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i)
            if (group.armies[i]==r.index)
                group.Dismiss(i);
        return true;
    }
    if (!unitAvailable(r.index) && !Catalog::creatureSiege(r.index))
        return false;
    for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i)
        if (group.armies[i]==r.index && group.numTroops[i]>INT_MAX-r.value)
            return false;
    if (group.Add(TCreatureType(r.index),r.value,NoSlot))
        return true;
    if (!ask)
        return false;
    do_monster_join_dialog(h,TCreatureType(r.index),r.value);
    s_quiet=true;
    for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i)
        if (group.armies[i]==r.index || group.armies[i]==eCreatureNone)
            s_quiet=false;
    return true;
}

static bool backpackRoom(const hero* h)
{
    for (int i=0;i<HERO_BACKPACK_CAPACITY;++i)
        if (h->get_backpack(i).type==eArtifactNone)
            return true;
    return false;
}

static bool artifacts(hero* h,const EditDialogResult& r,bool ask)
{
    if (r.mode==EditDialogResultModeRemove) {
        removeAll(h,r.index);
        return true;
    }
    if (!r.amount)
        s_quiet=!backpackRoom(h);
    for (int i=0;i<r.value;++i)
        h->GiveArtifact(type_artifact(TArtifact(r.index)),false,false);
    if (r.amount==1 && ask)
        NormalDialog(akArtifactTraits[r.index].m_description,NORMAL_DIALOG_DEFAULT,-1,-1,
                     RES_ARTIFACT,r.index,const_no_resource,0,NORMAL_DIALOG_NO_SPECIAL,0,const_no_resource,0);
    return true;
}

static bool skills(hero* h,const EditDialogResult& r)
{
    int top=skillRanks();
    for (int i=0;i<kNumSecSkills;++i)
        if (r.index<0 || r.index==i) {
            int rank=max(0,min(top,r.value+(r.mode==EditDialogResultModeAdd ? skillRank(h,i) : 0)));
            // The eight places of the hero screen are no limit here.
            setRank(h,i,rank);
        }
    return true;
}

static bool primary(hero* h,const EditDialogResult& r)
{
    for (int i=0;i<kNumPrimarySkills;++i)
        if (r.index==AllPrimary || r.index==i) {
            int value=r.value+(r.mode==EditDialogResultModeAdd ? h->GetStoredPrimarySkill(i) : 0);
            h->SetPrimarySkill(i,max(i<ePriSkillPower ? 0 : 1,min(primaryCap(),value)));
        }
    return true;
}

static hero* activeHero(int player,bool anywhere)
{
    if (unsigned(player)>=kNumPlayers)
        return NULL;
    const playerData& p=gpGame->player[player];
    if (p.currHero>=0)
        return gpGame->GetHero(p.currHero);
    if (p.numHeroes>0 && p.heroes[0]>=0)
        return gpGame->GetHero(p.heroes[0]);
    if (anywhere)
        for (int id=0;id<kNumHeroes;++id)
            if (gpGame->GetHero(THeroID(id))->playerOwner==player)
                return gpGame->GetHero(THeroID(id));
    return NULL;
}

// Windmills, water wheels and gardens have an owner with an option of Era Scripts.
static bool isMill(int object)
{
    return object==WINDMILL || object==WATER_WHEEL || object==MYSTICAL_GARDEN;
}

static bool changeOwner(NewmapCell* tile,int owner)
{
    if (owner < NO_PLAYER || owner>=kNumPlayers)
        return false;
    int id=tile->get_map_extraInfo();
    if (tile->type==HERO) {
        id=tile->extraInfo;
        if (unsigned(id)>=kNumHeroes)
            return false;
        hero* who=gpGame->GetHero(THeroID(id));
        // TrainerX lines 3931-32 and 4217-20 clear the owner before
        // HE:K. The ordinary cheat menu (line 1254) calls HE:K alone.
        if (owner==NO_PLAYER) {
            who->disownAndKill();
            return true;
        }
        // HE:O says nothing when the player has eight heroes.
        if (owner==who->playerOwner || gpGame->player[owner].numHeroes>=maxHeroes())
            return true;
        return passHero(who,owner);
    }
    switch (tile->type) {
    case TOWN: {
        if (unsigned(id)>=gpGame->townPool.size())
            return false;
        town* place=gpGame->GetTown(id);
        return place->playerOwner==owner || passTown(place,owner);
    }
    case LIGHTHOUSE: case MINE: case ABANDONED_MINE:
        if (unsigned(id)>=gpGame->minePool.size())
            return false;
        // MN:O (trainer.erm 4247) writes the owner and redraws.
        // No conquest, end-game check or replay event occurs.
        gpGame->minePool[id].playerOwner=owner;
        return true;
    case CREATURE_GENERATOR_1: case CREATURE_GENERATOR_4:
        if (unsigned(id)>=gpGame->generatorPool.size())
            return false;
        gpGame->ClaimGenerator(id,owner);
        return true;
    case GARRISON: case GARRISON2:
        if (unsigned(id)>=gpGame->garrisonPool.size())
            return false;
        if (gpGame->garrisonPool[id].playerOwner==owner)
            return true;
        gpGame->ClaimGarrison(id,owner);
        return true;
    case SHIPYARD:
        tile->shipyard_info.owner=owner;
        return true;
    default:
        break;
    }
    if (!isMill(tile->type) || tile->object_type_index<0)
        return false;
    setHarvestOwner(tile,owner);
    return true;
}

// The kinds without a record of their own point at the first record of the map,
// so they need one. The game would read past an empty list.
static bool hasRecord(int kind)
{
    const NewfullMap& map=gpGame->worldMap;
    switch (kind) {
    case BLACK_MARKET:
        return !gpGame->BlackMarkets.empty();
    case QUEST_GUARD:
        return !map.m_questGuardList.empty();
    case SEER:
        return !map.SeerHutList.empty();
    case BLACK_BOX:
        return !map.BlackBoxList.empty();
    case UNDERGROUND_GATE:
        return gpGame->hasGates();
    case RANDOM_TOWN:
        return !gpGame->townPool.empty();
    }
    return true;
}

// The editor files the vertical garrison and abandoned mine under separate
// object IDs. Map loading uses their base type for visits. Keep the requested
// drawing but store the same type and subtype the game would read from a map.
static void insertGuardedSite(const type_point& corner,const CObjectType& shape,int id)
{
    NewfullMap& map=gpGame->worldMap;
    CObjectType model=shape;
    if (model.Type==ABANDONED_MINE)
        model.Type=MINE;
    if (model.Type==GARRISON2 || model.Type==GARRISON) {
        model.Type=GARRISON;
        model.Extra%=2;  // 0 and 2 allow spells, 1 and 3 block them.
    }
    if (model.Type==shape.Type && model.Extra==shape.Extra) {
        gpGame->InsertObject(corner.x,corner.y,corner.z,shape.Type,shape.Extra,id);
        return;
    }
    model.m_mapTypeId=TMapObjectIndex::absent;
    for (int i=0;i<map.ObjectTypes.size();++i) {
        const CObjectType& old=map.ObjectTypes[i];
        if (old.Type==model.Type && old.Extra==model.Extra && old.ImageName==model.ImageName) {
            model.m_mapTypeId=i;
            break;
        }
    }
    // InsertObject resolves the last matching template. Limit this one to the
    // current insertion so a later horizontal gate keeps its own picture.
    std::vector<CObjectType>& choices=map.m_objectTypeTemplates[model.Type];
    choices.push_back(model);
    gpGame->InsertObject(corner.x,corner.y,corner.z,model.Type,model.Extra,id);
    choices.pop_back();
}

// The game's random name pickers belong to map generation. During play
// use the live list, including renamed towns, so saving and reloading
// cannot make an occupied name available again.
static std::string townName(int faction)
{
    for (int n=0;n<kNumTownTypes;++n) {
        const int type=(faction+n)%kNumTownTypes;
        for (int i=0;i<TOWN_NAMES_PER_FACTION;++i) {
            const char* name=gTownNames[type][i];
            if (!name || !*name)
                continue;
            unsigned city=0;
            while (city<gpGame->townPool.size() && gpGame->townPool[city].cName.original()!=name)
                ++city;
            if (city==gpGame->townPool.size())
                return name;
        }
    }
    char number[16];
    sprintf(number," %d",int(gpGame->townPool.size()+1));
    const char* type=gTownTypeNames[faction+1];
    return std::string(type && *type ? type : "Town")+number;
}

// UN:I (AddStrObject in WoG's common.cpp), which asks nobody whether the cells
// are free. The clicked cell is the bottom right corner (@) of the object, and
// the records keep the cell that heroes enter (+).
//   . # #
//   # + @
static bool place(const type_point& corner,int kind,int subtype)
{
    if (kind==RANDOM_RESOURCE) {
        kind=RESOURCE;
        subtype=Random(WOOD,NUM_RESOURCES-1);
    }
    if (kind==HOLY_GRAIL) {
        gpGame->ultimateX=corner.x;
        gpGame->ultimateY=corner.y;
        gpGame->ultimateZ=corner.z;
        gpGame->ultimateRadius=0;
        gpGame->ultimateValid=true;
        return true;
    }
    // The second number of these is the skill, the owner or the spell.
    const bool single=kind==WITCH_HUT || kind==SHIPYARD || kind==LIGHTHOUSE || kind==SPELL_SCROLL;
    const int look=single ? 0 : subtype;
    if (unsigned(corner.x)>UCHAR_MAX || unsigned(corner.y)>UCHAR_MAX || !hasTemplate(kind,look))
        return false;
    NewfullMap& map=gpGame->worldMap;
    const CObjectType* shape=map.get_type(TAdventureObjectType(kind),look);
    if (!shape || shape->Width<=0 || shape->Height<=0 || shape->Width>8 || shape->Height>6 ||
        map.Objects.size()>=TMapObjectIndex::absent ||
        (shape->m_mapTypeId<0 && map.ObjectTypes.size()>=TMapObjectIndex::absent) ||
        (shape->m_mapTypeId<0 && !ResourceManager::PointToSpriteResource(shape->ImageName.c_str())))
        return false;
    type_point gate=corner;
    bool found=false;
    int i;
    for (int y=0;y<shape->Height && !found;++y)
        for (int x=0;x<shape->Width && !found;++x)
            if (shape->TriggerMask[CObjectType::_getBitPos(x,y)]) {
                gate=type_point(corner.x-x,corner.y-y,corner.z);
                found=true;
            }
    if (!gate.is_valid())
        return false;

    ExtraInfoUnion data;
    data.extraInfo=0;
    int bank=-1;
    switch (kind) {
    case ARTIFACT:
        if (unsigned(subtype)>=kNumArtifactTypes || !akArtifactTraits[subtype].m_name ||
            !*akArtifactTraits[subtype].m_name)
            return false;
        break;
    case SPELL_SCROLL:
        if (unsigned(subtype)>=kNumSpells)
            return false;
        data.custom_spell_scroll_info.spell=subtype;
        break;
    case RESOURCE:
        if (unsigned(subtype)>=NUM_RESOURCES)
            return false;
        data.extraInfo=5;
        break;
    case MONSTER:
        if (!unitAvailable(subtype))
            return false;
        data.monster_info.qty=5;
        data.monster_info.disposition=CatalogMoodFights;
        data.monster_info.never_flee=true;
        break;
    case WITCH_HUT:
        if (unsigned(subtype)>=kNumSecSkills)
            return false;
        data.set_witch_skill(TSecondarySkill(subtype));
        break;
    case SHIPYARD:
        if (subtype<NO_PLAYER || subtype>=kNumPlayers)
            return false;
        data.shipyard_info.owner=subtype;
        data.shipyard_info.boatX=corner.x+1;
        data.shipyard_info.boatY=corner.y+1;
        data.shipyard_info.unused=ShipyardInfo::NO_BOAT;
        break;
    case TREASURE_CHEST:
        if (!found || gpGame->get_cell(gate)->is_trigger)
            return false;
        // WoG reserves other subtypes for scripted encounters.
        if (subtype==CatalogChestOrdinary)
            RandomizeTreasure(&data,true);
        break;
    case PRISON: {
        if (!found || gpGame->get_cell(gate)->is_trigger)
            return false;
        const int id=freePrisoner();
        if (id<0)
            return false;
        data.extraInfo=id;
        break;
    }
    case TOWN:
        if (!found || gpGame->get_cell(gate)->is_trigger ||
            unsigned(subtype)>=kNumTownTypes || gpGame->townPool.size()>=MAX_TOWNS_ON_MAP ||
            gpGame->townPool.capacity()<MAX_TOWNS_ON_MAP)
            return false;
        data.extraInfo=gpGame->townPool.size();
        break;
    case CREATURE_GENERATOR_1: case CREATURE_GENERATOR_4: {
        const TCreatureType* creatures = dwellingCreatures(kind, subtype);
        if (!creatures || !unitAvailable(creatures[0]))
            return false;
        generator site;
        site.genClass=char(kind);
        site.genType=short(subtype);
        site.mapX=gate.x;
        site.mapY=gate.y;
        site.mapZ=gate.z;
        site.Initialize(NO_PLAYER);
        // A dwelling that stood here before keeps its record at the first cell.
        for (i=0;i<gpGame->generatorPool.size();++i) {
            generator& old=gpGame->generatorPool[i];
            if (old.mapX==gate.x && old.mapY==gate.y && old.mapZ==gate.z) {
                old.mapX=old.mapY=old.mapZ=0;
                break;
            }
        }
        data.extraInfo=gpGame->generatorPool.size();
        gpGame->generatorPool.push_back(site);
        break;
    }
    case MINE: case ABANDONED_MINE: case LIGHTHOUSE: {
        if (!found || gpGame->minePool.size()>=USHRT_MAX || gpGame->get_cell(gate)->is_trigger ||
            (kind==MINE && unsigned(subtype)>ABANDONED) ||
            (kind==ABANDONED_MINE && subtype!=ABANDONED) ||
            (kind==LIGHTHOUSE && (subtype < NO_PLAYER || subtype>=kNumPlayers)))
            return false;
        const int before=map.Objects.size();
        insertGuardedSite(corner,*shape,gpGame->minePool.size());
        if (before==map.Objects.size())
            return false;
        mine source;
        if (kind==LIGHTHOUSE) {
            source.type=mine::MINE_TYPE_LIGHTHOUSE;
            source.playerOwner=(signed char)subtype;
        } else if (subtype==ABANDONED) {
            // TAbandonedMine's default pool excludes wood. start_map guards
            // the entrance until its first capture.
            source.type=char(Random(MERCURY,GOLD));
            source.is_abandoned=true;
            source.m_guards.Add(eCreatureTroglodyte,Random(100,200),0);
        } else
            source.type=char(subtype);
        source.mapX=gate.x;
        source.mapY=gate.y;
        source.mapZ=gate.z;
        gpGame->minePool.push_back(source);
        gpGame->SetupAdjacentMons();
        return true;
    }
    case GARRISON: case GARRISON2: {
        if (!found || gpGame->garrisonPool.size()>=USHRT_MAX || gpGame->get_cell(gate)->is_trigger ||
            unsigned(subtype)>(kind==GARRISON ? int(UprightAntiMagicGate) : int(GARRISON_ANTI_MAGIC)))
            return false;
        const int before=map.Objects.size();
        insertGuardedSite(corner,*shape,gpGame->garrisonPool.size());
        if (before==map.Objects.size())
            return false;
        garrison guard;
        guard.playerOwner=NO_PLAYER;
        guard.garrisonArmy.Initialize();
        guard.m_removableTroops=true;
        guard.mapX=gate.x;
        guard.mapY=gate.y;
        guard.mapZ=gate.z;
        gpGame->garrisonPool.push_back(guard);
        gpGame->SetupAdjacentMons();
        return true;
    }
    case CREATURE_BANK: case SEPULCHER: case DERELICT_SHIP: case SHIPWRECK: case DRAGON_CITY:
        // At 0x713429 game bug fixes extended.dll sends the four special
        // objects through the ordinary bank path with their own table row.
        bank=bankOf(kind,kind==CREATURE_BANK ? subtype : 0);
        if (bank<0 || bankTraits(bank).m_name.empty())
            return false;
        break;
    case LITH_TWOWAY: {
        const int index=gpGame->addLith(subtype,gate);
        if (index<0)
            return false;
        data.extraInfo=index;
        break;
    }
    case OCEAN_BOTTLE: case SIGN:
        data.extraInfo=gpGame->signPool.size();
        gpGame->signPool.push_back(Sign());
        break;
    case EVENT: {
        if (map.BlackBoxList.size()>=1024)
            return false;
        BlackBoxData box;
        box.ExperienceBonus=box.ManaBonus=0;
        box.MoraleBonus=box.LuckBonus=0;
        memset(box.ResQty,0,sizeof(box.ResQty));
        memset(box.PrimarySkillBonus,0,sizeof(box.PrimarySkillBonus));
        box.Guardians.Initialize();
        box.Creatures.Initialize();
        data.event_info.set_index(map.BlackBoxList.size());
        data.event_info.allow_player=ALL_PLAYERS_MASK;
        map.BlackBoxList.push_back(box);
        break;
    }
    default:
        if (!hasRecord(kind))
            return false;
    }
    if (!setUpPlaced(bank<0 ? kind : CREATURE_BANK,data))
        return false;
    const int object=map.Objects.size();
    gpGame->InsertObject(corner.x,corner.y,corner.z,TAdventureObjectType(kind),look,bank<0 ? data.extraInfo : NotSet);
    if (bank>=0) {
        if (object==map.Objects.size())
            return false;
        // AddStrObject (0x7141B6) places the picture first. Only the
        // entrance receives the new index after the guards are rolled.
        NewmapCell& entrance=*gpGame->get_cell(gate);
        entrance.extraInfo=map.Objects[object].extraInfo=data.extraInfo;
        fillPlacedBank(entrance,bank);
    }
    if (bank<0 && object==map.Objects.size())
        return false;
    if (kind==PRISON) {
        const THeroID id=THeroID(data.extraInfo);
        hero* who=gpGame->GetHero(id);
        if (!who->heroArmy.HasCreatures())
            gpGame->SetRandomHeroArmies(id,false,false);
        who->mapX=gate.x;
        who->mapY=gate.y;
        who->mapZ=gate.z;
        gpGame->heroAllocInfo[id]=hero::HERO_AVAILABILITY_PRISON;
    } else if (kind==TOWN) {
        // A neutral town with a fort, the usual buildings and troops.
        TownExtra setup;
        setup.m_mapIdentifier=0;
        setup.playerOwner=NO_PLAYER;
        setup.bCustomBuildings=setup.bCustomArmies=setup.bIsGrouped=false;
        setup.bCustomName=true;
        setup.cName=townName(subtype);
        setup.BuildingBuiltMask=setup.BuildingDisabledMask=0;
        setup.HasFort=true;
        setup.townArmy.Initialize();
        setup.townType=TTownType(subtype);
        addTown(gate,setup);
    } else if (kind==UNIVERSITY) {
        gpGame->openUniversity(map.cell(gate.x,gate.y,gate.z));
    } else if (kind==BOAT) {
        gpGame->CreateBoat(gate.x,gate.y,gate.z,NO_PLAYER,true,char(subtype));
    }
    gpGame->SetupAdjacentMons();
    return true;
}

// The cell a hero steps on to visit the object at the given cell.
static NewmapCell* entrance(type_point& p)
{
    NewmapCell* tile=gpGame->get_cell(p);
    if (tile->type!=HERO && !tile->is_trigger && tile->object_type_index>=0 &&
        tile->object_type_index<gpGame->worldMap.Objects.size()) {
        type_point gate=gpGame->worldMap.Objects[tile->object_type_index].get_trigger();
        if (gate.is_valid()) {
            p=gate;
            return gpGame->get_cell(p);
        }
    }
    return tile;
}

// The game lifts the active hero off its tile as long as it is active.
static bool standsOnMap(const hero* who)
{
    return who->is_on_map() || who->id==gpGame->GetCurrHeroId();
}

// A development edit may affect the local seat or an unowned site.
// Check the whole footprint against live cells, including the lifted hero.
//
//   # # .   # blocked or trigger cells
//   # + @   @ bottom-right origin, + entrance
static bool roomFor(const type_point& point,int kind,int subtype)
{
    switch (kind) {
    case MONSTER:
        if (!ordinaryUnit(subtype) || akCreatureTypeTraits[subtype].hitPoints<=0)
            return false;
        break;
    case ARTIFACT:
        if (unsigned(subtype)>=kNumArtifactTypes || subtype==CatalogItemHighlightedSlot ||
            subtype==CatalogItemArtifactLock)
            return false;
        break;
    case SPELL_SCROLL: if (unsigned(subtype)>=kNumSpells) return false; break;
    case WITCH_HUT: if (unsigned(subtype)>=kNumSecSkills) return false; break;
    case SHIPYARD: case LIGHTHOUSE: if (subtype!=giCurPlayer) return false; break;
    case TOWN: case CREATURE_GENERATOR_1: case CREATURE_GENERATOR_4: case MINE: case ABANDONED_MINE:
    case GARRISON: case GARRISON2: case CREATURE_BANK: case SEPULCHER: case DERELICT_SHIP:
    case SHIPWRECK: case DRAGON_CITY: case RESOURCE: case EVENT: case TREASURE_CHEST: case PRISON:
    case LITH_TWOWAY: case OCEAN_BOTTLE: case SIGN: case MAGIC_WELL: case MAGIC_SPRING:
    case STABLES: case TEMPLE: case HILL_FORT: case MAGIC_PLAINS: case CURSED_GROUND:
    case CLOVER_FIELD_2: case EVIL_FOG: case FIERY_FIELDS: case HOLY_GROUND: case LUCID_POOLS:
    case MAGIC_CLOUDS: case ROCKLANDS: case WINDMILL: case WATER_WHEEL: case MYSTICAL_GARDEN:
        break;
    default:
        if (!scenery(kind))
            return false;
    }
    const int look=kind==WITCH_HUT || kind==SHIPYARD || kind==LIGHTHOUSE || kind==SPELL_SCROLL ? 0 : subtype;
    if (!hasTemplate(kind,look))
        return false;
    const CObjectType* shape=gpGame->worldMap.get_type(TAdventureObjectType(kind),look);
    if (!shape || shape->Width<=0 || shape->Height<=0 || shape->Width>8 || shape->Height>6 ||
        point.x+1<shape->Width || point.y+1<shape->Height)
        return false;
    hero* lifted=gpGame->GetCurrHero();
    for (int y=0;y<shape->Height;++y)
        for (int x=0;x<shape->Width;++x) {
            type_point spot(point.x-x,point.y-y,point.z);
            const NewmapCell* tile=gpGame->get_cell(spot);
            if (!(GetMapExtra(spot)&(1<<giCurPlayer)) || tile->is_trigger || tile->IsBlocked ||
                (lifted && lifted->get_location()==spot))
                return false;
        }
    return true;
}

bool canEditTile(const type_point& point,const EditDialogResult& change)
{
    if (!mapExtra || !point.is_valid() || unsigned(point.z)>=gpGame->GetNumMapLevels() ||
        !(GetMapExtra(point)&(1<<giCurPlayer)))
        return false;
    NewmapCell* cell=gpGame->get_cell(point);
    if (change.index==PlaceObject)
        return roomFor(point,change.object,change.subtype);
    hero* active=gpGame->GetCurrHero();
    if (change.index==JumpHere)
        return active && active->playerOwner==giCurPlayer && !(active->flags & hero::HERO_FLAG_IN_BOAT) &&
               Catalog::terrainLand(cell->GroundSet) && !cell->is_trigger && !cell->IsBlocked && cell->Passable;
    type_point p=point;
    NewmapCell* gate=entrance(p);
    if (!(GetMapExtra(p)&(1<<giCurPlayer)) || !gate->is_trigger || gate->type==BOAT ||
        (gate->type==HERO && gpGame->GetHero(gate->GetHeroId())->playerOwner!=giCurPlayer))
        return false;
    if (change.index==CloseMapEvent || change.index==OpenMapEvent)
        return gate->get_map_object()==EVENT;
    if (gate->type==HERO || (active && active->get_location()==p))
        return false;
    const bool mill=isMill(gate->type) && gate->object_type_index>=0 && capturesSites();
    const int owner=mill ? harvestOwner(gate) : GetFlaggedObjectOwner(gate);
    if (owner!=NO_PLAYER && owner!=giCurPlayer)
        return false;
    if (change.index==ChangeOwner) {
        if (change.value!=(owner==giCurPlayer ? int(NeutralOwner) : giCurPlayer))
            return false;
        switch (gate->type) {
        case TOWN: case LIGHTHOUSE: case MINE: case CREATURE_GENERATOR_1: case CREATURE_GENERATOR_4:
        case GARRISON: case SHIPYARD:
            return true;
        default: return mill;
        }
    }
    // A town, mine or dwelling owns live arrays and may be the target
    // of a quest. Only ordinary removable encounters may be erased.
    if (change.index!=EraseObject)
        return false;
    switch (gate->type) {
    case ARTIFACT: case RESOURCE: case SPELL_SCROLL: case TREASURE_CHEST: case MONSTER:
    case CAMPFIRE: case FLOTSAM: case SEA_CHEST: case SHIPWRECK_SURVIVOR: case OCEAN_BOTTLE:
        return true;
    default:
        return false;
    }
}

enum { ActiveHeroJumps=1 };     // otherwise the one that the text names

// trainer.erm 4065. The hero lands on the clicked cell itself.
static bool teleport(const type_point& p,const EditDialogResult& r,bool ask)
{
    NewmapCell* tile=gpGame->get_cell(p);
    if (tile->is_trigger && (tile->type==HERO || tile->type==PRISON))
        return true;
    if (tile->type==TREASURE_CHEST && tile->objectIndex==CatalogChestDeed)
        return true;
    hero* who=activeHero(giCurPlayer,false);
    s_problem=NoHero;
    if (r.value!=ActiveHeroJumps && r.target[0]) {
        s_problem=NotPossible;
        int id=identify(EditSelectHero,r.target);
        who=id<0 ? NULL : gpGame->GetHero(THeroID(id));
    }
    if (!who || !gpAdvManager)
        return false;
    s_problem=HeroAway;
    if (who->playerOwner<0 || !standsOnMap(who))
        return false;
    town* destination=NULL;
    if (tile->is_trigger && tile->type==TOWN) {
        if (tile->extraInfo>=gpGame->townPool.size())
            return false;
        destination=gpGame->GetTown(tile->extraInfo);
        if (destination->occupyingHero!=eHeroNone && destination->occupyingHero!=who->id)
            return false;
    }
    if (who->playerOwner==giCurPlayer)
        gpAdvManager->TeleportTo(who,p,NULL,false,ask,false);
    else {
        // The hero of another player moves without the camera.
        who->restore_cell();
        who->mapX=p.x;
        who->mapY=p.y;
        who->mapZ=p.z;
        who->obscure_cell();
    }
    // The active hero can be lifted off the map. A move out of a town
    // must clear its guest even when there was no covered tile to restore.
    for (unsigned i=0;i<gpGame->townPool.size();++i)
        if (gpGame->townPool[i].occupyingHero==who->id)
            gpGame->townPool[i].occupyingHero=eHeroNone;
    if (destination)
        destination->occupyingHero=who->id;
    return true;
}

// trainer.erm 3907
static bool erase(NewmapCell* tile,const type_point& p)
{
    if (!gpAdvManager)
        return false;
    // The original calls Scuttle Boat, which asks for the boat again and always
    // hits. It costs nothing.
    if (tile->type==BOAT) {
        gpAdvManager->SkuttleBoat(eMasteryExpert,true);
        s_quiet=true;
        return true;
    }
    if (tile->type==OBELISK && (unsigned(tile->extraInfo)>=MAX_OBELISKS_ON_MAP ||
        !(gpGame->obeliskPool[tile->extraInfo] & (1<<giCurPlayer))))
        return true;
    if (tile->type==HERO)
        return changeOwner(tile,NO_PLAYER);
    if (tile->type==TOWN)
        changeOwner(tile,NO_PLAYER);
    // UN:O removes the object without a visit. Mixed Neutrals keeps
    // the square's marker until a hero clears a stack there.
    const int prisoner=tile->type==PRISON ? int(tile->GetHeroId()) : eHeroNone;
    gpAdvManager->EraseObj(tile,p,true);
    if (prisoner>=0 && !Catalog::heroOfCampaign(prisoner) && tile->type!=PRISON &&
        gpGame->heroAllocInfo[prisoner]==hero::HERO_AVAILABILITY_PRISON &&
        gpGame->sMapHeader.m_availableHeroes[prisoner] &&
        gpGame->m_heroPoolMap[prisoner].count()==kNumPlayers) {
        hero* who=gpGame->GetHero(THeroID(prisoner));
        if (who->playerOwner==NO_PLAYER && who->mapX==p.x && who->mapY==p.y && who->mapZ==p.z) {
            who->mapX=who->mapY=who->mapZ=-1;
            gpGame->heroAllocInfo[prisoner]=hero::HERO_AVAILABILITY_FREE;
        }
    }
    return true;
}

static bool scan(const type_point* point,const EditDialogResult& r,bool ask)
{
    if (!point || !point->is_valid() || unsigned(point->z)>=gpGame->GetNumMapLevels())
        return false;
    type_point p=*point;
    NewmapCell* tile=entrance(p);
    hero* guest=tile->type==HERO ? gpGame->GetHero(tile->GetHeroId()) : NULL;
    int id=tile->get_map_extraInfo();
    switch (r.index) {
    case JumpHere:
        return teleport(*point,r,ask);
    case ChangeOwner: case EraseObject: {
        const bool done=r.index==ChangeOwner ? changeOwner(tile,r.value==NeutralOwner ? NO_PLAYER : r.value) :
            erase(tile,p);
        if (done && r.index==ChangeOwner)
            store(TrainerState,OwnerChoice,r.value+1);
        // Both ways of killing a hero show the place after HE:K (3933, 4221).
        if (done && ask && guest && (r.index==EraseObject || r.value==NeutralOwner) && gpAdvManager)
            gpAdvManager->showPlace(p,10);
        return done;
    }
    case PlaceObject: {
        bool again=!strcmp(r.target,".");
        // Grass hills until something else is placed (3791).
        int before=read(TrainerState,ObjectKind);
        int kind=again ? (before ? before : int(TERRAIN_GRASS_HILLS)) : r.object;
        int subtype=again ? read(TrainerState,ObjectSubtype) : r.subtype;
        if (kind==TOWN && gpGame->townPool.size()>=MAX_TOWNS_ON_MAP) {
            s_problem=NotPossible;
            return false;
        }
        if (!place(*point,kind,subtype))
            return false;
        store(TrainerState,ObjectKind,kind);
        store(TrainerState,ObjectSubtype,subtype);
        return true;
    }
    case CloseMapEvent: case OpenMapEvent: {
        if (tile->get_map_object()!=EVENT || unsigned(giCurPlayer)>=kNumPlayers) {
            s_quiet=true;
            return true;
        }
        if (guest)
            guest->restore_cell();
        if (r.index==OpenMapEvent)
            tile->event_info.allow_player|=1<<giCurPlayer;
        else
            tile->event_info.allow_player&=~(1<<giCurPlayer);
        if (guest)
            guest->obscure_cell();
        return true;
    }
    case BuildAll: case RazeAll:
        s_quiet=tile->get_map_object()!=TOWN || unsigned(id)>=gpGame->townPool.size();
        if (!s_quiet) {
            town& city=*gpGame->GetTown(id);
            editBuildings(city,r.index==BuildAll);
            city.destroy_extra_capitol();
        }
        return true;
    }
    return false;
}

static bool toggleOption(TrainerOption option,bool draw=false)
{
    bool enable=!trainingOption(option);
    if (option==Coordinates)
        s_coordinates=enable;
    else
        store(TrainerState,option,enable ? SwitchedOn : SwitchedOff);
    if (option==Builder && enable) {
        for (int i=0;i<gpGame->townPool.size();++i)
            if (gpGame->townPool[i].playerOwner==giCurPlayer)
                gpGame->townPool[i].builtThisTurn=false;
        // The F6 chooser opens again before the final map redraw. Update
        // the town portraits behind it first (trainer.erm 4523, 4582).
        if (draw)
            refreshDialog();
    }
    return true;
}

// The owner's screen for the hero of another player as well (trainer.erm 527).
static bool heroScreen(hero* h,bool ask)
{
    if (!ask)
        return true;
    char owner=h->playerOwner;
    h->playerOwner=char(giCurPlayer);
    HeroView(h->id,true,true,false);
    h->playerOwner=owner;
    return true;
}

bool trainerAction(hero* who,town*,const type_point* point,const EditDialogResult& r,bool ask,int owner)
{
    if (!s_trainer || !localDevelopment() || (who && who->playerOwner!=gpGame->GetLocalPlayerGamePos()) ||
        (owner>=0 && owner!=gpGame->GetLocalPlayerGamePos()))
        return false;
    s_problem=NoProblem;
    s_quiet=false;
    int player=who ? int(who->playerOwner) : owner>=0 ? owner : giCurPlayer;
    switch (r.command) {
    case EditMulticast: case EditDamage:
        return battleAction(r,ask);
    case EditPassability: return toggleOption(Passability);
    case EditEvent: return toggleOption(ShowEvents);
    case EditCoordinates: return toggleOption(Coordinates);
    case EditFastBuild: return toggleOption(Builder,ask);
    case EditScanner: return toggleOption(Scanner);
    case EditChooseTool:
        if (unsigned(r.index)>LastTool)
            return false;
        store(TrainerState,ToolChoice,r.index);
        return true;
    case EditMap:
        return point && canEditTile(*point,r) && scan(point,r,ask);
    case EditDay:
        if (!r.month || unsigned(r.week-1)>=WEEKS_PER_MONTH || unsigned(r.day-1)>=DAYS_PER_WEEK)
            return false;
        gpGame->month=(unsigned short)(r.month);
        gpGame->week=(unsigned short)(r.week);
        gpGame->day=(unsigned short)(r.day);
        if (ask)
            refreshMapResources(); // The date on the resource bar (4635).
        return true;
    case EditLimit: case EditReset:
        return supplies(who,player,r.command==EditLimit);
    case EditResources:
        if (unsigned(player)>=kNumPlayers || unsigned(r.index)>=NUM_RESOURCES+1)
            return false;
        if (r.index==CatalogResourceMithril)
            store(Mithril,player,r.value);
        else
            gpGame->player[player].resources[r.index]=r.value;
        return true;
    case EditHide:
        if (unsigned(player)>=kNumPlayers)
            return false;
        hideMap(player);
        return true;
    case EditReveal:
        if (unsigned(player)>=kNumPlayers)
            return false;
        if (!r.value)
            discovery(player,true);
        else if (who && standsOnMap(who))
            sight(player,who->mapX,who->mapY,who->mapZ,r.value);
        return true;
    }
    if (!who)
        return false;
    int i;
    switch (r.command) {
    case EditLevels: return changeLevel(who,r,ask);
    case EditClearSkills: return restart(who);
    case EditPrimary: return primary(who,r);
    case EditSkills: return skills(who,r);
    case EditSpells:
        if (r.amount)
            giveBook(who);
        if (r.mode==EditDialogResultModeRemove)
            who->ForgetSpell(SpellID(r.index));
        else
            who->AddSpell(r.index);
        return true;
    case EditSpellsAll:
        spells(who,r.index,r.value!=0);
        return true;
    case EditMovement:
        who->currMobility=r.value;
        return true;
    case EditMana:
        who->mana=short(r.value);
        return true;
    case EditTroops: return creatures(who,r,ask);
    case EditStack: return changeStack(who,r);
    case EditRanks: {
        if (unsigned(r.index)>=armyGroup::ARMY_GROUP_SLOT_COUNT)
            return false;
        bool changed;
        if (!editTraining(who,r.index,r.mode==EditDialogResultModeRemove ? -r.value : r.value,true,r.mode==EditDialogResultModeSet,changed))
            return false;
        s_quiet=!changed;
        return true;
    }
    case EditGear: return artifacts(who,r,ask);
    case EditScroll:
        who->GiveArtifact(type_artifact(SpellID(r.index)),false,false);
        if (r.value>=0)
            who->GiveArtifact(type_artifact(SpellID(r.value)),false,false);
        return true;
    case EditMaxMachines:
        for (i=eArtifactBallista;i<=eArtifactFirstAidTent;++i)
            if (!ownsItem(who,i))
                who->GiveArtifact(type_artifact(TArtifact(i)),false,false);
        return true;
    case EditCommander: case EditCommandClass: case EditCommandLevel:
    case EditCommandPower: case EditCommandGear:
        return trainCommander(who,r);
    case EditHenchman: case EditHenchUnit:
        return trainHench(who,r);
    case EditInspect:
        return heroScreen(who,ask);
    case EditCenter:
        // HE:P (trainer.erm 539) can still give coordinates for a hero off the map.
        s_quiet=!ask || !gpAdvManager || unsigned(who->mapX)>=MAP_WIDTH ||
            unsigned(who->mapY)>=MAP_HEIGHT || unsigned(who->mapZ)>=gpGame->GetNumMapLevels();
        if (!s_quiet) {
            gpAdvManager->showPlace(who->get_location(),0);
            gpGame->SetVisibility(who->mapX,who->mapY,who->mapZ,giCurPlayer,2,false);
        }
        return true;
    }
    return false;
}

static void copy(char* target,const char* text,int size)
{
    strncpy(target,text ? text : "",size-1);
    target[size-1]=0;
}

// What the command view keeps in the names, see describeEditor.
enum { TileName, TroopNames, LuckName=8, MoraleName, EditorNames };

static void listNames(EditDialog& e,const hero* who)
{
    int i;
    for (i=0;i<EditorNames;++i) {
        const char* text="";
        switch (e.command) {
        case EditPrimary: text=i<kNumPrimarySkills ? gStatNames[i] : ""; break;
        case EditResources: text=i<=CatalogResourceMithril ? gResourceNames[i] : ""; break;
        case EditSpells: text=i ? "" : akArtifactTraits[eArtifactSpellbook].m_name; break;
        case EditCommander: case EditCommandClass: case EditReport:
            text=i<kNumTownTypes ? akCreatureTypeTraits[eCreatureCommanderAttacker+i].m_name : "";
            break;
        case EditCommandGear: case EditVictories: text=akArtifactTraits[eArtifactAxeOfSmashing+i].m_name; break;
        case EditMap: case EditOwner: case EditChooseTool: text=i<kNumPlayers ? gColors[i] : ""; break;
        default:
            if (who && i<armyGroup::ARMY_GROUP_SLOT_COUNT && who->heroArmy.armies[i]!=eCreatureNone)
                text=GetArmyName(who->heroArmy.armies[i],who->heroArmy.numTroops[i]);
        }
        copy(e.names[i],text,sizeof(e.names[i]));
    }
}

static void describe(EditDialog& e,hero* who,int player,const type_point* pointer)
{
    int i;
    for (i=0;i<TrainerOptions;++i)
        e.flags[i]=trainingOption(TrainerOption(i));
    e.month=gpGame->month;
    e.week=gpGame->week;
    e.day=gpGame->day;
    e.tool=currentTool();
    e.recipient=read(TrainerState,OwnerChoice)-1;
    for (i=0;e.recipient<0 && i<kNumPlayers;++i)
        if (gpGame->player[i].IsHuman())
            e.recipient=i;
    e.recipient=max(0,min(int(NeutralOwner),e.recipient));
    e.x=e.y=e.z=e.object=e.subtype=-1;
    e.holder=NeutralOwner;
    if (pointer && pointer->is_valid()) {
        e.x=pointer->x;
        e.y=pointer->y;
        e.z=pointer->z;
        type_point p=*pointer;
        const NewmapCell* c=gpGame->get_cell(p);
        e.object=c->type;
        e.subtype=c->objectIndex;
        NewmapCell* gate=entrance(p);
        hero* target=c->type==HERO && unsigned(c->GetHeroId())<kNumHeroes ?
            gpGame->GetHero(c->GetHeroId()) : NULL;
        int owner=target ? int(target->playerOwner) :
            isMill(gate->type) && gate->object_type_index>=0 ? harvestOwner(gate) :
            GetFlaggedObjectOwner(gate);
        if (e.command==EditMap && e.index==ChangeOwner) {
            const char* name=target ? target->get_name() : NULL;
            int id=gate->get_map_extraInfo();
            if (!name && gate->type==TOWN && unsigned(id)<gpGame->townPool.size())
                name=gpGame->GetTown(id)->get_name();
            if (!name && (gate->type==MINE || gate->type==ABANDONED_MINE) &&
                unsigned(id)<gpGame->minePool.size()) {
                int mine=gpGame->minePool[id].type;
                if (unsigned(mine)<=ABANDONED)
                    name=gMineDescriptions[mine];
            }
            if (!name && akAdvObjectTypeTraits && unsigned(e.object)<ADVENTURE_OBJECT_TRAIT_COUNT)
                name=akAdvObjectTypeTraits[e.object].m_name;
            copy(e.name,name,sizeof(e.name));
        }
        if (unsigned(owner)<kNumPlayers)
            e.holder=owner;
    }
    e.owner=player;
    e.own=player==giCurPlayer;
    hero* active=activeHero(giCurPlayer,false);
    e.current=active && gpGame->player[giCurPlayer].currHero>=0 ? active->id : eHeroNone;
    e.mithril=hasMithril();
    e.mills=capturesSites();
    e.top=skillRanks();
    copy(e.color,unsigned(player)<kNumPlayers ? gColors[player] : "",sizeof(e.color));
    for (i=0;i<NUM_RESOURCES+1;++i)
        e.stocks[i]=unsigned(player)>=kNumPlayers ? 0 :
            i==CatalogResourceMithril ? read(Mithril,player) : max(0L,gpGame->player[player].resources[i]);
    listNames(e,who);
    e.hero=who ? who->id : eHeroNone;
    e.officers=e.helpers=false;
    copy(e.subject,who ? who->get_name() : "",sizeof(e.subject));
    if (!who)
        return;
    e.level=who->Level;
    e.mana=who->mana;
    e.movement=who->currMobility;
    e.faction=who->hero_class/2;
    for (i=0;i<kNumPrimarySkills;++i)
        e.primary[i]=who->GetStoredPrimarySkill(i);
    for (i=0;i<kNumSecSkills;++i)
        e.skills[i]=skillRank(who,i);
    for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i) {
        e.units[i]=who->heroArmy.armies[i];
        e.counts[i]=max(0,who->heroArmy.numTroops[i]);
    }
    e.officers=commanderState(who,e.commander);
    e.helpers=henchState(who->id,e.henchman);
    if (e.officers)
        ++e.commander.level;
    else
        memset(&e.commander,0,sizeof(e.commander));
    if (!e.helpers)
        memset(&e.henchman,0,sizeof(e.henchman));
}

void describeEditor(EditDialog& e,hero* who,town* city,const type_point* pointer)
{
    describe(e,who,gpGame->GetLocalPlayerGamePos(),NULL);
    e.own=true; // the local defender can use the battle editor during an AI turn
    e.uses=who ? who->experience : 0;
    e.book=who && ownsItem(who,eArtifactSpellbook);
    e.mithril=hasMithril();
    // In the command view, name 0 describes the tile, 1..7 the troop
    // experience in each slot and 8..9 the hero's current battle bonuses.
    for (int i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i) {
        e.names[i+TroopNames][0]=0;
        if (who && e.units[i]>=0) {
            int maximum;
            const int xp=training(who->heroArmy,i,maximum);
            sprintf(e.names[i+TroopNames],"  Rank %d  XP %d/%d",min(int(HighestRank),rankAt(e.units[i],xp)),xp,maximum);
        }
    }
    if (who) {
        sprintf(e.names[LuckName],"Luck bonus %d",int(who->luckBonus));
        sprintf(e.names[MoraleName],"Morale bonus %d",int(who->moraleBonus));
    }
    e.town=city ? city->id : -1;
    copy(e.name,city ? city->get_name() : "",sizeof(e.name));
    e.names[TileName][0]=0;
    if (pointer) {
        const TileView tile=inspectTile(*pointer);
        e.x=pointer->x;
        e.y=pointer->y;
        e.z=pointer->z;
        e.object=tile.object;
        e.subtype=tile.subtype;
        copy(e.names[TileName],tilePeople(tile).c_str(),sizeof(e.names[TileName]));
    }
}

static bool openTool(int screen,hero* who,const type_point* pointer,int entry,int selection)
{
    if (!s_trainer || !edit(who,pointer,entry,selection))
        return false;
    if (screen==AdventureScreen && gpAdvManager) {
        gpAdvManager->ForceNewHover();
        gpAdvManager->RedrawAdvScreen(true,true);
    }
    return true;
}

bool developerKey(int screen,int key,int modifiers,const type_point* pointer)
{
    if (!localDevelopment() || (screen!=AdventureScreen && screen!=BattleScreen))
        return false;
    const bool shift=(modifiers & MESSAGE_MODIFIER_SHIFT_KEYS)!=0;
    if (modifiers & (MESSAGE_MODIFIER_CONTROL_KEYS | MESSAGE_MODIFIER_ALT))
        return false;
    if (shift) {
        if (screen!=AdventureScreen || key!=KEYCODE_F6 || moduleSetting("development_tiles")<=0)
            return false;
        toggleOption(Coordinates);
        gpAdvManager->ForceNewHover();
        gpAdvManager->RedrawAdvScreen(true,true);
        return true;
    }
    int entry=EditClose;
    if (screen==BattleScreen)
        entry=key==KEYCODE_F3 ? EditBattle : EditClose;
    else
        entry=key==KEYCODE_F2 ? EditRoster : key==KEYCODE_F3 ? EditScanner : key==KEYCODE_F6 ? EditSelectHero : EditClose;
    return entry!=EditClose &&
        openTool(screen,gpCurPlayer ? gpGame->GetCurrHero() : NULL,pointer,entry,NoRow);
}

bool developerClick(int item,int slot,const type_point* pointer)
{
    if (!localDevelopment())
        return false;
    switch (item) {
    case TargetMap: return pointer && openTool(AdventureScreen,NULL,pointer,EditHero,NoRow);
    case TargetHeroLocator:
    case TargetHeroPortrait: return openTool(AdventureScreen,NULL,NULL,EditHero,slot);
    case TargetTownLocator: return openTool(AdventureScreen,NULL,NULL,EditTown,slot);
    default: return false;
    }
}
} // namespace Era
