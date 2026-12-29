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
#include "era_career.h"
#include "era_engineering.h"
#include "era_sites.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "era_creatures.h"
#include "army.h"
#include "armygrp.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "advmgr.h"
#include "era_field.h"
#include "era_magic.h"
#include "era_training.h"
#include "era_dialog.h"
#include "soundmgr.h"
#include "philai.h"
#include "era_relics.h"
#include "era_ranks.h"
#include "era_rule_combat.h"
#include "era_human_ai.h"
#include "townmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// The three artifacts of resistance together. The script adds this to each stack in
// battle, so the hero window does not show it. An Orb of Vulnerability on either side
// takes it away. Apply this reduction before the Unicorn's aura.
float resistanceSet(const hero* target,const hero* caster,float chance)
{
    const SkillRulesResult& rules=rates(0);
    if (!rules.setBonus || chance<=0.0f || !target ||
        target->IsWieldingArtifact(TArtifact(rules.suppressor)) ||
        (caster && caster->IsWieldingArtifact(TArtifact(rules.suppressor))))
        return chance;
    for (int i=0; i<3; ++i)
        if (!target->IsWieldingArtifact(TArtifact(rules.setPieces[i])))
            return chance;
    return max(0.0f,chance-rules.setBonus/100.0f);
}

// Every stack that joins a battle at sea, machines and summoned creatures too.
void sail(army& stack)
{
    const hero* who=unsigned(stack.group)<2 ? gpCombatManager->Heroes[stack.group] : NULL;
    if (!who || !(who->flags&hero::HERO_FLAG_IN_BOAT))
        return;
    const SkillRulesResult& rules=rates(skillRank(who,eSecSkillNavigation));
    stack.sMonInfo.attackSkill+=rules.seaAttack;
    stack.sMonInfo.defenseSkill+=rules.seaDefense;
}

// The stack that keeps its turn after the spell of its hero was countered.
static army* s_resumed;

// WoG 202. A hero's spell is helpful by its kind, a creature's by the side of the
// target. The caster pays in both cases.
void counterSpell(combatManager& b)
{
    if (b.InPlacementPhase || !handles(onCounterSpell))
        return;
    const bool magic=b.giNextAction==COMBAT_ACTION_CAST_SPELL;
    if (!magic && b.giNextAction!=COMBAT_ACTION_ARMY_CAST_SPELL)
        return;
    const int side=b.currControl, other=1-side, hex=b.giNextActionGridIndex;
    if (unsigned(side)>1 || unsigned(b.currArmyGroup)>1 ||
        unsigned(b.currArmyIndex)>=unsigned(b.numArmies[b.currArmyGroup]) ||
        !b.Heroes[other] || !b.Heroes[other]->SSLevel[eSecSkillEagleEye])
        return;
    army* caster=b.get_current_army();
    hero* owner=b.Heroes[side];
    const SpellID spell=SpellID(b.giNextActionExtra);
    army* target=b.ValidHex(hex) ? b.cell[hex].get_army() : NULL;
    int cost=0;
    if (magic) {
        if (!owner || unsigned(spell)>=kNumSpells || akSpellTraits[spell].m_karma!=1 ||
            (b.bSpellsCast[side] && !b.DebugNoSpellLimit) || !b.can_cast_spells(b.currControl,true) ||
            !spellVisible(*owner,spell,false))
            return;
        cost=owner->GetManaCost(spell,b.ArmyGroups[other],b.m_magicTerrain);
        if (cost>owner->mana)
            return;
        const TSkillMastery school=owner->get_spell_level(spell,b.m_magicTerrain);
        if (SpellTargetsASingleArmy(spell,school)) {
            if (!b.ValidSpellTarget(spell,school,hex,side,true,combatManager::eCasterHero))
                return;
            if (spell==eSpellSacrifice &&
                !b.sacrifice_targets(hex,b.giNextActionGridIndex2,combatManager::eCasterHero).valid())
                return;
            if (spell==eSpellTeleport && (!target || !b.ValidHex(b.giNextActionGridIndex2) ||
                !b.is_valid_teleport(target,b.giNextActionGridIndex2,school)))
                return;
            if (spell==eSpellClone && b.numArmies[side]>=combatManager::MAX_COMBAT_ARMIES)
                return;
        } else if (!b.HasValidSpellTarget(spell,school,side,true,combatManager::eCasterHero))
            return;
    } else {
        // The last body of the hex, for creatures that raise the dead.
        if (!target && b.ValidHex(hex) && b.cell[hex].iBodiesInHex>0)
            target=b.cell[hex].get_dead_army(b.cell[hex].iBodiesInHex-1);
        if (!target || target->group!=side || caster->sMonInfo.m_numSpells<=0 || !caster->can_cast_spell(hex))
            return;
    }
    CounterSpell e={{0}};
    for (int i=0; i<2; ++i) {
        const hero* h=b.Heroes[i];
        if (!h)
            continue;
        e.ranks[i]=h->SSLevel[eSecSkillEagleEye];
        e.bird[i]=h->IsWieldingArtifact(eArtifactBirdOfPerception);
        e.watchman[i]=h->IsWieldingArtifact(eArtifactStoicWatchman);
        e.emblem[i]=h->IsWieldingArtifact(eArtifactEmblemOfCognizance);
    }
    e.caster=side;
    strncpy(e.hero,b.Heroes[other]->name,sizeof(e.hero)-1);
    strncpy(e.victim,magic ? owner->name : caster->GetName(),sizeof(e.victim)-1);
    CounterSpellResult r={0};
    if (!emit(e,r) || !r.cancel)
        return;
    const bool visible=!b.IsQuickCombat() && b.mainWindow;
    if (visible) {
        launch_sample("telptin.82m");
        b.SpellEffect(eSpellEffectForcefield_2,target ? target : caster,combatManager::DEFAULT_FRAME_DELAY,false);
    }
    if (magic) {
        owner->UseSpell(cost);
        b.bSpellsCast[side]=1;
        // The original ends the turn and gives the next one to the same stack.
        b.giNextAction=COMBAT_ACTION_SKIP_TURN;
        s_resumed=caster;
        if (visible) {
            b.mainWindow->WidgetSetStatus(TCombatWindow::COMBAT_CAST_SPELL_ID,
                                          widget::WIDGET_DIMMED|widget::WIDGET_UPDATE);
            b.SpellEffect(eSpellEffectMagicChannel_Spew,side ? 16 : 0,100,false);
        }
    } else {
        --caster->sMonInfo.m_numSpells;
        b.giNextAction=COMBAT_ACTION_SKIP_TURN;
        if (visible)
            b.SpellEffect(eSpellEffectMagicChannel_Spew,caster,combatManager::DEFAULT_FRAME_DELAY,false);
    }
    if (visible) {
        char message[300];
        if (magic)
            sprintf(message,"%s  %d spell points spent.",r.log,cost);
        else
            sprintf(message,"%s  One creature cast spent.",r.log);
        b.mainWindow->combat_message(message,true,false);
    }
}

army* resumeTurn(army* next)
{
    if (!s_resumed)
        return next;
    army* stack=s_resumed;
    s_resumed=NULL;
    stack->sMonInfo.attributes&=~creatureDone;
    return stack;
}

FieldSkills::FieldSkills() : m_map(MemoryActor::forMap())
{
    owners[0]=owners[1]=NULL;
    groups[0]=groups[1]=NULL;
    mana[0]=mana[1]=0;
    memset(units,-1,sizeof(units));
    memset(quantity,0,sizeof(quantity));
}

FieldSkills::~FieldSkills()
{
    finish();
}

// Mysticism of one side takes mana from the other until the battle is over.
void FieldSkills::seal(int side,bool human)
{
    hero* who=owners[side];
    hero* rival=owners[1-side];
    if (!handles(onSkillClash) || !who || !rival || !m_map.sameMap() || rival->mana<=0)
        return;
    SkillClash e={who->SSLevel[eSecSkillMysticism],rival->mana};
    strncpy(e.hero,who->name,sizeof(e.hero)-1);
    strncpy(e.rival,rival->name,sizeof(e.rival)-1);
    SkillClashResult r={0};
    if (!emit(e,r) || r.sealed<=0 || r.sealed>rival->mana)
        return;
    if (human && r.notice[0]) {
        std::vector<type_dialog_resource> pictures;
        addPicture(pictures,RES_SECONDARY_SKILL,eSecSkillMysticism*3+2+e.mysticism);
        askPictures(r.notice,pictures,NORMAL_DIALOG_DEFAULT,NULL);
    }
    if (!m_map.sameMap() || rival->mana!=e.mana)
        return;
    mana[1-side]=r.sealed;
    rival->mana=short(rival->mana-r.sealed);
}

void FieldSkills::begin(hero* left,hero* right,armyGroup* attack,armyGroup* defense,bool human)
{
    // The stronger Tactics takes the switch off both heroes for good (75 wog 613).
    if (replaceTactics()) {
        if (left)
            left->formation&=~hero::PlacementFormation;
        if (right)
            right->formation&=~hero::PlacementFormation;
    }
    if (advancedClasses()) {
        // 35027: without deployment every battle takes the Tactics switch off the
        // hero for good. WoG reads this switch for either side.
        if (!deployTactics()) {
            if (left && left->SSLevel[eSecSkillBattleTactics])
                left->formation&=~hero::PlacementFormation;
            if (right && right->SSLevel[eSecSkillBattleTactics])
                right->formation&=~hero::PlacementFormation;
        }
        clearCare();
        battleOwners(left,right);
    }
    if (!handles(onFieldRescue) && !handles(onSkillClash) && !handles(onBattleReward))
        return;
    owners[0]=left;
    owners[1]=right;
    groups[0]=attack;
    groups[1]=defense;
    mana[0]=mana[1]=0;
    seal(0,human);
    seal(1,human);
    for (int side=0; side<2; ++side) {
        if (!owners[side])
            continue;
        if (groups[side])
            for (int i=0; i<7; ++i) {
                units[side][i]=groups[side]->armies[i];
                quantity[side][i]=groups[side]->numTroops[i];
            }
    }
}

void FieldSkills::aid(hero* who,int side)
{
    if (!handles(onFieldRescue) || !who || who->playerOwner<0 || !groups[side] ||
        !who->IsWieldingArtifact(eArtifactFirstAidTent))
        return;
    armyGroup& group=*groups[side];
    FieldRescue e={who->SSLevel[eSecSkillFirstAid],who->Level,who->IsWieldingArtifact(eArtifactAmmoCart)};
    strncpy(e.hero,who->name,sizeof(e.hero)-1);
    for (int i=0; i<7; ++i) {
        int type=group.armies[i];
        if (unitAvailable(type) && type==units[side][i] && group.numTroops[i]>0 &&
            group.numTroops[i]<quantity[side][i]) {
            e.losses[i]=quantity[side][i]-group.numTroops[i];
            e.health[i]=akCreatureTypeTraits[type].hitPoints;
        }
    }
    FieldRescueResult r={-1};
    if (!emit(e,r) || r.slot<0 || r.count<1 || r.count>e.losses[r.slot])
        return;
    group.numTroops[r.slot]+=r.count;
    syncRanks(group);
    if (gpGame->IsLocalHuman(who->playerOwner) && who->playerOwner==gpGame->GetLocalPlayerGamePos()) {
        std::vector<type_dialog_resource> pictures;
        addPicture(pictures,RES_MONSTER,group.armies[r.slot]);
        askPictures(r.notice,pictures,NORMAL_DIALOG_DEFAULT,NULL);
        refreshDialog();
    }
}

void FieldSkills::finish()
{
    for (int side=0; side<2; ++side) {
        hero* h=owners[side];
        if (h && mana[side] && m_map.sameMap())
            h->mana=short(min(int(SHRT_MAX),int(h->mana)+mana[side]));
        mana[side]=0;
        owners[side]=NULL;
    }
}

void FieldSkills::reward(hero* left,hero* right,int winner,bool human)
{
    hero* sides[2]={left,right};
    finish();
    if (unsigned(winner)<2)
        aid(sides[winner],winner);
    spoils(sides,units,quantity,winner,human);
}

void clearResumedTurn()
{
    s_resumed=NULL;
}

// The first round.
void battleSkills(combatManager& b)
{
    if (!handles(onLuckyRanks))
        return;
    for (int side=0; side<2; ++side) {
        hero* h=b.Heroes[side];
        if (!h || !h->SSLevel[eSecSkillLuck] || !b.ArmyGroups[side])
            continue;
        LuckyRanks e={h->SSLevel[eSecSkillLuck]};
        // Deployment can compact the map slots, kill an initial stack
        // or add a temporary copy. Draw only from surviving originals.
        army* eligible[7] = {0};
        int i;
        for (i=0; i<7; ++i)
            e.unit[i]=-1;
        for (i=0; i<b.numArmies[side]; ++i) {
            army& a=b.Armies[side][i];
            if (a.numTroops<=0 || !Rules::permanent(a) || !unitAvailable(a.armyType) ||
                a.get_controlling_side()!=side || eligible[a.origPos])
                continue;
            eligible[a.origPos]=&a;
            e.unit[a.origPos]=a.armyType;
        }
        LuckyRanksResult r={0};
        if (!emit(e,r))
            continue;
        for (i=0; i<7; ++i) {
            if (!eligible[i] || !r.fortune[i])
                continue;
            army& a=*eligible[i];
            a.sMonInfo.attackSkill=min(INT_MAX-2,a.sMonInfo.attackSkill)+2;
            a.sMonInfo.defenseSkill=min(INT_MAX-2,a.sMonInfo.defenseSkill)+2;
            if (b.SpellCastWorkChance(eSpellFortune,side,&a,false,true,combatManager::eCasterCreature)>0.0f)
                a.SetSpellInfluence(eSpellFortune,100,eMasteryNone,h);
        }
    }
}

// Original pick_a_monster: any creature of the map that is weaker than a Blood
// Dragon, except commanders, emissaries and war machines.
bool mayStray(int i)
{
    const TCreatureTypeTraits& t=akCreatureTypeTraits[i];
    return unitAvailable(i) && i!=122 && i!=124 && i!=126 && i!=128 && (i<160 || i>163) && (i<174 || i>191) &&
        t.level>=0 && t.level<=6 && t.wanderingHigh>0 && t.baseFightValue>0 &&
        t.baseFightValue<akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue;
}

static void scoutReport(const ScoutStep& e, const ScoutStepResult& r, int style)
{
    if (e.human && r.text[0])
        NormalDialog(r.text,style,-1,-1,RES_SECONDARY_SKILL,skillOffer(eSecSkillScouting,min(3,max(1,int(e.rank)))),
                     r.picture,r.item,-1,0,-1,0);
}

// The order of "event" and "part" in the event ScoutStep.
enum EStep { StepNone, StepRecruit, StepPatrol, StepTreasure, StepStudy };
enum EPart { PartStep, PartRecruit, PartPatrol, PartPrize };

// A band joins or fights. The second call gives the words for it.
// Returns true when the hero is gone.
static bool scoutBand(hero* h, ScoutStep& e, ScoutStepResult& r, const type_point& p)
{
    int unit=r.unit;
    if (!unitAvailable(unit) || (!e.human && (r.event!=StepRecruit || gpGame->IsHuman(h->playerOwner))))
        return false;
    const TCreatureTypeTraits& t=akCreatureTypeTraits[unit];
    const int event=r.event, owner=h->playerOwner, day=gpGame->get_current_turn();
    int n=r.amount;
    if (event==StepRecruit) {
        if (t.growthRate>INT_MAX-n)
            return false;
        n+=t.growthRate;
        if ((day<30 && unit>=132 && unit<=135) || (day<20 && t.level==6))
            unit=137;
        else if (day<8 && t.level==5)
            unit=138;
        if (!e.human) {
            if (n<=0 || !unitAvailable(unit))
                return false;
            for (int i=0; i<7; ++i)
                if (h->heroArmy.armies[i]==unit && h->heroArmy.numTroops[i]>INT_MAX-n)
                    return false;
            joinArmy(h,unit,n,false);
            return false;
        }
    } else {
        r.picture=RES_MONSTER;
        r.item=unit;
    }
    e.part=event==StepRecruit ? PartRecruit : PartPatrol;
    e.count=n;
    strncpy(e.singular,akCreatureTypeTraits[unit].m_name,sizeof(e.singular)-1);
    strncpy(e.plural,akCreatureTypeTraits[unit].m_plural_name,sizeof(e.plural)-1);
    int picture=r.picture, item=r.item;
    if (!emit(e,r))
        return false;
    r.picture=picture;
    r.item=item;
    if (event==StepRecruit) {
        scoutReport(e,r,NORMAL_DIALOG_DEFAULT);
        if (n>0) {
            do_monster_join_dialog(h,TCreatureType(unit),n);
            refreshMapLocators();
        }
        return false;
    }
    scoutReport(e,r,NORMAL_DIALOG_YESNO);
    if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT || !gpAdvManager)
        return false;
    // The fight command splits the monsters like those that wait on the map.
    int won=gpAdvManager->CombatMonsterEvent(h,TCreatureType(unit),&n,gpGame->get_cell(p),p,
        eCreatureNone,0,0,eCreatureNone,0,0);
    if (won==COMBAT_WINNER_LEFT && h->playerOwner==giCurPlayer) {
        e.part=PartPrize;
        if (emit(e,r) && r.prize) {
            NormalDialog(r.victory,NORMAL_DIALOG_DEFAULT,-1,-1,RES_PRIMARY_SKILL_ATTACK+r.prize-1,1,-1,0,-1,0,-1,0);
            h->AdjustPrimarySkill(r.prize-1,1);
        }
        // 3863, 3752 and 3807 have no other visible change between them.
        refreshMapLocators();
    }
    return h->playerOwner!=owner;
}

static void scoutFind(hero* h, const ScoutStep& e, ScoutStepResult& r)
{
    if (r.event==StepTreasure) {
        // A draw consumes a place in the map's artifact pool.
        if (h->get_number_in_backpack(true)>=HERO_BACKPACK_CAPACITY)
            return;
        int id=randomArtifact(1<<r.quality);
        if (unsigned(id)>=kNumArtifacts || !h->add_to_backpack(type_artifact(TArtifact(id))))
            return;
        r.item=id;
        scoutReport(e,r,NORMAL_DIALOG_DEFAULT);
        return;
    }
    if (r.event==StepStudy) {
        int pool[kNumSpells],n=0;
        for (int i=0; i<kNumSpells; ++i)
            if (akSpellTraits[i].m_level>=1 && akSpellTraits[i].m_level<=r.maximum &&
                !gpGame->m_spellDisabledInfo[i] && !h->is_in_spellbook(SpellID(i)))
                pool[n++]=i;
        if (!n)
            return;
        int spell=pool[SRandom(1,n)-1];
        // The draw is lost on a spell beyond the hero's Wisdom.
        if (akSpellTraits[spell].m_level>min(3,int(h->SSLevel[eSecSkillWisdom]))+2)
            return;
        r.item=spell;
        scoutReport(e,r,NORMAL_DIALOG_DEFAULT);
        h->AddSpell(spell);
        return;
    }
    scoutReport(e,r,NORMAL_DIALOG_DEFAULT);
    int field=Discoveries+r.reward-1;
    setCareerValue(h->id,field,min(1000,max(0,careerValue(h->id,field))+r.quantity));
}

// Advanced Classes replaces the finds of WoG 212 with its own.
static bool careerScout(hero* h, const type_point& p, NewmapCell* tile)
{
    ScoutStep e={PartStep,gpGame->IsLocalHuman(h->playerOwner),h->Level};
    int i;
    e.hero=h->id;
    e.profession=h->hero_class;
    e.rank=skillRank(h,eSecSkillScouting);
    e.attack=h->GetPrimarySkill(0);
    e.specialty=akHeroSpecificAbilities[e.hero].m_type==eHeroAbilitySecondarySkill &&
        akHeroSpecificAbilities[e.hero].m_subject==eSecSkillScouting;
    e.mithril=mithrilEnhancements();
    e.water=tile->GroundSet==eTerrainWater;
    e.female=!h->IsMale();
    strncpy(e.name,h->name,sizeof(e.name)-1);
    for (i=0; i<kNumArtifactSlots; ++i) {
        int id=h->get_artifact(TArtifactSlot(i)).type;
        if (unsigned(id)>=kNumArtifactTypes)
            continue;
        e.worn[id]=1;
        e.lenses+=id==eArtifactSpeculum || id==eArtifactSpyglass;
    }
    e.pendant=e.worn[eArtifactPendantOfSecondSight];
    e.open=!tile->is_trigger && !tile->IsBlocked;
    for (i=0; i<7; ++i)
        e.troops[i]=h->heroArmy.numTroops[i]>0 && unitAvailable(h->heroArmy.armies[i]) ? h->heroArmy.armies[i] : -1;
    for (i=0; i<197; ++i)
        e.strays[i]=mayStray(i);
    ScoutStepResult r={0};
    r.unit=r.resource=r.picture=-1;
    if (!emit(e,r))
        return false;
    setCareerValue(h->id,ScoutLimit,r.limit);
    if (r.sight)
        gpGame->SetVisibility(p.x,p.y,p.z,h->playerOwner,r.sight,false);
    if (r.event==StepRecruit || r.event==StepPatrol)
        return scoutBand(h,e,r,h->get_location());
    if (r.event) {
        scoutFind(h,e,r);
        return false;
    }
    scoutReport(e,r,NORMAL_DIALOG_DEFAULT);
    h->mana=short(min(int(SHRT_MAX),int(h->mana)+r.mana));
    if (r.gold) {
        h->GiveResource(GOLD,r.gold);
        countCareer(h->id,ScoutingGold,r.gold);
    }
    if (r.resource==7)
        store(Mithril,h->playerOwner,read(Mithril,h->playerOwner)+r.quantity);
    else if (r.resource>=0)
        h->GiveResource(EGameResource(r.resource),r.quantity);
    if (r.morale && h->moraleBonus<SCHAR_MAX)
        ++h->moraleBonus;
    if (r.luck && h->luckBonus<SCHAR_MAX)
        ++h->luckBonus;
    if (r.radius)
        gpGame->SetVisibility(h->mapX,h->mapY,h->mapZ,h->playerOwner,r.radius,false);
    h->currMobility+=r.movement;
    if (r.experience && h->experience<=INT_MAX-r.experience)
        h->GiveExperience(r.experience,1,false);
    // 3807. GiveResource already redraws the bar. Update the gauges and
    // the selected hero before the animation of the step resumes.
    if (e.human && (r.mana || r.morale || r.luck || r.movement || r.experience))
        refreshMapLocators();
    return false;
}

// The finds of Advanced Classes. The ground and the objects of the square ahead
// count, while the hero stands and fights on the one behind.
bool scoutStep(hero* h, const type_point& p)
{
    if (!handles(onScoutStep) || !advancedClasses() || !h || h->playerOwner<0 ||
        h->playerOwner!=giCurPlayer || unsigned(h->id)>=kNumHeroes)
        return false;
    return p.is_valid() && careerScout(h,p,gpGame->get_cell(p));
}

// A battle against a band that is not on the map. Returns the winner.
int fightBand(hero* h,int unit,int count)
{
    type_point p=h->get_location();
    return gpAdvManager->CombatMonsterEvent(h,TCreatureType(unit),&count,gpGame->get_cell(p),p,
                                            eCreatureNone,0,0,eCreatureNone,0,0);
}

// The order of "find" in the events ScoutLand and ScoutBand.
enum EFind { FindNone, FindMana, FindResource, FindRecruits, FindMorale, FindLuck, FindExperience,
             FindMovement, FindSight, FindPatrol, FindCamp };

static int stray()
{
    Stray e={(gpGame->get_current_turn()-1)/7+1};
    for (int i=0; i<kNumCreatureAndSiegeWeaponTypes && i<197; ++i) {
        const TCreatureTypeTraits& t=akCreatureTypeTraits[i];
        e.tier[i]=t.level;
        e.high[i]=max(0,int(t.wanderingHigh));
        e.fight[i]=max(0,int(t.baseFightValue));
    }
    StrayResult r={-1};
    return emit(e,r) ? r.unit : -1;
}

static void scoutNote(const char* text,int rank,int kind,int number,bool human)
{
    if (!human)
        return;
    std::vector<type_dialog_resource> pictures;
    addPicture(pictures,RES_SECONDARY_SKILL,eSecSkillScouting*3+2+rank);
    if (kind>=0)
        addPicture(pictures,kind,number);
    askPictures(text,pictures,NORMAL_DIALOG_DEFAULT,NULL);
}

// Finds 5, 11 and 12: a band that joins or fights. Returns true when the hero is gone.
static bool meetBand(hero* h,const ScoutLand& scene,int find)
{
    const int unit=stray();
    if (!unitAvailable(unit))
        return false;
    const TCreatureTypeTraits& t=akCreatureTypeTraits[unit];
    ScoutBand e={find};
    e.count=max(0,int(find==FindRecruits ? t.growthRate : find==FindPatrol ? t.wanderingLow : t.wanderingHigh));
    memcpy(e.hero,scene.hero,sizeof(e.hero));
    e.female=scene.female;
    strncpy(e.singular,t.m_name,sizeof(e.singular)-1);
    strncpy(e.plural,t.m_plural_name,sizeof(e.plural)-1);
    ScoutBandResult r={{0}};
    if (!emit(e,r))
        return false;
    if (find==FindRecruits) {
        if (r.notice[0])
            scoutNote(r.notice,scene.rank,RES_MONSTER,unit,scene.human);
        if (e.count<1)
            return false;
        if (scene.human) {
            do_monster_join_dialog(h,TCreatureType(unit),e.count);
            refreshDialog();
        } else
            AI_join_decision(h,TCreatureType(unit),e.count);
        return false;
    }
    std::vector<type_dialog_resource> pictures;
    addPicture(pictures,RES_SECONDARY_SKILL,eSecSkillScouting*3+2+scene.rank);
    addPicture(pictures,RES_MONSTER,unit);
    if (!showPictures(r.notice,pictures,true) || e.count<1)
        return false;
    fightBand(h,unit,e.count);
    if (h->playerOwner!=scene.owner)
        return true;
    if (scene.human)
        refreshDialog();
    return false;
}

// WoG 212. The trigger runs while the hero leaves a square, so the terrain, the look
// for an entrance and the place of a find are those of the square behind.
bool scoutLand(hero* h)
{
    if (!handles(onScoutLand) || !h || h->playerOwner<0 || h->playerOwner!=giCurPlayer ||
        !h->SSLevel[eSecSkillScouting])
        return false;
    const type_point p=h->get_location();
    if (!p.is_valid())
        return false;
    const NewmapCell* tile=gpGame->get_cell(p);
    if (tile->GroundSet==eTerrainWater)
        return false;
    ScoutLand e={h->SSLevel[eSecSkillScouting]};
    e.open=!h->obscured_is_trigger() && (tile->type==HERO || (!tile->is_trigger && !tile->IsBlocked));
    e.human=gpGame->IsLocalHuman(h->playerOwner);
    e.female=!h->IsMale();
    e.level=h->Level;
    e.owner=h->playerOwner;
    strncpy(e.hero,h->name,sizeof(e.hero)-1);
    ScoutLandResult r={0};
    if (!emit(e,r))
        return false;
    switch (r.find) {
    case FindMana:
        scoutNote(r.notice,e.rank,RES_MANA,r.amount,e.human);
        h->mana=short(min(int(SHRT_MAX),int(h->mana)+r.amount));
        break;
    case FindResource:
        scoutNote(r.notice,e.rank,r.kind,r.amount,e.human);
        h->GiveResource(EGameResource(r.kind),r.amount);
        break;
    case FindMorale:
        scoutNote(r.notice,e.rank,RES_GOOD_MORALE,1,e.human);
        if (h->moraleBonus<SCHAR_MAX)
            ++h->moraleBonus;
        break;
    case FindLuck:
        scoutNote(r.notice,e.rank,RES_GOOD_LUCK,1,e.human);
        if (h->luckBonus<SCHAR_MAX)
            ++h->luckBonus;
        break;
    case FindExperience:
        scoutNote(r.notice,e.rank,RES_EXPERIENCE,r.amount,e.human);
        h->GiveExperience(r.amount,1,false);
        break;
    case FindMovement:
        scoutNote(r.notice,e.rank,-1,0,e.human);
        h->currMobility+=r.amount;
        break;
    case FindSight:
        scoutNote(r.notice,e.rank,-1,0,e.human);
        gpGame->SetVisibility(p.x,p.y,p.z,h->playerOwner,r.amount,false);
        break;
    case FindRecruits:
    case FindPatrol:
    case FindCamp:
        return meetBand(h,e,r.find);
    }
    // WoG 30:1099-1101. GiveResource already updates the resource bar.
    // SN:D redraws the hero's panel and movement bars before the next
    // movement event. It does not update the adventure map or radar.
    if (e.human && r.find!=FindNone && r.find!=FindResource && r.find!=FindSight)
        refreshDialog();
    return false;
}
}
