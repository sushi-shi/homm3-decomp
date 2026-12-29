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
#include "era_trainer_window.h"
#include "era_window.h"
#include "era_factions.h"
#include "era_commanders.h"
#include "era_henchmen.h"
#include "era_sites.h"
#include "era_bank.h"
#include "era_conversion.h"
#include "era_ranks.h"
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
#include "bridge.h"
#include "state.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Fields of TrainerState after the switches.
enum { ToolChoice=6, ObjectKind, ObjectSubtype, OwnerChoice };

static bool s_trainer;
static bool s_coordinates;
// Which of the texts for a refused change applies, or -1 for none.
static int s_problem;
// The change worked, but the original plays no sound for it.
static bool s_quiet;

void startTrainer(bool active,bool hints)
{
    s_trainer=active && subscribed(onEditDialog,"development_editor") && localDevelopment();
    // Inspection preferences live for this session, never in the saved game.
    s_coordinates=hints && subscribed(onAdventureLook,"development_tiles") && localDevelopment();
    if (s_trainer) {
        store(TrainerState,ShowEvents,0);
        store(TrainerState,Passability,0);
    }
}

bool trainerShortcut(unsigned)
{
    // Commands use plain function keys. No Alt system key is reserved.
    return false;
}

bool trainingOption(TrainerOption option)
{
    if (option==Coordinates)
        return s_coordinates;
    return s_trainer && localDevelopment() &&
           (option==Multicast || giCurPlayer==gpGame->GetLocalPlayerGamePos()) && read(TrainerState,option)>0;
}

int currentTool()
{
    int tool=read(TrainerState,ToolChoice);
    return unsigned(tool)<10 ? tool : 9;
}

static void inspectTile(const type_point& point,AdventureLook& e)
{
    NewmapCell* tile=gpGame->get_cell(point);
    e.x=point.x;
    e.y=point.y;
    e.z=point.z;
    // A mobile hero is temporarily absent from the cell. An obscuring
    // hero leaves the subtype in place and retains the underlying type.
    e.object=tile->get_map_object();
    e.subtype=tile->objectIndex;
    e.city=e.hero=-1;
    if (tile->type==HERO)
        e.hero=tile->extraInfo;
    else if (gpCurPlayer && gpGame->GetCurrHero() && gpGame->GetCurrHero()->get_location()==point)
        e.hero=gpGame->GetCurrHeroId();
    if (e.object==TOWN) {
        NewmapCell* gate=tile->cell_is_trigger() ? tile : tile->get_trigger_cell();
        if (gate && gate->get_map_object()==TOWN && gate->get_map_extraInfo()<gpGame->townPool.size())
            e.city=gate->get_map_extraInfo();
    }
}

void tileHint(int x,int y,int z)
{
    if (!s_coordinates || !localDevelopment() || giCurPlayer!=gpGame->GetLocalPlayerGamePos() ||
        !mapExtra || unsigned(x)>=MAP_WIDTH || unsigned(y)>=MAP_HEIGHT ||
        unsigned(z)>=gpGame->GetNumMapLevels() || !(::GetMapExtra(x,y,z)&(1<<giCurPlayer)))
        return;
    AdventureLook e={0};
    e.phase=LookSuffix;
    e.player=giCurPlayer;
    e.active=1;
    e.visible=true;
    inspectTile(type_point(x,y,z),e);
    decorateMapHint(e,gText,sizeof(gText));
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
    for (int y=max(top,int(ADVENTURE_VIEW_TOP)); y<min(top+32,int(ADVENTURE_VIEW_BOTTOM)); ++y) {
        unsigned short* line=screen->GetMap(0,y);
        for (int x=max(left,int(ADVENTURE_VIEW_LEFT)); x<min(left+32,int(ADVENTURE_VIEW_RIGHT)); ++x) {
            const int more=x==left || x==left+31 || y==top || y==top+31 ? 2 : 1, less=4-more;
            const int old=line[x];
            const int red=((old>>11)*less+31*more+2)>>2;
            const int green=((old>>5 & 63)*less+(entrance ? 63*more : 0)+2)>>2;
            const int blue=((old & 31)*less+2)>>2;
            line[x]=static_cast<unsigned short>(red<<11 | green<<5 | blue);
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
    const int width=min(left+32,int(ADVENTURE_VIEW_RIGHT))-x,height=min(top+32,int(ADVENTURE_VIEW_BOTTOM))-y;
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
    battle.bSpellsCast[side]=0;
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

static bool isMachine(int id)
{
    return id>=eCreatureCatapult && id<=eCreatureArrowTower;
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
            if (target.armyType>eCreatureNone && target.numTroops>0 && !isMachine(target.armyType))
                target.Damage(2000000000);
        }
        b.PowEffect(eSpellEffectNone,1);
        return true;
    }
    }
    return false;
}

static const char* entryName(int command,int id,bool plural)
{
    switch (command) {
    case EditSelectHero:
        return id<kNumHeroes ? gpGame->GetHero(THeroID(id))->name : NULL;
    case EditTroops:
    case EditHenchUnit:
        if (!unitAvailable(id) && !isMachine(id))
            return NULL;
        return plural ? akCreatureTypeTraits[id].m_plural_name : akCreatureTypeTraits[id].m_name;
    case EditGear:
        // The picture table skips 144 and 145. The typed selector includes
        // their WoG entries "-1" and "-2" (trainer.erm 2357, 2365).
        if (unsigned(id)>=kNumArtifactTypes || !akArtifactTraits[id].m_name || !*akArtifactTraits[id].m_name)
            return NULL;
        return akArtifactTraits[id].m_name;
    case EditScroll: case EditSpells:
        return id<70 ? akSpellTraits[id].m_name : NULL;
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
            if (name && *name && !stricmp(name,text)) {
                // Two heroes have this name. The living one is not in most games.
                if (command==EditSelectHero && id==eHeroLordHaart &&
                    gpGame->heroAllocInfo[id]==hero::HERO_AVAILABILITY_RESERVED)
                    return eHeroLordHaartLich;
                return id;
            }
        }
    return -1;
}

static bool trainCommander(hero* h,const EditDialogResult& r)
{
    Commander c;
    if (!commanderState(h,c))
        return false;
    int v=r.value;
    switch (r.command) {
    case EditCommander:
        if (v!=1 && !(v==2 && c.status==1))
            return false;
        c.status=v;
        break;
    case EditCommandClass:
        if (unsigned(v)>8)
            return false;
        c.status=1;
        c.faction=v;
        break;
    case EditCommandLevel:
        v=max(1,min(74,v));
        c.level=v-1;
        c.experience=hero::GetExperience(v);
        break;
    case EditCommandPower:
        if (unsigned(r.index)>=6 || unsigned(v)>5)
            return false;
        // The arrows adjust S4 and S6 by the same step. Alt and
        // the wheel set both absolutely (trainer.erm 2905, 3572).
        if (r.index==4)
            c.resistanceRank = r.mode==1 ? v : max(0,min(5,c.resistanceRank+v-c.skills[4]));
        c.skills[r.index]=v;
        break;
    case EditCommandGear:
        // The object is the item, 0 for none, and the amount its victories.
        if (unsigned(r.index)>=6 || (r.object && (r.object<146 || r.object>155)))
            return false;
        c.equipment[r.index]=r.object ? r.object : -1;
        c.battles[r.index]=min(32767,r.amount);
        break;
    default:
        return false;
    }
    saveCommander(h->id,c);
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
        n.unit=r.value;
        n.status=2;
    } else
        n.experience=r.value;
    saveHenchman(h->id,n);
    return true;
}

bool ownsItem(const hero* h,int item)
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

// trainer.erm 639-705. A page has 18 places. Free places repeat Magic Arrow
// and Visions; Titan's Lightning Bolt closes the page of Air.
int trainerSpell(int page,int place)
{
    static const TSpellSchool schools[]={eSchoolAir,eSchoolFire,eSchoolWater,eSchoolEarth};
    int count=0;
    for (int i=0;i<70;++i)
        if (i!=eSpellTitansLightningBolt && i!=eSpellMagicBolt && i!=eSpellIdentify &&
            akSpellTraits[i].m_school==schools[page] && count++==place)
            return i;
    if (!page && place==17)
        return eSpellTitansLightningBolt;
    return (place-count+page%2)%2 ? eSpellIdentify : eSpellMagicBolt;
}

static bool onPage(int page,int spell)
{
    if (spell!=eSpellTitansLightningBolt)
        for (int place=0;place<18;++place)
            if (trainerSpell(page,place)==spell)
                return true;
    return false;
}

static void spells(hero* h,int page,bool learn)
{
    if (learn)
        giveBook(h);
    bool changed=false;
    for (int i=0;i<70;++i)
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
        for (int j=0;j<7;++j) {
            if (!full && h->heroArmy.armies[j]!=eCreatureNone)
                removeStack(h->heroArmy,j);
            else if (full && (h->heroArmy.armies[j]==eCreatureNone || h->heroArmy.numTroops[j]<=0))
                addStack(h->heroArmy,eCreatureSacredPhoenix,5,j);
        }
        h->currMobility=full ? 1000000 : 0;
        h->mana=full ? 10000 : 0;
        h->flightLevel=full ? eMasteryExpert : eMasteryInvalid;
        spells(h,-1,full);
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
    if (mithrilEnhancements())
        store(Mithril,player,full ? 1000 : 0);
    return true;
}

// trainer.erm 340. An own hero reaches level 74 in the usual way. Higher and
// lower levels, and the heroes of others, only get the numbers.
static bool changeLevel(hero* h,const EditDialogResult& r,bool ask)
{
    int before=h->Level,normal=min(int(r.level),74);
    bool own=h->playerOwner==giCurPlayer;
    if (own && normal>before)
        h->GiveExperience(hero::GetExperience(normal)-h->experience,ask,false);
    if (!own || r.level>normal || r.level<before) {
        h->experience=r.level<=74 ? hero::GetExperience(r.level) : r.amount;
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
        setRank(h,skill,0);
    Undressed bare(h);
    for (int i=0;i<4;++i)
        h->SetPrimarySkill(i,i<2 ? 0 : 1);
    return true;
}

static bool changeStack(hero* h,const EditDialogResult& r)
{
    armyGroup& group=h->heroArmy;
    if (unsigned(r.index)>=7 || group.armies[r.index]==eCreatureNone)
        return false;
    if (r.value<=0)
        removeStack(group,r.index);
    else {
        group.numTroops[r.index]=r.value;
        syncRanks(group);
    }
    return true;
}

// trainer.erm 1907. A full army asks which creatures stay.
static bool creatures(hero* h,const EditDialogResult& r,bool ask)
{
    armyGroup& group=h->heroArmy;
    int i;
    if (r.mode==2) {
        for (i=0;i<7;++i)
            if (group.armies[i]==r.index)
                removeStack(group,i);
        return true;
    }
    if (!unitAvailable(r.index) && !isMachine(r.index))
        return false;
    for (i=0;i<7;++i)
        if (group.armies[i]==r.index && group.numTroops[i]>INT_MAX-r.value)
            return false;
    if (addStack(group,r.index,r.value,-1))
        return true;
    if (!ask)
        return false;
    do_monster_join_dialog(h,TCreatureType(r.index),r.value);
    s_quiet=true;
    for (i=0;i<7;++i)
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
    if (r.mode==2) {
        removeAll(h,r.index);
        return true;
    }
    if (!r.amount)
        s_quiet=!backpackRoom(h);
    for (int i=0;i<r.value;++i)
        h->GiveArtifact(type_artifact(TArtifact(r.index)),false,false);
    if (r.amount==1 && ask)
        NormalDialog(akArtifactTraits[r.index].m_description,NORMAL_DIALOG_DEFAULT,-1,-1,
                     RES_ARTIFACT,r.index,-1,0,-1,0,-1,0);
    return true;
}

static bool skills(hero* h,const EditDialogResult& r)
{
    int top=advancedClasses() ? 5 : 3;
    for (int i=0;i<kNumSecSkills;++i)
        if (r.index<0 || r.index==i) {
            int rank=max(0,min(top,r.value+(r.mode==0 ? skillRank(h,i) : 0)));
            // The eight places of the hero screen are no limit here.
            setRank(h,i,rank);
        }
    return true;
}

static bool primary(hero* h,const EditDialogResult& r)
{
    for (int i=0;i<4;++i)
        if (r.index==4 || r.index==i) {
            int value=r.value+(r.mode==0 ? h->GetStoredPrimarySkill(i) : 0);
            h->SetPrimarySkill(i,max(i<2 ? 0 : 1,min(primaryCap(),value)));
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
    if (owner < -1 || owner>=kNumPlayers)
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
        if (read(FortGuard,id)==1)
            store(FortGuard,id,0);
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
    model.m_mapTypeId=-1;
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
            while (city<gpGame->townPool.size() && gpGame->townPool[city].cName!=name)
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
        subtype=Random(0,NUM_RESOURCES-1);
    }
    if (kind==HOLY_GRAIL) {
        gpGame->ultimateX=corner.x;
        gpGame->ultimateY=corner.y;
        gpGame->ultimateZ=corner.z;
        gpGame->ultimateRadius=0;
        gpGame->ultimateValid=1;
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
        data.monster_info.disposition=10;
        data.monster_info.never_flee=1;
        break;
    case WITCH_HUT:
        if (unsigned(subtype)>=kNumSecSkills)
            return false;
        data.set_witch_skill(TSecondarySkill(subtype));
        break;
    case SHIPYARD:
        if (subtype<-1 || subtype>=kNumPlayers)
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
        if (subtype==0)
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
            unsigned(subtype)>=kNumTownTypes || gpGame->townPool.size()>=48 ||
            gpGame->townPool.capacity()<48)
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
        site.Initialize(-1);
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
            source.is_abandoned=1;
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
            unsigned(subtype)>(kind==GARRISON ? 3 : 1))
            return false;
        const int before=map.Objects.size();
        insertGuardedSite(corner,*shape,gpGame->garrisonPool.size());
        if (before==map.Objects.size())
            return false;
        garrison guard;
        guard.playerOwner=-1;
        guard.garrisonArmy.Initialize();
        guard.m_removableTroops=1;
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
        data.event_info.allow_player=0xff;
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
    gpGame->InsertObject(corner.x,corner.y,corner.z,TAdventureObjectType(kind),look,bank<0 ? data.extraInfo : -1);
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
        setup.playerOwner=-1;
        setup.bCustomBuildings=setup.bCustomArmies=setup.bIsGrouped=0;
        setup.bCustomName=1;
        setup.cName=townName(subtype);
        setup.BuildingBuiltMask=setup.BuildingDisabledMask=0;
        setup.HasFort=1;
        setup.townArmy.Initialize();
        setup.townType=TTownType(subtype);
        addTown(gate,setup);
    } else if (kind==UNIVERSITY) {
        gpGame->openUniversity(map.cell(gate.x,gate.y,gate.z));
    } else if (kind==BOAT) {
        gpGame->CreateBoat(gate.x,gate.y,gate.z,-1,true,char(subtype));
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
        if (unsigned(subtype)>=kNumArtifactTypes || subtype==144 || subtype==145)
            return false;
        break;
    case SPELL_SCROLL: if (unsigned(subtype)>=70) return false; break;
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
        if (!(kind>=TERRAIN_BRUSH && kind<=TERRAIN_REEF) &&
            !(kind>=TERRAIN_BRUSH_2 && kind<=TERRAIN_SWAMP_FOLIAGE))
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
    if (change.index==4)
        return roomFor(point,change.object,change.subtype);
    hero* active=gpGame->GetCurrHero();
    if (change.index==1)
        return active && active->playerOwner==giCurPlayer && !(active->flags & hero::HERO_FLAG_IN_BOAT) &&
               cell->GroundSet<eTerrainWater && !cell->is_trigger && !cell->IsBlocked && cell->Passable;
    type_point p=point;
    NewmapCell* gate=entrance(p);
    if (!(GetMapExtra(p)&(1<<giCurPlayer)) || !gate->is_trigger || gate->type==BOAT ||
        (gate->type==HERO && gpGame->GetHero(gate->GetHeroId())->playerOwner!=giCurPlayer))
        return false;
    if (change.index==5 || change.index==6)
        return gate->get_map_object()==EVENT;
    if (gate->type==HERO || (active && active->get_location()==p))
        return false;
    const bool mill=isMill(gate->type) && gate->object_type_index>=0 && capturesSites();
    const int owner=mill ? harvestOwner(gate) : GetFlaggedObjectOwner(gate);
    if (owner!=NO_PLAYER && owner!=giCurPlayer)
        return false;
    if (change.index==2) {
        if (change.value!=(owner==giCurPlayer ? 8 : giCurPlayer))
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
    if (change.index!=3)
        return false;
    switch (gate->type) {
    case ARTIFACT: case RESOURCE: case SPELL_SCROLL: case TREASURE_CHEST: case MONSTER:
    case CAMPFIRE: case FLOTSAM: case SEA_CHEST: case SHIPWRECK_SURVIVOR: case OCEAN_BOTTLE:
        return true;
    }
    return false;
}

// trainer.erm 4065. The hero lands on the clicked cell itself.
static bool teleport(const type_point& p,const EditDialogResult& r,bool ask)
{
    NewmapCell* tile=gpGame->get_cell(p);
    if (tile->is_trigger && (tile->type==HERO || tile->type==PRISON))
        return true;
    if (tile->type==TREASURE_CHEST && tile->objectIndex==5)
        return true;
    hero* who=activeHero(giCurPlayer,false);
    s_problem=1;
    if (r.value!=1 && r.target[0]) {
        s_problem=0;
        int id=identify(EditSelectHero,r.target);
        who=id<0 ? NULL : gpGame->GetHero(THeroID(id));
    }
    if (!who || !gpAdvManager)
        return false;
    s_problem=2;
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
        return changeOwner(tile,-1);
    if (tile->type==TOWN)
        changeOwner(tile,-1);
    // UN:O removes the object without a visit. Mixed Neutrals keeps
    // the square's marker until a hero clears a stack there.
    const int prisoner=tile->type==PRISON ? int(tile->GetHeroId()) : -1;
    gpAdvManager->EraseObj(tile,p,true);
    if (unsigned(prisoner)<eHeroSirMullich && tile->type!=PRISON &&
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
    case 1:
        return teleport(*point,r,ask);
    case 2: case 3: {
        const bool done=r.index==2 ? changeOwner(tile,r.value==8 ? -1 : r.value) : erase(tile,p);
        if (done && r.index==2)
            store(TrainerState,OwnerChoice,r.value+1);
        // Both ways of killing a hero show the place after HE:K (3933, 4221).
        if (done && ask && guest && (r.index==3 || r.value==8) && gpAdvManager)
            gpAdvManager->showPlace(p,10);
        return done;
    }
    case 4: {
        bool again=!strcmp(r.target,".");
        // Grass hills until something else is placed (3791).
        int before=read(TrainerState,ObjectKind);
        int kind=again ? (before ? before : 208) : r.object;
        int subtype=again ? read(TrainerState,ObjectSubtype) : r.subtype;
        if (kind==TOWN && gpGame->townPool.size()>=48) {
            s_problem=0;
            return false;
        }
        if (!place(*point,kind,subtype))
            return false;
        store(TrainerState,ObjectKind,kind);
        store(TrainerState,ObjectSubtype,subtype);
        return true;
    }
    case 5: case 6: {
        if (tile->get_map_object()!=EVENT || unsigned(giCurPlayer)>=kNumPlayers) {
            s_quiet=true;
            return true;
        }
        if (guest)
            guest->restore_cell();
        if (r.index==6)
            tile->event_info.allow_player|=1<<giCurPlayer;
        else
            tile->event_info.allow_player&=~(1<<giCurPlayer);
        if (guest)
            guest->obscure_cell();
        return true;
    }
    case 7: case 8:
        s_quiet=tile->get_map_object()!=TOWN || unsigned(id)>=gpGame->townPool.size();
        if (!s_quiet) {
            town& city=*gpGame->GetTown(id);
            editBuildings(city,r.index==7,false);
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
        store(TrainerState,option,enable ? 1 : -1);
    if (option==Builder && enable) {
        for (int i=0;i<gpGame->townPool.size();++i)
            if (gpGame->townPool[i].playerOwner==giCurPlayer)
                gpGame->townPool[i].builtThisTurn=0;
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
    HeroView(h->id,1,1,false);
    h->playerOwner=owner;
    return true;
}

bool trainerAction(hero* who,town*,const type_point* point,const EditDialogResult& r,bool ask,int owner)
{
    if (!s_trainer || !localDevelopment() || (who && who->playerOwner!=gpGame->GetLocalPlayerGamePos()) ||
        (owner>=0 && owner!=gpGame->GetLocalPlayerGamePos()))
        return false;
    s_problem=-1;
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
        if (unsigned(r.index)>9)
            return false;
        store(TrainerState,ToolChoice,r.index);
        return true;
    case EditMap:
        return point && canEditTile(*point,r) && scan(point,r,ask);
    case EditDay:
        if (!r.month || unsigned(r.week-1)>=4 || unsigned(r.day-1)>=7)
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
        if (unsigned(player)>=kNumPlayers || unsigned(r.index)>=8)
            return false;
        if (r.index==7)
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
        if (r.mode==2)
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
        if (unsigned(r.index)>=7)
            return false;
        bool changed;
        if (!editTraining(who,r.index,r.mode==2 ? -r.value : r.value,true,r.mode==1,changed))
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

static void modifiers(EditDialog& e)
{
    int now=gpInputManager->GetCurrQuals();
    e.shift=(now & MESSAGE_MODIFIER_SHIFT_KEYS)!=0;
    e.ctrl=(now & MESSAGE_MODIFIER_CONTROL_KEYS)!=0;
    e.alt=(now & MESSAGE_MODIFIER_ALT)!=0;
}

static void step(EditDialog& e,int command,int index)
{
    e.command=command;
    e.index=index;
    e.asked=false;
    e.answer[0]=0;
    e.agreed=-1;
    e.found=-2;
    e.name[0]=0;
    e.owned=false;
}

static void listNames(EditDialog& e,const hero* who)
{
    int i;
    for (i=0;i<10;++i) {
        const char* text="";
        switch (e.command) {
        case EditPrimary: text=i<4 ? gStatNames[i] : ""; break;
        case EditResources: text=i<=7 ? gResourceNames[i] : ""; break;
        case EditSpells: text=i ? "" : akArtifactTraits[eArtifactSpellbook].m_name; break;
        case EditCommander: case EditCommandClass: case EditReport:
            text=i<9 ? akCreatureTypeTraits[eCreatureCommanderAttacker+i].m_name : "";
            break;
        case EditCommandGear: case EditVictories: text=akArtifactTraits[146+i].m_name; break;
        case EditMap: case EditOwner: case EditChooseTool: text=i<8 ? gColors[i] : ""; break;
        default:
            if (who && i<7 && who->heroArmy.armies[i]!=eCreatureNone)
                text=GetArmyName(who->heroArmy.armies[i],who->heroArmy.numTroops[i]);
        }
        copy(e.names[i],text,sizeof(e.names[i]));
    }
}

static void describe(EditDialog& e,hero* who,int player,const type_point* pointer)
{
    int i;
    for (i=0;i<6;++i)
        e.flags[i]=trainingOption(TrainerOption(i));
    e.month=gpGame->month;
    e.week=gpGame->week;
    e.day=gpGame->day;
    e.tool=currentTool();
    e.recipient=read(TrainerState,OwnerChoice)-1;
    for (i=0;e.recipient<0 && i<kNumPlayers;++i)
        if (gpGame->player[i].IsHuman())
            e.recipient=i;
    e.recipient=max(0,min(8,e.recipient));
    e.x=e.y=e.z=e.object=e.subtype=-1;
    e.holder=8;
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
        if (e.command==EditMap && e.index==2) {
            const char* name=target ? target->name : NULL;
            int id=gate->get_map_extraInfo();
            if (!name && gate->type==TOWN && unsigned(id)<gpGame->townPool.size())
                name=gpGame->GetTown(id)->cName.c_str();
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
    e.current=active && gpGame->player[giCurPlayer].currHero>=0 ? active->id : -1;
    e.mithril=mithrilEnhancements();
    e.veterans=handles(onBattleExperience);
    e.mills=capturesSites();
    e.top=advancedClasses() ? 5 : 3;
    copy(e.color,unsigned(player)<kNumPlayers ? gColors[player] : "",sizeof(e.color));
    for (i=0;i<8;++i)
        e.stocks[i]=unsigned(player)>=kNumPlayers ? 0 :
            i==7 ? read(Mithril,player) : max(0L,gpGame->player[player].resources[i]);
    listNames(e,who);
    e.hero=who ? who->id : -1;
    e.officers=e.helpers=false;
    copy(e.subject,who ? who->name : "",sizeof(e.subject));
    if (!who)
        return;
    e.level=who->Level;
    e.mana=who->mana;
    e.movement=who->currMobility;
    e.faction=who->hero_class/2;
    for (i=0;i<4;++i)
        e.primary[i]=who->GetStoredPrimarySkill(i);
    for (i=0;i<kNumSecSkills;++i)
        e.skills[i]=skillRank(who,i);
    for (i=0;i<7;++i) {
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
    e.veterans=battleRanks();
    e.mithril=hasMithril();
    // In the command view, name 0 describes the tile, 1..7 the troop
    // experience in each slot and 8..9 the hero's current battle bonuses.
    for (int i=0;i<7;++i) {
        e.names[i+1][0]=0;
        if (who && e.veterans && e.units[i]>=0) {
            int maximum;
            const int xp=training(who->heroArmy,i,maximum);
            sprintf(e.names[i+1],"  Rank %d  XP %d/%d",slotRank(who->heroArmy,i),xp,maximum);
        }
    }
    if (who) {
        sprintf(e.names[8],"Luck bonus %d",int(who->luckBonus));
        sprintf(e.names[9],"Morale bonus %d",int(who->moraleBonus));
    }
    e.town=city ? city->id : -1;
    copy(e.name,city ? city->cName.c_str() : "",sizeof(e.name));
    e.names[0][0]=0;
    if (pointer) {
        AdventureLook tile={0};
        inspectTile(*pointer,tile);
        e.x=tile.x;
        e.y=tile.y;
        e.z=tile.z;
        e.object=tile.object;
        e.subtype=tile.subtype;
        if (tile.hero>=0)
            sprintf(e.names[0],"  Hero #%d",tile.hero);
        if (tile.city>=0)
            sprintf(e.names[0]+strlen(e.names[0]),"  Town #%d",tile.city);
    }
}

// What the script wants to know about the thing it found or was given.
static void know(EditDialog& e,const hero* who,int command,int id,bool plural)
{
    static const int machines[]={eArtifactBallista,eArtifactFirstAidTent,eArtifactAmmoCart};
    const bool machine=command==EditTroops && id>=eCreatureBallista && id<=eCreatureAmmoCart;
    e.found=id;
    copy(e.name,entryName(command,id,plural && !machine),sizeof(e.name));
    e.owned=false;
    if (!who)
        return;
    if (command==EditSpells)
        e.owned=who->is_in_spellbook(SpellID(id));
    else if (command==EditGear)
        e.owned=ownsItem(who,id);
    else if (machine)
        // Alt gives every missing machine.
        e.owned=e.index>=0 && e.alt && !e.ctrl && !e.shift ?
            ownsItem(who,eArtifactBallista) && ownsItem(who,eArtifactAmmoCart) && ownsItem(who,eArtifactFirstAidTent) :
            ownsItem(who,machines[id-eCreatureBallista]);
}

// Opens the box of the script with its pictures and their own words.
static bool showText(const EditDialogResult& r,const char* text,int kind,BoxResult& answer)
{
    Box box;
    PictureWords words;
    beginBox(box,kind,text);
    for (int i=0;i<r.count;++i) {
        const Caption& one=r.pictures[i];
        if (one.own)
            words.add(one.kind,one.id,one.name,one.text);
        boxPicture(box,one.kind,one.id);
    }
    return showBox(box,answer)>0;
}

static bool showText(const EditDialogResult& r,const char* text,int kind)
{
    BoxResult answer;
    return showText(r,text,kind,answer);
}

// trainer.erm 4002. A town shows its garrison hero, another object the hero at
// its entrance, then any hero of the owner. Without an owner the name is asked.
static bool clickedHero(const type_point& point,hero*& who,int& player)
{
    type_point p=point;
    NewmapCell* tile=gpGame->get_cell(point);
    NewmapCell* gate=entrance(p);
    if (tile->type==HERO) {
        who=gpGame->GetHero(tile->GetHeroId());
        player=who->playerOwner;
        return true;
    }
    int owner=GetFlaggedObjectOwner(gate);
    if (unsigned(owner)>=kNumPlayers)
        return false;
    player=owner;
    who=NULL;
    if (gate->get_map_object()==TOWN) {
        THeroID inside=gpGame->GetTown(gate->get_map_extraInfo())->garrisonHero;
        if (inside>=0)
            who=gpGame->GetHero(inside);
    }
    if (!who)
        who=gate->type==HERO ? gpGame->GetHero(gate->GetHeroId()) : activeHero(owner,true);
    return true;
}

Trainer::Trainer(const type_point* pointer)
    : m_pointer(pointer),m_booked(false),who(NULL),player(giCurPlayer),level(0),commandLevel(0)
{
    memset(&e,0,sizeof(e));
    e.trainer=true;
    e.slot=e.choice=e.town=-1;
    step(e,EditClose,-1);
}

void Trainer::look()
{
    describe(e,who,player,m_pointer);
    e.book=who && ownsItem(who,eArtifactSpellbook) ? 1 : m_booked ? 2 : 0;
}

bool Trainer::pick(const EditDialogResult& r,int row)
{
    if (row<0 || row>=10) {
        step(e,r.back,-1);
        return false;
    }
    int found=e.found;
    step(e,r.options[row],r.ids[row]);
    if (e.command==EditSkillTable)
        e.found=found;
    e.choice=row;
    return true;
}

// Asks the script about the command and does what it answers. False ends it.
bool Trainer::advance()
{
    look();
    if (level)
        e.level=level;
    if (commandLevel && !e.popup)
        e.commander.level=commandLevel;
    EditDialogResult r={0};
    if (!emit(e,r))
        return false;
    int next=r.back;
    BoxResult answer;
    switch (r.action) {
    case 1: {   // round buttons
        const char* rows[10];
        int count=0;
        while (count<10 && r.labels[count][0]) {
            rows[count]=r.labels[count];
            ++count;
        }
        int row=count ? askRadio(r.title,rows,count,r.value) : -1;
        if (e.command==EditMap && e.index<0)
            store(TrainerState,ToolChoice,row<0 ? 9 : r.ids[row]);
        if (pick(r,row))
            modifiers(e);
        return true;
    }
    case 6:   // one of several pictures
        showText(r,r.title,BoxChooseOrCancel,answer);
        if (!pick(r,answer.reply-1))
            step(e,EditClose,-1);
        return true;
    case 2: {
        Box box;
        beginBox(box,BoxLine,r.title);
        copy(box.title,r.prompt,sizeof(box.title));
        e.asked=showBox(box,answer)>0;
        copy(e.answer,e.asked ? answer.line : "",sizeof(e.answer));
        if (e.asked)
            return true;
        break;
    }
    case 4: {
        int id=identify(r.command,r.target);
        e.asked=false;
        e.answer[0]=0;
        e.found=-1;
        if (id>=0)
            know(e,who,r.command,id,r.command==EditTroops);
        return true;
    }
    case 5:
        e.agreed=showText(r,r.title,BoxQuestion);
        if (e.command==EditSpells && e.index<4)
            m_booked=true;
        return true;
    case 3: {
        bool done=true;
        s_problem=-1;
        s_quiet=false;
        if (r.command==EditSelectHero) {
            int id=r.target[0] ? identify(EditSelectHero,r.target) : -1;
            done=!r.target[0] || id>=0;
            s_problem=0;
            if (done) {
                who=id<0 ? activeHero(giCurPlayer,true) : gpGame->GetHero(THeroID(id));
                player=id<0 ? giCurPlayer : int(who->playerOwner);
                next=EditRoster;
            }
        } else if (r.command==EditMap && r.index==0) {
            if (m_pointer && m_pointer->is_valid())
                next=clickedHero(*m_pointer,who,player) ? EditRoster : EditSelectHero;
        } else if (r.command==EditLevels && r.index!=3) {
            level=r.level;
        } else if (r.command==EditCommandLevel && commandLevel) {
            commandLevel=r.value;
        } else {
            done=trainerAction(who,NULL,m_pointer,r,true,player);
            if (who)
                player=who->playerOwner;
            if (done && r.command==EditClearSkills)
                level=1;
        }
        if (done) {
            if (r.sound[0] && !s_quiet)
                launch_sample(r.sound);
            if (r.notice[0] && r.log)
                chatMan.AddChat("%s",r.notice);
            else if (r.notice[0])
                showText(r,r.notice,BoxMessage);
        } else {
            if (s_problem>=0 && r.command==EditMap && r.index==4)
                chatMan.AddChat("%s",r.failures[s_problem]);
            else
                showText(r,s_problem>=0 ? r.failures[s_problem] :
                         "The game cannot make this change here.",BoxMessage);
            // Never repeat a step that opens by itself.
            if (next==e.command)
                next=EditClose;
        }
        break;
    }
    default:
        if (r.title[0])
            showText(r,r.title,BoxMessage);
    }
    step(e,next,-1);
    e.shift=e.ctrl=e.alt=false;
    return true;
}

void Trainer::run()
{
    while (e.command!=EditClose && e.command!=EditRoster && advance())
        ;
}

void Trainer::perform(int command,int index,int found)
{
    step(e,command,index);
    modifiers(e);
    if (found>=0)
        know(e,who,command,found,false);
    run();
}

void Trainer::explain(int command,int index,int value)
{
    step(e,command,index);
    look();
    e.popup=true;
    e.uses=value;
    EditDialogResult r={0};
    if (emit(e,r) && r.action==7)
        showText(r,r.title,BoxPopup);
    e.popup=false;
}

void Trainer::words(int index,EditDialogResult& r)
{
    step(e,EditReport,index);
    look();
    memset(&r,0,sizeof(r));
    if (!emit(e,r))
        report("The trainer has no words for its window");
}

bool Trainer::giveLevel()
{
    if (!who)
        return false;
    const bool raised=who->playerOwner==giCurPlayer && min(level,74)>who->Level;
    perform(EditLevels,3);
    level=who->Level;
    return raised;
}

void Trainer::giveCommandLevel()
{
    Commander c;
    if (player==giCurPlayer && commanderState(who,c) && c.level+1!=commandLevel) {
        EditDialogResult r={0};
        r.command=EditCommandLevel;
        r.value=commandLevel;
        trainCommander(who,r);
    }
    commandLevel=0;
}

bool train(const type_point* pointer,int entry,int selection)
{
    if (!localDevelopment())
        return false;
    if (entry==EditTools)
        return subscribed(onAdventureLook,"development_tiles") && giCurPlayer==gpGame->GetLocalPlayerGamePos() &&
               toggleOption(Coordinates);
    return s_trainer && edit(gpCurPlayer ? gpGame->GetCurrHero() : NULL,pointer,entry,selection);
}
} // namespace Era
