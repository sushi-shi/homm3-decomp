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
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_editor.h"
#include "era_skills.h"
#include "era_calendar.h"
#include "era_trainer.h"
#include "era_factions.h"
#include "era_commanders.h"
#include "era_henchmen.h"
#include "era_sites.h"
#include "era_bank.h"
#include "era_conversion.h"
#include "era_ranks.h"
#include "advmgr.h"
#include "bitmap16.h"
#include "resourcemanager.h"
#include "creature_bank.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool s_trainer;
static bool s_coordinates;

void startTrainer(bool active,bool hints)
{
    s_trainer=active;
    int mode=active ? read(TrainerState,Coordinates) : 0;
    s_coordinates=mode ? mode>0 : hints;
}

bool trainerShortcut(unsigned key)
{
    // Alt+F2 opens the roster. The scanner also owns the number row
    // and the key to its left (VK_OEM_3 in newer Windows headers).
    return s_trainer && (key == VK_F2 || (trainingOption(Scanner) &&
            ((key >= '0' && key <= '9') || key == 0xc0)));
}

bool trainingOption(TrainerOption option)
{
    if (option==Coordinates)
        return s_coordinates;
    return s_trainer && read(TrainerState,option)>0;
}

int currentTool()
{
    int tool=read(TrainerState,6);
    return unsigned(tool)<10 ? tool : 9;
}

void tileHint(int x,int y,int z)
{
    if (!handles(onTileHint) || !s_coordinates || unsigned(x)>=MAP_WIDTH ||
        unsigned(y)>=MAP_HEIGHT || unsigned(z)>=gpGame->GetNumMapLevels())
        return;
    NewmapCell* tile=gpGame->worldMap.cell(x,y,z);
    TileHint e={x,y,z,tile->type,tile->objectIndex,-1,-1,1};
    if (tile->type==HERO)
        e.hero=tile->extraInfo;
    if (tile->type==TOWN)
        e.city=tile->extraInfo;
    TileHintResult r={0};
    if (emit(e,r) && strlen(gText)+strlen(r.suffix)<768)
        strcat(gText,r.suffix);
}

// Each 32 x 32 screen tile gets a small marker at its upper left.
// +---+---+  red blocked, green passable, yellow entrance
// |#  |.  |  a larger white frame denotes a hidden map event
// +---+---+
void showMapFlags(int x,int y,int z,int width,int height,int shiftX,int shiftY)
{
    if (!gpGame || unsigned(z)>=gpGame->GetNumMapLevels())
        return;
    bool events=trainingOption(ShowEvents),pass=trainingOption(Passability);
    if (!events && !pass)
        return;
    for (int j=-1;j<=height;++j)
        for (int i=-1;i<=width;++i) {
            if (unsigned(x+i)>=MAP_WIDTH || unsigned(y+j)>=MAP_HEIGHT)
                continue;
            const NewmapCell* c=gpGame->worldMap.cell(x+i,y+j,z);
            int left=i*32+shiftX+5,top=j*32+shiftY+13;
            if (left<ADVENTURE_VIEW_LEFT || top<ADVENTURE_VIEW_TOP ||
                left+18>ADVENTURE_VIEW_RIGHT || top+18>ADVENTURE_VIEW_BOTTOM)
                continue;
            Bitmap16Bit* screen=gpWindowManager->screenBitmap;
            if (pass) {
                unsigned short color=c->is_trigger ? 0xffe0 :
                    c->Passable && !c->IsBlocked ? 0x07e0 : 0xf800;
                screen->FillRect(left,top,6,6,color);
                screen->FrameRect(left,top,6,6,0);
            }
            if (events && c->get_map_object()==EVENT) {
                screen->FrameRect(left,top,18,18,0xffff);
                screen->FrameRect(left+1,top+1,16,16,0);
            }
        }
}

void trainerSnapshot(EditDialog& e,const type_point* pointer)
{
    for (int i=0;i<6;++i)
        e.flags[i]=trainingOption(TrainerOption(i));
    e.month=gpGame->month;
    e.week=gpGame->week;
    e.day=gpGame->day;
    e.x=e.y=e.z=e.object=e.subtype=-1;
    if (pointer && pointer->is_valid()) {
        e.x=pointer->x;
        e.y=pointer->y;
        e.z=pointer->z;
        const NewmapCell* c=gpGame->get_cell(*pointer);
        e.object=c->type;
        e.subtype=c->objectIndex;
    }
}

static bool changeTerrain(combatManager& battle,int type,bool draw)
{
    if (type<0 || type>9)
        return false;
    if (type==0)
        type=Random(1,9);
    battle.m_magicTerrain=TSpecialTerrainType(type);
    if (draw && !battle.IsQuickCombat()) {
        battle.cBkgName=battle.GetBackgroundName();
        battle.bBackgroundDrawn=0;
        battle.DrawBackground();
        battle.DrawFrame(true,false,false,0,true,false);
    }
    return true;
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
    case EditTerrain:
        return changeTerrain(b,change.index,draw);
    case EditMulticast:
        b.DebugNoSpellLimit=!b.DebugNoSpellLimit;
        if (b.DebugNoSpellLimit)
            b.bSpellsCast[side]=0;
        store(TrainerState,Multicast,b.DebugNoSpellLimit);
        return true;
    case EditDamage: {
        int enemy=1-side;
        if (draw)
            b.TurnOffHighlighter(true);
        for (int i=0;i<b.numArmies[enemy];++i) {
            army& target=b.Armies[enemy][i];
            if (target.numTroops>0 && unitAvailable(target.armyType)) {
                target.numTroops=0;
                target.ProcessDeath(0);
            }
        }
        if (draw)
            b.DrawFrame(true,false,false,0,true,false);
        return true;
    }
    }
    return false;
}

static bool trainCommander(hero* h,const EditDialogResult& r)
{
    Commander c;
    if (!h || !commanderState(h,c))
        return false;
    int v=r.value;
    if (r.command==EditCommandClass) {
        if (v==9) {
            c.status=0;
        } else if (unsigned(v)<9) {
            c.status=1;
            c.faction=v;
            c.level=max(c.level,1);
        } else
            return false;
    } else if (c.status!=1)
        return false;
    else if (r.command==EditCommandLevel && v>=1 && v<=74) {
        c.level=v;
        c.experience=hero::GetExperience(v);
    } else if (r.command==EditCommandPower && unsigned(r.index)<6 && unsigned(v)<=5)
        c.skills[r.index]=v;
    else if (r.command==EditCommandAbility && v>=1 && v<=15)
        c.abilities^=1<<(v-1);
    else if (r.command==EditCommandGear && unsigned(r.index)<6 &&
            (!v || (v>=146 && v<=155))) {
        c.equipment[r.index]=v ? v : -1;
        c.battles[r.index]=0;
    } else
        return false;
    saveCommander(h->id,c);
    return true;
}

static bool trainHench(hero* h,const EditDialogResult& r)
{
    Henchman n;
    if (!h || !henchState(h->id,n))
        return false;
    int v=r.value;
    if (r.command==EditHenchUnit) {
        if (v==197) {
            resetHench(h->id);
            return true;
        }
        if (!unitAvailable(v))
            return false;
        n.unit=v;
        n.status=2;
    } else if (n.status!=2)
        return false;
    else if (r.command==EditHenchRank && unsigned(v)<=1000000)
        n.stackXP=v;
    else if (r.command==EditHenchBanner && unsigned(v)<=9)
        n.banner=v==9 ? -1 : v;
    else if (r.command==EditHenchLevel && v>=1 && v<=1000) {
        HenchStatsResult current={0};
        if (!henchStats(h,current,true) || current.requirement<=0)
            return false;
        __int64 needed=__int64(v-1)*current.requirement-current.experience+n.experience;
        n.experience=needed<0 ? 0 : needed>INT_MAX ? INT_MAX : int(needed);
    } else
        return false;
    saveHenchman(h->id,n);
    return true;
}

static bool spellBook(hero* h,bool full)
{
    if (!h)
        return false;
    if (full && !h->IsWieldingArtifact(eArtifactSpellbook) &&
        !h->GiveArtifact(type_artifact(eArtifactSpellbook),false,false))
        return false;
    for (int i=0;i<kNumSpells;++i) {
        if (!full)
            h->ForgetSpell(SpellID(i));
        else if (i<70 && i!=eSpellTitansLightningBolt)
            h->AddSpell(i);
    }
    return true;
}

static bool supplies(hero* h,bool full)
{
    if (!h || unsigned(h->playerOwner)>=8 || !spellBook(h,full))
        return false;
    playerData& p=gpGame->player[h->playerOwner];
    for (int id=0;id<NUM_RESOURCES;++id)
        p.resources[id]=full ? (id==GOLD ? 1000000 : 1000) : 0;
    if (hasMithril())
        store(Mithril,h->playerOwner,full ? 1000 : 0);
    h->currMobility=full ? 1000000 : 0;
    h->mana=full ? 10000 : 0;
    for (int j=0;j<7;++j) {
        if (full && unitAvailable(eCreatureSacredPhoenix) && h->heroArmy.armies[j]==eCreatureNone)
            h->heroArmy.Add(eCreatureSacredPhoenix,5,j);
        else if (!full && h->heroArmy.armies[j]!=eCreatureNone && h->heroArmy.GetNumArmies()>1)
            h->heroArmy.Dismiss(j);
    }
    for (int z=0;z<gpGame->GetNumMapLevels();++z) {
        if (full)
            gpGame->SetVisibility(MAP_WIDTH/2,MAP_HEIGHT/2,z,h->playerOwner,MAP_WIDTH,false);
        else
            gpGame->ResetVisibility(MAP_WIDTH/2,MAP_HEIGHT/2,z,h->playerOwner,MAP_WIDTH);
    }
    return true;
}

static bool changeOwner(NewmapCell* tile,int owner)
{
    if (owner < -1 || owner>=8)
        return false;
    int id=tile->extraInfo;
    if (tile->type==HERO)
        return unsigned(id)<kNumHeroes && editOwner(gpGame->GetHero(THeroID(id)),NULL,owner);
    if (tile->type==TOWN)
        return unsigned(id)<gpGame->townPool.size() && editOwner(NULL,gpGame->GetTown(id),owner);
    if (owner>=0 && gpGame->playerDead[owner])
        return false;
    switch (tile->type) {
    case LIGHTHOUSE: case MINE:
        if (unsigned(id)>=gpGame->minePool.size())
            return false;
        gpGame->ClaimMine(id,owner,const_normal_action);
        break;
    case CREATURE_GENERATOR_1: case CREATURE_GENERATOR_4:
        if (unsigned(id)>=gpGame->generatorPool.size())
            return false;
        gpGame->ClaimGenerator(id,owner);
        break;
    case GARRISON:
        if (unsigned(id)>=gpGame->garrisonPool.size())
            return false;
        gpGame->ClaimGarrison(id,owner);
        break;
    case SHIPYARD:
        tile->shipyard_info.owner=owner;
        break;
    default:
        return false;
    }
    return true;
}

// The requested cell is the trigger (+). The map stores the bottom
// right corner (@). A noninteractive decoration uses the corner itself.
//   . # #
//   # + @
static bool place(const type_point& point,int kind,int subtype)
{
    if (!hasTemplate(kind,subtype))
        return false;
    NewfullMap& map=gpGame->worldMap;
    const CObjectType* shape=map.get_type(TAdventureObjectType(kind),subtype);
    if (!shape || shape->Width<=0 || shape->Height<=0 || shape->Width>8 || shape->Height>6 ||
        (shape->m_mapTypeId<0 && !ResourceManager::PointToSpriteResource(shape->ImageName.c_str())))
        return false;
    int x0=point.x,y0=point.y;
    bool found=false;
    int y;
    for (y=0;y<shape->Height && !found;++y)
        for (int x=0;x<shape->Width;++x)
            if (shape->TriggerMask[CObjectType::_getBitPos(x,y)]) {
                x0+=x;
                y0+=y;
                found=true;
                break;
            }
    if (x0>=MAP_WIDTH || y0>=MAP_HEIGHT || x0<shape->Width-1 || y0<shape->Height-1)
        return false;
    for (y=0;y<shape->Height;++y)
        for (int col=0;col<shape->Width;++col) {
            const NewmapCell* c=map.cell(x0-col,y0-y,point.z);
            if (c->type==HERO || c->is_trigger || c->IsBlocked ||
                (!shape->PassableMask[CObjectType::_getBitPos(col,y)] && !c->Passable))
                return false;
        }
    if (!found && kind<const_first_terrain_object && kind!=CURSED_GROUND)
        return false;

    int owner=giCurPlayer;
    ExtraInfoUnion data;
    data.extraInfo=0;
    switch (kind) {
    case ARTIFACT:
        if (unsigned(subtype)>=kNumArtifactTypes || !akArtifactTraits[subtype].m_name ||
            !*akArtifactTraits[subtype].m_name || subtype==eArtifactSpellScroll)
            return false;
        break;
    case RESOURCE:
        if (unsigned(subtype)>=NUM_RESOURCES)
            return false;
        data.extraInfo=5;
        break;
    case MONSTER:
        if (!unitAvailable(subtype))
            return false;
        data.monster_info.qty=10;
        data.monster_info.disposition=4;
        break;
    case TREASURE_CHEST:
        data.treasure_info.gold_amount=3;
        break;
    case CAMPFIRE:
        data.extraInfo=5<<4;
        break;
    case WINDMILL:
        data.set_windmill(EGameResource(1+Random(0,4)),5);
        break;
    case WITCH_HUT:
        data.set_witch_skill(TSecondarySkill(Random(0,26)));
        break;
    case TOWN:
        if (unsigned(subtype)>=kNumTownTypes || gpGame->townPool.size()>=48 ||
            unsigned(owner)>=8 || gpGame->townPool.capacity()<48 ||
            point.y+1>=MAP_HEIGHT || !map.cell(point.x,point.y+1,point.z)->Passable)
            return false;
        data.extraInfo=gpGame->townPool.size();
        break;
    case CREATURE_GENERATOR_1: {
        if (unsigned(subtype)>100 || !unitAvailable(gCreatureGenerator1Types[subtype]))
            return false;
        generator site;
        site.genClass=CREATURE_GENERATOR_1;
        site.genType=char(subtype);
        site.mapX=point.x;
        site.mapY=point.y;
        site.mapZ=point.z;
        site.Initialize(-1);
        data.extraInfo=gpGame->generatorPool.size();
        gpGame->generatorPool.push_back(site);
        break;
    }
    case MINE: case LIGHTHOUSE: {
        if (kind==MINE && unsigned(subtype)>=NUM_RESOURCES)
            return false;
        mine source;
        source.type=char(kind==MINE ? subtype : mine::MINE_TYPE_LIGHTHOUSE);
        source.mapX=point.x;
        source.mapY=point.y;
        source.mapZ=point.z;
        data.extraInfo=gpGame->minePool.size();
        gpGame->minePool.push_back(source);
        break;
    }
    case GARRISON: {
        garrison guard;
        guard.playerOwner=-1;
        guard.garrisonArmy.Initialize();
        guard.m_removableTroops=1;
        guard.mapX=point.x;
        guard.mapY=point.y;
        guard.mapZ=point.z;
        data.extraInfo=gpGame->garrisonPool.size();
        gpGame->garrisonPool.push_back(guard);
        break;
    }
    case CREATURE_BANK: {
        if (unsigned(subtype)>=const_expanded_creature_bank_types ||
            const_creature_bank_traits[subtype].m_name.empty() || gpGame->creature_banks.size()>=4096)
            return false;
        type_creature_bank bank;
        initialize_creature_bank(bank,type_creature_bank_type(subtype));
        data.creature_bank_info.index=gpGame->creature_banks.size();
        gpGame->creature_banks.push_back(bank);
        break;
    }
    case CLOVER_FIELD: case CURSED_GROUND: case COVER_OF_DARKNESS: case DEFENSE_TOWER:
    case FAERIE_RING: case FOUNTAIN_OF_FORTUNE: case FOUNTAIN_OF_YOUTH: case GARDEN_OF_REVELATION:
    case HILL_FORT: case IDOL_OF_FORTUNE: case LIBRARY: case MAGIC_SCHOOL: case MAGIC_WELL:
    case MARKET_OF_TIME: case MERC_CAMP: case MYSTICAL_GARDEN: case OASIS: case OBSERVATORY:
    case PILLAR_OF_FIRE: case POWER_SCHOOL: case RALLY_FLAG: case SANCTUARY: case STABLES:
    case TAVERN: case TEMPLE: case THIEVES_DEN: case TRADING_POST: case TRAINING_GROUNDS:
    case TREE_OF_KNOWLEDGE: case WAR_MACHINE_FACTORY: case WAR_SCHOOL: case WATER_WHEEL:
    case WATERING_HOLE:
        break;
    default:
        // Never create a dangling pool index for an unknown interactive object.
        if (kind<const_first_terrain_object || kind==ABANDONED_MINE || found)
            return false;
    }
    gpGame->InsertObject(x0,y0,point.z,TAdventureObjectType(kind),subtype,data.extraInfo);
    if (kind==TOWN) {
        char name[32];
        sprintf(name,"Settlement %lu",data.extraInfo+1);
        addTown(point,subtype,owner,name,0,1);
    }
    gpGame->SetupAdjacentMons();
    return true;
}

static bool scan(hero* who,const type_point* point,const EditDialogResult& r,bool ask)
{
    if (!point || !point->is_valid() || unsigned(r.index)>8)
        return false;
    store(TrainerState,6,r.index);
    type_point p=*point;
    NewmapCell* tile=gpGame->get_cell(p);
    if (tile->type!=HERO && !tile->is_trigger && tile->object_type_index>=0 &&
        tile->object_type_index<gpGame->worldMap.Objects.size()) {
        type_point entrance=gpGame->worldMap.Objects[tile->object_type_index].get_trigger();
        if (entrance.is_valid()) {
            p=entrance;
            tile=gpGame->get_cell(p);
        }
    }
    int id=tile->extraInfo;
    switch (r.index) {
    case 0:
        if (ask && tile->type==HERO && unsigned(id)<kNumHeroes)
            inspectHero(gpGame->GetHero(THeroID(id)));
        else if (ask) {
            char info[256];
            sprintf(info,"{%d, %d, %d}\n\nObject %d/%d   Owner %d\nTerrain %d   %s\nEntrance %s",
                p.x,p.y,p.z,tile->type,tile->objectIndex,GetFlaggedObjectOwner(tile),
                tile->GroundSet,tile->Passable ? "Passable" : "Blocked",tile->is_trigger ? "Yes" : "No");
            NormalDialog(info,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
        }
        return true;
    case 1: {
        if (!gpAdvManager || !who || !who->is_on_map() || tile->type==HERO || tile->type==BOAT ||
            (!tile->Passable && !tile->is_trigger) || tile->GroundSet==eTerrainWater)
            return false;
        bool townGate=tile->type==TOWN;
        if (townGate && (unsigned(id)>=gpGame->townPool.size() || gpGame->GetTown(id)->occupyingHero>=0))
            return false;
        gpAdvManager->TeleportTo(who,p,NULL,false,ask,false);
        if (townGate)
            gpGame->GetTown(id)->occupyingHero=who->id;
        return true;
    }
    case 2:
        return changeOwner(tile,selectedColor(r.target));
    case 3:
        if (tile->type==HERO || tile->type==TOWN)
            return changeOwner(tile,-1);
        if (!gpAdvManager || tile->type==EVENT || tile->type==BOAT || tile->type==OBELISK ||
            tile->object_type_index<0 || tile->IsCustomized())
            return false;
        if (tile->type==MINE || tile->type==LIGHTHOUSE || tile->type==GARRISON ||
            tile->type==CREATURE_GENERATOR_1 || tile->type==CREATURE_GENERATOR_4)
            return changeOwner(tile,-1);
        gpAdvManager->EraseObj(tile,p,true);
        gpGame->SetupAdjacentMons();
        return true;
    case 4: {
        bool again=!strcmp(r.target,".");
        int kind=again ? read(TrainerState,7) : r.object;
        int subtype=again ? read(TrainerState,8) : r.subtype;
        if (!kind || !place(*point,kind,subtype))
            return false;
        store(TrainerState,7,kind);
        store(TrainerState,8,subtype);
        return true;
    }
    case 5: case 6:
        if (tile->type!=EVENT || unsigned(giCurPlayer)>=8)
            return false;
        if (r.index==5)
            tile->event_info.allow_player|=1<<giCurPlayer;
        else
            tile->event_info.allow_player&=~(1<<giCurPlayer);
        return true;
    case 7: case 8: {
        if (tile->type!=TOWN || unsigned(id)>=gpGame->townPool.size())
            return false;
        EditDialogResult change=r;
        change.command=EditBuilding;
        return applyEdit(NULL,gpGame->GetTown(id),-1,change,ask);
    }
    }
    return false;
}

static bool toggleOption(TrainerOption option)
{
    bool enable=!trainingOption(option);
    store(TrainerState,option,enable ? 1 : -1);
    if (option==Coordinates)
        s_coordinates=enable;
    if (option==Builder && enable)
        for (int i=0;i<gpGame->townPool.size();++i)
            if (gpGame->townPool[i].playerOwner==giCurPlayer)
                gpGame->townPool[i].builtThisTurn=0;
    return true;
}

bool trainerAction(hero* who,town* city,const type_point* point,const EditDialogResult& r,bool ask)
{
    if (!gpGame || gpGame->IsMultiplayer())
        return false;
    switch (r.command) {
    case EditTerrain: case EditMulticast: case EditDamage:
        return battleAction(r,ask);
    case EditPassability: return toggleOption(Passability);
    case EditEvent: return toggleOption(ShowEvents);
    case EditCoordinates: return toggleOption(Coordinates);
    case EditFastBuild: return toggleOption(Builder);
    case EditScanner: return toggleOption(Scanner);
    case EditChooseTool:
        if (unsigned(r.index)>9)
            return false;
        store(TrainerState,6,r.index);
        return true;
    case EditMap:
        return scan(who,point,r,ask);
    case EditDay:
        if (!r.month || unsigned(r.week-1)>=4 || unsigned(r.day-1)>=7)
            return false;
        gpGame->month=(unsigned short)(r.month);
        gpGame->week=(unsigned short)(r.week);
        gpGame->day=(unsigned short)(r.day);
        return true;
    }
    if (!who)
        return false;
    switch (r.command) {
    case EditLevels:
        if (r.level<1 || r.level>6424)
            return false;
        who->Level=short(r.level);
        who->experience=r.level<=74 ? hero::GetExperience(r.level) : r.amount;
        return true;
    case EditCommandClass: case EditCommandLevel: case EditCommandPower:
    case EditCommandGear: case EditCommandAbility:
        return trainCommander(who,r);
    case EditHenchUnit: case EditHenchLevel: case EditHenchRank: case EditHenchBanner:
        return trainHench(who,r);
    case EditLimit: case EditReset:
        return supplies(who,r.command==EditLimit);
    case EditSpellsAll: case EditSpellTable:
        return spellBook(who,r.command==EditSpellsAll);
    case EditMaxMachines: {
        for (int i=eArtifactBallista;i<=eArtifactFirstAidTent;++i)
            if (!who->IsWieldingArtifact(TArtifact(i)))
                who->GiveArtifact(type_artifact(TArtifact(i)),false,false);
        return true;
    }
    case EditClearSkills:
        for (int skill=0;skill<kNumSecSkills;++skill)
            if (who->SSLevel[skill])
                who->SetSS(skill,0);
        return true;
    }
    return false;
}

} // namespace Era
