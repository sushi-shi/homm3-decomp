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
#include "era_repairs.h"
#include "era_options.h"
#include "era_enhancement.h"
#include "era_gear.h"
#include "advmgr.h"
#include "prefs.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static ClassicRulesResult s_rules;
static DwellingGoalResult s_goal={-1,-1};

void classicRules(bool clear,const char* campaign,int scenario)
{
    memset(&s_rules,0,sizeof(s_rules));
    s_goal.kind=s_goal.subtype=-1;
    s_goal.personal=0;
    if (!clear && campaign && *campaign && handles(onDwellingGoal)) {
        DwellingGoal e={{0}};
        strncpy(e.campaign,campaign,sizeof(e.campaign)-1);
        e.scenario=scenario;
        emit(e,s_goal);
    }
    // Expansion troops can appear without the optional GEM fixes.
    if (!clear && unitAvailable(eCreatureSupremeArchangel)) {
        s_rules.morale[eCreatureSupremeArchangel]=2;
        s_rules.enemyMorale[eCreatureBloodDragon]=2;
        s_rules.enemyMorale[eCreatureDracolich]=1;
        s_rules.enemyLuck[eCreatureHellBaron]=2;
        s_rules.luck[eCreatureGhostBehemoth]=2;
    }
    if (!clear && handles(onClassicRules)) {
        ClassicRules e={generatedMap()};
        emit(e,s_rules);
    }
}

bool expandedEquipment() { return s_rules.equipment!=0; }
bool checkOwner() { return s_rules.ownerCheck!=0; }

int levelCap()
{
    int map=gpGame->sMapHeader.m_maxHeroLevel;
    if (!s_rules.oneNotice)
        return map;
    if (s_rules.limit && (!map || map>s_rules.limit))
        return s_rules.limit;
    return map>74 ? 74 : map;
}

void limitExperience(hero& h)
{
    if (!s_rules.oneNotice)
        return;
    if (h.experience<0)
        h.experience=0;
    int limit=levelCap();
    if (limit>0 && h.experience>hero::GetExperience(limit))
        h.experience=hero::GetExperience(limit);
}

bool levelNotice(int id)
{
    if (!s_rules.oneNotice || unsigned(id)>=kNumHeroes)
        return true;
    if (read(LevelNotice,id))
        return false;
    store(LevelNotice,id,1);
    return true;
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
    if (!handles(onArtifactWork) || unsigned(slot)>=(backpack ? HERO_BACKPACK_CAPACITY : kNumArtifactSlots)
        || h.playerOwner!=giCurPlayer || unsigned(giCurPlayer)>=kNumPlayers ||
        !gpGame->IsLocalHuman(giCurPlayer) || gpGame->IsMultiplayer())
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

    ArtifactWork e={0};
    e.slot=slot+(backpack ? kNumArtifactSlots : 0);
    e.product=recipe.m_artifactId;
    e.split=split;
    int i;
    for (i=0;i<kNumArtifactSlots;++i)
        e.items[i]=h.get_artifact(TArtifactSlot(i)).type;
    for (i=0;i<HERO_BACKPACK_CAPACITY;++i)
        e.items[kNumArtifactSlots+i]=h.get_backpack(i).type;
    for (i=0;i<kNumArtifactTypes;++i)
        e.parts[i]=recipe.m_components[i];
    ArtifactWorkResult r={{0}};
    if (!emit(e,r) || !r.complete || !r.selected[e.slot])
        return false;

    // Check a bijection to the real recipe before consuming anything.
    std::bitset<kNumArtifactTypes> need;
    if (split)
        need.set(e.product);
    else
        need=recipe.m_components;
    for (i=0;i<kNumArtifactSlots+HERO_BACKPACK_CAPACITY;++i) {
        if (!r.selected[i]) continue;
        int part=e.items[i];
        if (unsigned(part)>=kNumArtifactTypes || !need[part])
            return false;
        need.reset(part);
    }
    if (need.any())
        return false;
    hero updated=h;
    // The backpack compacts after a removal. Consume from the end.
    for (i=HERO_BACKPACK_CAPACITY-1;i>=0;--i)
        if (r.selected[kNumArtifactSlots+i])
            updated.remove_backpack_artifact(short(i));
    for (i=0;i<kNumArtifactSlots;++i)
        if (r.selected[i])
            updated.remove_artifact(TArtifactSlot(i));
    bool ok;
    if (split) {
        hero empty=updated;
        ok=splitParts(updated,recipe,r.packFirst!=0);
        if (!ok && r.packFirst) {
            // Reserve room for pieces that cannot be worn at all.
            updated=empty;
            ok=splitParts(updated,recipe,false);
        }
    } else {
        ok=place(updated,recipe.m_artifactId,r.packFirst!=0);
    }
    if (!ok) {
        if (ask)
            NormalDialog("There is not enough room for every artifact.",NORMAL_DIALOG_DEFAULT);
        return ask;
    }
    if (ask && (split ? h.showDisassembleArtifactDialog(id) :
                         h.showAssembleArtifactDialog(id))!=DIALOG_RETURN_ACCEPT)
        return true;
    h=updated;
    return true;
}


bool longDescription() { return s_rules.largeText!=0; }
bool classicNotice() { return s_rules.skipTactics!=0; }
bool rejectOutside(int x,int y,int left,int top,int width,int height)
{
    return s_rules.swapBounds && (x<left || y<top || x>=left+width || y>=top+height);
}
int combatPrice(int unit)
{
    if (s_rules.warMachinePrice && unit>=eCreatureCatapult && unit<=eCreatureAmmoCart)
        return s_rules.warMachinePrice;
    return akCreatureTypeTraits[unit].cost[GOLD];
}
int combatClamp(int damage)
{
    return s_rules.overflow && damage<0 ? INT_MAX : damage;
}
int soloSpeed(int normal)
{
    // HERO_SPEED_JUMP is the highest defined adventure movement mode.
    return s_rules.solo ? s_rules.solo : normal;
}
void checkSpeed()
{
    if (s_rules.speed && unsigned(gConfig.iCombatSpeed)>unsigned(s_rules.speed))
        gConfig.iCombatSpeed=s_rules.speed;
}
bool waterBattle() { return s_rules.shipCombat!=0; }

bool blockVisit(const hero& h)
{
    if (!s_rules.foreignTown)
        return false;
    type_point p=h.get_location();
    int id=gpGame->GetTownId(p.x,p.y,p.z);
    if (id<0)
        return false;
    int owner=gpGame->townPool[id].playerOwner;
    return owner<0 || !gpGame->OnSameTeam(owner,h.playerOwner);
}

int restoredGuildLimit(const town& city)
{
    if (!handles(onGuildRestoration) || !generatedMap())
        return 0;
    GuildRestoration e={city.townType,true};
    GuildRestorationResult r={0};
    return emit(e,r) ? r.level : 0;
}

void repairMonsters()
{
    if (!s_rules.minimumQuantity || !gpGame || !gpAdvManager)
        return;
    for (int z=0;z<gpGame->GetNumMapLevels();++z)
        for (int y=0;y<MAP_HEIGHT;++y)
            for (int x=0;x<MAP_WIDTH;++x) {
                NewmapCell* cell=gpGame->worldMap.cell(x,y,z);
                if (!cell->is_trigger || cell->type!=MONSTER)
                    continue;
                if (cell->monster_info.qty==s_rules.corruptQuantity) {
                    type_point p(x,y,z);
                    gpAdvManager->EraseObj(cell,p,true);
                } else if (cell->monster_info.qty<s_rules.minimumQuantity)
                    cell->monster_info.qty=s_rules.minimumQuantity;
            }
}

void keymasterHint(char* text,int size,int color,int bit,bool popup)
{
    if (!handles(onKeymasterHint) || unsigned(color)>=KEY_COLOR_COUNT)
        return;
    KeymasterHint e={(gpGame->GuardFlags[color]&bit)!=0};
    KeymasterHintResult r={0};
    if (emit(e,r) && r.text[0] && strlen(text)+strlen(r.text)+3<=unsigned(size)) {
        strcat(text,popup ? "\n\n" : " ");
        strcat(text,r.text);
    }
}

bool limitGenerators(const generator& site,bool& personal)
{
    personal=s_goal.personal!=0;
    return (s_goal.kind<0 || s_goal.kind==site.genClass) &&
           (s_goal.subtype<0 || s_goal.subtype==site.genType);
}

std::string artifactDetails(int id,const char* text)
{
    std::string info=text ? text : "";
    if (!handles(onArtifactDetails) || unsigned(id)>=kNumArtifactTypes)
        return info;
    const TArtifactTraits& t=akArtifactTraits[id];
    ArtifactDetails e={enhancements()};
    e.component=t.m_targetCombo>=0;
    e.assembled=t.m_comboType>=0;
    int index=e.assembled ? t.m_comboType : t.m_targetCombo;
    const TArtifactComboTraits* recipe=unsigned(index)<kNumCombinationArtifacts ?
            &g_combinationArtifacts[index] : NULL;
    int i,j;
    for (j=0;j<4;++j)
        e.bonuses[j]=g_artifactPrimarySkillBonuses[id][j]+artifactBonus(id,j)+gearBonus(id,j);
    if (e.assembled && recipe)
        for (i=0;i<kNumArtifactTypes;++i)
            if (recipe->m_components[i])
                for (j=0;j<4;++j)
                    e.bonuses[j]+=g_artifactPrimarySkillBonuses[i][j];
    ArtifactDetailsResult r={{0}};
    if (!emit(e,r))
        return info;
    if (r.skills[0]) {
        info+="\n\n";
        info+=r.skills;
    }
    if (r.list && recipe && unsigned(recipe->m_artifactId)<kNumArtifactTypes &&
        akArtifactTraits[recipe->m_artifactId].m_name) {
        info+="\n\n{";
        info+=akArtifactTraits[recipe->m_artifactId].m_name;
        info+="}\n";
        bool first=true;
        for (i=0;i<kNumArtifactTypes;++i) {
            if (!recipe->m_components[i] || !akArtifactTraits[i].m_name) continue;
            if (!first) info+=", ";
            info+=akArtifactTraits[i].m_name;
            first=false;
        }
    }
    return info;
}

// A stack revived in the round in which it defended can get a turn
// without the usual round reset. Remove only the defense it actually got.
void regainTurn(army& stack)
{
    if (s_rules.clearDefense && stack.Is(creatureDefending)) {
        stack.sMonInfo.defenseSkill=max(0,stack.sMonInfo.defenseSkill-stack.DefendBonus);
        stack.DefendBonus=0;
        stack.sMonInfo.attributes&=~creatureDefending;
    }
}

bool meleeCommander(army& stack)
{
    if (!s_rules.commanderMelee || stack.armyType<eCreatureCommanderAttacker ||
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
    if (!caster || !target || !caster->SpellIsAvailable(eSpellBerserk))
        return spell;
    TacticalSpell e={0};
    e.spell=spell;
    e.fire=caster->get_spell_level(eSpellBerserk,b.m_magicTerrain);
    e.known=true;
    e.mana=caster->mana;
    e.cost=caster->GetManaCost(eSpellBerserk,b.ArmyGroups[1-b.currControl],b.m_magicTerrain);
    e.valid=b.ValidSpellTargetArmy(eSpellBerserk,b.currControl,target,true,combatManager::eCasterHero);
    // Defer the random draw until the module has confirmed eligibility.
    TacticalSpellResult r={0};
    if (!emit(e,r) || !r.berserk)
        return spell;
    e.roll=SRandom(0,1);
    r.berserk=0;
    return emit(e,r) && r.berserk ? eSpellBerserk : spell;
}

// The strongest penalty in a category replaces the stock -1. Own-army
// bonuses are additive. Both the hover text and the battle use this rule.
int influence(const armyGroup* group,Influence kind,int* creature)
{
    if (!group)
        return 0;
    const int* values=kind==MoraleAura ? s_rules.morale :
            kind==MoralePenalty ? s_rules.enemyMorale :
            kind==LuckAura ? s_rules.luck : s_rules.enemyLuck;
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

}
