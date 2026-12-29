#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "townmgr.h"
#include "tradpost.h"
#include "exec.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "kbwin.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_repairs.h"
#include "era_language.h"
#include "resourcemanager.h"
#include "era_translation.h"
#include "era_options.h"
#include "era_enhancement.h"
#include "era_gear.h"
#include "era_inventory.h"
#include "era_window.h"
#include "font.h"
#include "advmgr.h"
#include "prefs.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_rules.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];
extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];

namespace Era {

static unsigned char s_influence[LuckPenalty+1][kNumCreatureAndSiegeWeaponTypes];

// ModuleEnabled, GEM 0x10006250. Skill options default to off and
// accept a signed decimal int. JSON booleans already read as 1 or 0.
static bool gemOption(const std::string& key)
{
    const char* text=findModText(key);
    int number;
    return text && !strpbrk(text,"xX") && parseModNumber(text,number) && number!=0;
}

// One lookup per stack for the morale or luck of both sides.
void setAura(int kind, int creature, int amount) { s_influence[kind][creature] = static_cast<unsigned char>(amount); }
void clearAuras() { memset(s_influence, 0, sizeof(s_influence)); }

// gem_fixes.erm 764 switches WoG's bonuses at the start of a battle off, and
// counts the same creatures wherever morale and luck are counted.
bool omensReplaced() { return setting(World::SettingLastingAuras) != 0; }
bool expandedEquipment() { return setting(World::SettingCombinedArtifacts)!=0; }
bool checkOwner() { return setting(World::SettingOwnerCheck)!=0; }

int levelCap()
{
    int map=gpGame->sMapHeader.m_maxHeroLevel;
    if (!setting(World::SettingLevelCapNotice))
        return map;
    return setting(World::SettingLevelCap) ? setting(World::SettingLevelCap) : map;
}

void limitExperience(hero& h)
{
    if (!setting(World::SettingLevelCapNotice))
        return;
    if (h.experience<0)
        h.experience=0;
    // A higher limit of the map stays unchecked (gem_fixes.erm 406).
    int limit=levelCap();
    if (limit>0 && limit<=74 && h.experience>hero::GetExperience(limit))
        h.experience=hero::GetExperience(limit);
}

bool levelNotice(int id)
{
    if (!setting(World::SettingLevelCapNotice) || unsigned(id)>=kNumHeroes)
        return true;
    if (read(LevelNotice,id))
        return false;
    store(LevelNotice,id,1);
    return true;
}

// FormatQuantity of era.dll with so many digits, a point and a letter. The digits
// that do not fit are cut off.
std::string shortCount(int value,int digits)
{
    if (value<1000)
        return format_string("%d",value);
    static const char suffix[]="KMG";
    int unit=1000,index=0;
    while (index<2 && value/unit>=1000) {
        unit*=1000;
        ++index;
    }
    int whole=value/unit,rest=value%unit;
    int places=digits-(whole<10 ? 1 : whole<100 ? 2 : 3),scale=1;
    for (int i=0;i<places;++i)
        scale*=10;
    rest/=unit/scale;
    if (!places || !rest)
        return format_string("%d%c",whole,suffix[index]);
    return format_string("%d.%0*d%c",whole,places,rest,suffix[index]);
}

// The overview normally uses thousands. When the abbreviated number would
// itself need a suffix, format the original experience in a single pass.
void overviewExperience(char* text,int value)
{
    if (value<hero::HERO_EXPERIENCE_ABBREVIATION_THRESHOLD)
        sprintf(text,"%d",value);
    else if (value>=100000000 && plugins())
        strcpy(text,shortCount(value).c_str());
    else
        sprintf(text,"%dk",value/1000);
}

void countText(char* text,int value)
{
    if (value>=100000 && plugins())
        strcpy(text,shortCount(value).c_str());
    else
        sprintf(text,"%d",value);
}

// "Gameplay_GameplayEnhancementPlugin.era" 0x1000CB60.
void bankText(char* text,int value)
{
    if (!archRepairs() || (value>=0 && value<10000))
        sprintf(text,"%d",value);
    else if (value>0 && value<1000000)
        sprintf(text,"%d %03d",value/1000,value%1000);
    else
        strcpy(text,shortCount(value,4).c_str());
}

void mithrilText(char* text,int player)
{
    bankText(text,read(Mithril,player));
}

static bool place(hero& h,TArtifact artifact,bool backpack)
{
    type_artifact item(artifact);
    if (backpack && h.add_to_backpack(item,-1))
        return true;
    if (h.equip_artifact(item,eArtifactSlotAny))
        return true;
    return !backpack && h.add_to_backpack(item,-1);
}

static bool splitParts(hero& h,const TArtifactComboTraits& recipe,bool pack)
{
    for (int id=0;id<kNumArtifactTypes;++id)
        if (recipe.m_components[id] && !place(h,TArtifact(id),pack))
            return false;
    return true;
}

bool workArtifact(hero& h,int slot,bool backpack,bool ask)
{
    if (!setting(World::SettingExchangeSets) || unsigned(slot)>=(backpack ? HERO_BACKPACK_CAPACITY : kNumArtifactSlots)
        || h.playerOwner!=giCurPlayer || unsigned(giCurPlayer)>=kNumPlayers ||
        !gpGame->IsLocalHuman(giCurPlayer) || gbRemoteOn)
        return false;
    TArtifact id=backpack ? h.get_backpack(slot).type : h.get_artifact(TArtifactSlot(slot)).type;
    if (id<=eArtifactSpellScroll || id>=kNumArtifactTypes)
        return false;
    const TArtifactTraits& traits=akArtifactTraits[id];
    bool split=traits.m_targetCombo<0;
    int index=split ? traits.m_comboType : traits.m_targetCombo;
    if (unsigned(index)>=kNumCombinationArtifacts)
        return false;
    const TArtifactComboTraits& recipe=g_combinationArtifacts[index];
    if (unsigned(recipe.m_artifactId)>=kNumArtifactTypes || !recipe.m_components.any())
        return false;

    TArtifact items[kNumArtifactSlots+HERO_BACKPACK_CAPACITY];
    bool selected[kNumArtifactSlots+HERO_BACKPACK_CAPACITY]={false};
    const int clicked=slot+(backpack ? kNumArtifactSlots : 0);
    int i;
    for (i=0;i<kNumArtifactSlots;++i)
        items[i]=h.get_artifact(TArtifactSlot(i)).type;
    for (i=0;i<HERO_BACKPACK_CAPACITY;++i)
        items[kNumArtifactSlots+i]=h.get_backpack(i).type;
    if (split) {
        if (items[clicked]!=recipe.m_artifactId)
            return false;
        selected[clicked]=true;
    } else {
        // Of several copies take the clicked one, then one from the same
        // side, worn or packed, then the first.
        for (int part=0;part<kNumArtifactTypes;++part) {
            if (!recipe.m_components[part])
                continue;
            int best=-1;
            for (i=0;i<kNumArtifactSlots+HERO_BACKPACK_CAPACITY;++i) {
                if (items[i]!=part)
                    continue;
                if (best<0 || i==clicked ||
                    (best!=clicked && (best>=kNumArtifactSlots)!=backpack && (i>=kNumArtifactSlots)==backpack))
                    best=i;
            }
            if (best<0)
                return false;
            selected[best]=true;
        }
        if (!selected[clicked])
            return false;
    }
    hero updated=h;
    // Removing a backpack slot shifts every later slot. Work backwards
    // so duplicates retain their positions until their own turn.
    for (i=HERO_BACKPACK_CAPACITY-1;i>=0;--i)
        if (selected[kNumArtifactSlots+i])
            updated.remove_backpack_artifact(short(i));
    for (i=0;i<kNumArtifactSlots;++i)
        if (selected[i])
            updated.remove_artifact(TArtifactSlot(i));
    bool ok;
    if (split) {
        hero empty=updated;
        ok=splitParts(updated,recipe,backpack);
        if (!ok && backpack) {
            // Reserve room for pieces that cannot be worn at all.
            updated=empty;
            ok=splitParts(updated,recipe,false);
        }
    } else {
        ok=place(updated,recipe.m_artifactId,backpack);
    }
    if (!ok)
        return false;
    if (ask && (split ? h.showDisassembleArtifactDialog(id) :
                         h.showAssembleArtifactDialog(id))!=DIALOG_RETURN_ACCEPT)
        return true;
    h=updated;
    return true;
}


bool classicNotice() { return setting(World::SettingSkipTactics)!=0; }
bool rejectOutside(int x,int y,int left,int top,int width,int height)
{
    return setting(World::SettingSwapBounds) && (x<left || y<top || x>=left+width || y>=top+height);
}
int combatPrice(int unit)
{
    if (setting(World::SettingMachinePrice) && unit>=eCreatureCatapult && unit<=eCreatureAmmoCart)
        return setting(World::SettingMachinePrice);
    return akCreatureTypeTraits[unit].cost[GOLD];
}
int combatClamp(int damage)
{
    return setting(World::SettingDamageOverflow) && damage<0 ? INT_MAX : damage;
}
int replaySpeed(int normal)
{
    return setting(World::SettingReplaySpeed) ? setting(World::SettingReplaySpeed) : normal;
}

// Cheat codes for the players at this computer.
bool cheatCodes()
{
    return !cheatsDisabled() && (!gpGame->IsMultiplayer() || (setting(World::SettingMultiplayerCheats) && !gbRemoteOn));
}

void checkSpeed()
{
    if (setting(World::SettingCombatSpeed) && gConfig.iCombatSpeed>setting(World::SettingCombatSpeed))
        gConfig.iCombatSpeed=setting(World::SettingCombatSpeed);
}
// Also with a hero that WoG lends the guards; its owner has left the game.
bool waterBattle(const hero* defender)
{
    return setting(World::SettingShipCombat) && (!defender || unsigned(defender->playerOwner)>=kNumPlayers ||
        gpGame->playerDead[defender->playerOwner]);
}
bool chargeDimensionDoor(bool blocked)
{
    return !blocked || !setting(World::SettingFreeDoor);
}
bool archRepairs() { return setting(World::SettingGemPlugin)!=0; }
bool buildingHints() { return setting(World::SettingGemPlugin) && setting(World::SettingBuildingHints); }
int primaryLimit() { return archRepairs() ? UCHAR_MAX : SCHAR_MAX; }

bool treasureGuard(const NewmapCell& cell,type_point point,type_point& guard)
{
    static const signed char around[8][2]={{-1,0},{1,0},{-1,1},{0,1},{1,1},{-1,-1},{0,-1},{1,-1}};
    if (!archRepairs() || (cell.type!=ARTIFACT && cell.type!=BLACK_BOX && cell.type!=SCHOLAR && cell.type!=SPELL_SCROLL) ||
        !(::GetMapExtra(point.x,point.y,point.z) & MAP_EXTRA_MONSTER))
        return false;
    for (int i=0; i<8; ++i) {
        const int x=point.x+around[i][0],y=point.y+around[i][1];
        if (x<0 || y<0 || x>=MAP_WIDTH || y>=MAP_HEIGHT || gpAdvManager->GetCell(x,y,point.z)->type!=MONSTER)
            continue;
        // The return value reports presence. The origin is a valid square.
        guard=type_point(x,y,point.z);
        return true;
    }
    return false;
}

bool blockVisit(const hero& h)
{
    if (!setting(World::SettingForeignTown))
        return false;
    type_point p=h.get_location();
    int id=gpGame->GetTownId(p.x,p.y,p.z);
    if (id<0)
        return false;
    int owner=gpGame->townPool[id].playerOwner;
    return owner<0 || !gpGame->OnSameTeam(owner,h.playerOwner);
}

// The levels of the mage guild that the city's faction can build.
int restoredGuildLimit(const town& city)
{
    if (!setting(World::SettingRestoreGuilds) || !generatedMap())
        return 0;
    int level=0;
    while (level<MAGE_GUILD_LEVELS && (gTownEligibleBuildMask[city.townType] & bitNumber[MAGE_GUILD_ID+level]))
        ++level;
    return level;
}

// The town has its own resource bar. On tall screens the plugin skips
// the adventure bar update while that manager has control.
bool redrawAdventureResources(int displayHeight)
{
    return displayHeight < 660 || !plugins() || !gpTownManager || !gpExec
        || gpExec->currentManager != gpTownManager;
}

void repairMonsters()
{
    if (!setting(World::SettingSmallestBand) || !gpGame || !gpAdvManager)
        return;
    for (int z=0;z<gpGame->GetNumMapLevels();++z)
        for (int y=0;y<MAP_HEIGHT;++y)
            for (int x=0;x<MAP_WIDTH;++x) {
                NewmapCell* cell=gpGame->worldMap.cell(x,y,z);
                if (!cell->is_trigger || cell->type!=MONSTER)
                    continue;
                if (cell->monster_info.qty==setting(World::SettingCorruptBand)) {
                    type_point p(x,y,z);
                    gpAdvManager->EraseObj(cell,p,true);
                } else if (cell->monster_info.qty<setting(World::SettingSmallestBand))
                    cell->monster_info.qty=setting(World::SettingSmallestBand);
            }
}

// The plugin of the Game Enhancement Mod keeps the last description it made and
// the skills for it. Only a box with exactly that description receives the label.
static std::string s_described, s_skillLine;
static int s_extraHeight;
static const char* s_skillFont;
static bool s_below;
static const ArtifactPopup* s_popup;
static const char s_skillPath[]="gem_plugin.artifact_hints.primary_skills.";

// HintsText::load, 0x10007B00. The release overrides even the stock colours.
static const char* skillFormat(const char* field,const char* fallback)
{
    const char* value=findModText(std::string(s_skillPath)+field);
    return value ? value : fallback;
}

static bool artifactSkills(int id,int* skills)
{
    const TArtifactTraits& t=akArtifactTraits[id];
    int i,j;
    for (j=0;j<4;++j)
        skills[j]=g_artifactPrimarySkillBonuses[id][j]+artifactBonus(id,j)+gearBonus(id,j);
    if (unsigned(t.m_comboType)<kNumCombinationArtifacts)
        for (i=0;i<kNumArtifactTypes;++i)
            if (g_combinationArtifacts[t.m_comboType].m_components[i])
                for (j=0;j<4;++j)
                    skills[j]+=g_artifactPrimarySkillBonuses[i][j];
    return skills[0] || skills[1] || skills[2] || skills[3];
}

// 0x10006890: beside each skill stands the difference to the artifact worn in
// the only place where this one fits. Several places give no comparison.
static std::string skillLine(int id,const hero* viewer)
{
    int now[4], worn[4]={0,0,0,0};
    int other=eArtifactNone;
    if (viewer) {
        int slot, place=-1;
        for (slot=0; slot<kNumArtifactSlots && viewer->get_artifact(TArtifactSlot(slot)).type!=id; ++slot) {}
        if (slot<kNumArtifactSlots)
            place=slot;
        else
            for (slot=0; slot<kNumArtifactSlots; ++slot)
                if (viewer->fitsArtifactSlot(TArtifact(id),TArtifactSlot(slot))) {
                    if (place>=0) {
                        place=-1;
                        break;
                    }
                    place=slot;
                }
        if (place>=0)
            other=viewer->get_artifact(TArtifactSlot(place)).type;
    }
    const bool some=artifactSkills(id,now);
    const bool before=unsigned(other)<kNumArtifactTypes && artifactSkills(other,worn);
    if (!some && !before)
        return "";
    std::string values[4];
    for (int i=0; i<4; ++i) {
        const int change=now[i]-worn[i];
        values[i]=numberText(now[i]);
        if (other!=eArtifactNone && other!=id && change) {
            const char* delta=change>0 ? skillFormat("increase_format","{~LightGreen}(+%d)}") :
                                         skillFormat("decrease_format","{~r}(%d)}");
            values[i]+=" "+fillText(delta,numberText(change));
        }
    }
    const char* form=skillFormat("text_format",
        "{~>PSKIL21.def:0:0}%s {~>PSKIL21.def:0:1}%s {~>PSKIL21.def:0:2}%s {~>PSKIL21.def:0:3}%s}");
    return richText(fillText(form,values[0],values[1],values[2],values[3],""));
}

// 0x10006460. The colour of a part: worn, in the backpack or missing.
static std::string partList(int combo,const hero& viewer)
{
    std::string list;
    int worn=0, parts=0;
    for (int id=0; id<kNumArtifactTypes; ++id) {
        if (akArtifactTraits[id].m_targetCombo!=combo || !akArtifactTraits[id].m_name)
            continue;
        ++parts;
        int i, packed=0;
        for (i=0; i<kNumArtifactSlots && viewer.get_artifact(TArtifactSlot(i)).type!=id; ++i) {}
        const bool here=i<kNumArtifactSlots;
        worn+=here;
        for (i=0; i<HERO_BACKPACK_CAPACITY; ++i)
            packed+=viewer.get_backpack(i).type==id;
        list+='\n';
        list+=colorTags(here ? "{~LightGreen}" : packed ? "{~Orange}" : "{~Grey}");
        list+=akArtifactTraits[id].m_name;
        if (packed>1)
            list+=format_string(" (%d)",packed);
        list+=colorTags("{~}");
    }
    return colorTags(format_string("\n%s%s (%d/%d):{~}\n",worn ? "{~LightGreen}" : "{~Grey}",
        akArtifactTraits[g_combinationArtifacts[combo].m_artifactId].m_name,worn,parts).c_str())+list;
}

std::string artifactDetails(int id,const char* text,const hero* viewer,bool plain)
{
    std::string info=text ? text : "";
    const bool parts=setting(World::SettingArtifactParts)!=0, skills=setting(World::SettingArtifactSkills)!=0;
    if ((!parts && !skills) || unsigned(id)>=kNumArtifactTypes)
        return info;
    s_extraHeight=0;
    s_skillLine.erase();
    const int combo=akArtifactTraits[id].m_targetCombo;
    if (parts && viewer && !plain && unsigned(combo)<kNumCombinationArtifacts) {
        info+="\n\n";
        info+=partList(combo,*viewer);
        s_extraHeight=300;
    }
    // BuildUpArtifactDescription, 0x10006F34. The separate widget has room
    // for one line above the description, or two blank lines below it.
    if (skills) {
        const std::string line=skillLine(id,viewer);
        if (!line.empty()) {
            s_below=gemOption(std::string(s_skillPath)+"place_below_text");
            if (gemOption(std::string(s_skillPath)+"external_widget")) {
                const char* face=skillFormat("external_widget_font","medfont.fnt");
                s_skillFont=ResourceManager::HasFont(face) ? face : "medfont.fnt";
                s_skillLine=line;
                info=s_below ? info+"\n\n" : "\n"+info;
            } else
                info=s_below ? info+"\n\n"+line : line+"\n\n"+info;
            if (!s_extraHeight)
                s_extraHeight=100;
        }
    }
    s_described=info;
    return info;
}

// The original increases both 200-pixel limits in CalculateNormalDialogSize
// for this message only (0x4F65D6 and 0x4F6630).
ArtifactPopup::ArtifactPopup(const char* text)
    : m_previous(s_popup),m_font(NULL),m_below(false),m_extraHeight(0)
{
    s_popup=NULL;
    if (!text || !s_extraHeight || s_described!=text)
        return;
    m_extraHeight=s_extraHeight;
    s_extraHeight=0;
    if (!s_skillLine.empty()) {
        m_line.swap(s_skillLine);
        m_font=s_skillFont;
        m_below=s_below;
        s_popup=this;
    }
}

ArtifactPopup::~ArtifactPopup()
{
    s_popup=m_previous;
}

const ArtifactPopup* ArtifactPopup::takeLabel()
{
    const ArtifactPopup* result=s_popup;
    s_popup=NULL;
    return result;
}

// Game Bug Fixes Extended uses the same occupancy test for a backward
// step and for the space on either side of a possible attack position.
bool freeAttackHex(int hex)
{
    if (hex <= 0 || !combatManager::ValidHex(hex))
        return false;
    const army* occupant = gpCombatManager->cell[hex].get_army();
    return (!occupant || occupant->numTroops <= 0) && !gpCombatManager->HexIsBlocked(hex);
}

// Before searching a path to an enemy, try all six approaches. A wide
// attacker needs a pair of hexes in one row. Either end can touch the
// target, and the second hex the stack already occupies is available.
bool hasAttackSpace(const army& stack, int target)
{
    const int second = stack.get_second_grid_index();
    for (int i = 0; i < COMBAT_DIRECTION_COUNT; ++i) {
        int hex = gpCombatManager->gAdjacentIndex[target][ECombatDirection(i)];
        if (hex == stack.gridIndex || hex == second)
            return true;
        if (target > 0 && freeAttackHex(hex)
            && (!stack.Is(creatureDoubleWide) || hex + 1 == second || hex - 1 == second
                || freeAttackHex(hex + 1) || freeAttackHex(hex - 1)))
            return true;
    }
    return false;
}

// A stack revived in the round in which it defended can get a turn
// without the usual round reset. Remove only the defense it actually got.
void regainTurn(army& stack)
{
    if (setting(World::SettingClearDefense) && stack.Is(creatureDefending)) {
        stack.sMonInfo.defenseSkill=max(0,stack.sMonInfo.defenseSkill-stack.DefendBonus);
        stack.DefendBonus=0;
        stack.sMonInfo.attributes&=~creatureDefending;
    }
}

bool meleeCommander(army& stack)
{
    if (!setting(World::SettingCommanderMelee) || stack.armyType<eCreatureCommanderAttacker ||
        stack.armyType>=eCreatureSylvanCentaur || !stack.Is(creatureShootingArmy))
        return false;
    stack.sMonInfo.attributes&=~creatureShootingArmy;
    return true;
}

int tacticalChoice(combatManager& b,int spell,int hex)
{
    if (!handles(onTacticalSpell) || unsigned(b.currControl)>=2 ||
        b.IsLocalHuman[b.currControl] || !b.ValidHex(hex) || unsigned(spell)>=kNumSpells)
        return spell;
    hero* caster=b.Heroes[b.currControl];
    army* target=b.cell[hex].get_army();
    if (!caster || !target || !caster->is_in_spellbook(eSpellBerserk))
        return spell;
    TacticalSpell e={0};
    e.spell=spell;
    e.fire=caster->get_spell_level(eSpellBerserk,b.m_magicTerrain);
    e.known=true;
    e.mana=caster->mana;
    e.price=caster->GetManaCost(eSpellBerserk,b.ArmyGroups[1-b.currControl],b.m_magicTerrain);
    e.valid=b.ValidSpellTargetArmy(eSpellBerserk,b.currControl,target,true,combatManager::eCasterHero);
    TacticalSpellResult r={0};
    // combatManager::CastSpell will charge the chosen spell once.
    return emit(e,r) && r.berserk && e.price<=caster->mana ? eSpellBerserk : spell;
}

// The strongest penalty in a category replaces the stock -1. Own-army
// bonuses are additive. Both the hover text and the battle use this rule.
int influence(const armyGroup* group,Influence kind,int* creature)
{
    if (!group || unsigned(kind) > LuckPenalty)
        return 0;
    const unsigned char* values = s_influence[kind];
    int amount=0;
    for (int i=0;i<7;++i) {
        int unit=group->armies[i];
        if (unsigned(unit)>=kNumCreatureAndSiegeWeaponTypes || group->numTroops[i]<=0)
            continue;
        if (values[unit]>amount) {
            amount=values[unit];
            if (creature) *creature=unit;
        }
    }
    return amount;
}

bool describeInfluence(const armyGroup* group,Influence kind,std::string& line)
{
    int creature=-1;
    int amount=influence(group,kind,&creature);
    if (!amount || !unitAvailable(creature))
        return false;
    char value[16];
    sprintf(value," %+d",(kind==MoralePenalty || kind==LuckPenalty) ? -amount : amount);
    line+="\n";
    line+=GetArmyName(TCreatureType(creature));
    line+=value;
    return true;
}

// 0x10006B35. Uland (Clova in the hero table) and Deemer start
// with the Basic rank in both of their skills.
int pluginSkillRank(int hero, int slot, int current, bool restore)
{
    if ((hero == eHeroClova && slot == 0) || (hero == eHeroDeemer && slot == 1))
        return restore ? eMasteryAdvanced : eMasteryBasic;
    return current;
}

// 0x1000BAD5. The computer and the spell book treat Land Mine and
// Fire Wall as damage spells.
u32 pluginSpellFlags(int spell, u32 current, bool restore)
{
    if (spell == eSpellLandMine || spell == eSpellFireWall)
        return restore ? current & ~SPELL_FLAG_DAMAGE : current | SPELL_FLAG_DAMAGE;
    return current;
}

void pluginTables(bool restore)
{
    // A map can start with an Artifact Merchant or a Freelancers Guild
    // and no Marketplace. The plugin sets the first entry of all three
    // tables to the same rate (0x678344, 0x678370, 0x67839C).
    const float rate = restore ? 0.0f : 0.1f;
    fTradingPostEfficency[0] = fArtifactEfficency[0] = fCreatureEfficency[0] = rate;

    for (int i = 0; i < kNumHeroes; ++i) {
        THeroTraits& traits = g_heroTraitsStorage[i];
        traits.m_1stSkillLevel = TSkillMastery(pluginSkillRank(i, 0, traits.m_1stSkillLevel, restore));
        traits.m_2ndSkillLevel = TSkillMastery(pluginSkillRank(i, 1, traits.m_2ndSkillLevel, restore));
    }
    for (int spell = 0; spell < kNumSpells; ++spell) {
        TSpellTraits& traits = g_spellTraitsImp[spell];
        traits.m_flags = pluginSpellFlags(spell, traits.m_flags, restore);
    }
}

}
