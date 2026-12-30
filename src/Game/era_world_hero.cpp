#include "era_machines.h"
#include "era_before_battle.h"
#include "era_rules.h"
#include "era_calendar.h"
#include "mousemgr.h"
#include "era_world_impl.h"
#include "era_sites.h"
#include "era_undressed.h"
#include "era_factions.h"
#include "era_specialty.h"
#include "advmgr.h"
#include "townmgr.h"
#include "cmbtmgr.h"
#include "creaturetype.h"
#include "herospec.h"
#include "spells.h"
#include "artifact.h"
#include "secondaryskill.h"
#include "era_career.h"
#include "era_classes.h"
#include "adventureobjecttype.h"
#include "era_creatures.h"
#include "era_fate.h"
#include "philai.h"
#include "era_hooks.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "era_magic.h"
#include "era_repairs.h"
#include "era_dialog.h"
#include "era_options.h"
#include "era_services.h"
#include "era_input.h"
#include "adventuremapwindow.h"
#include "state.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount);
void do_monster_join_dialog(hero* inHero, armyGroup& monsters, bool leaveGuards);

namespace Era {
namespace World {

// ------------------------------------------------------------------ Hero

int heroId(hero& self, Call& c) { return number(c, self.id); }
int heroName(hero& self, Call& c) { return words(c, self.name); }
int heroOwner(hero& self, Call& c) { return number(c, owner(self.playerOwner)); }
int heroLevel(hero& self, Call& c) { return number(c, self.Level); }
int heroExperience(hero& self, Call& c) { return number(c, self.experience); }
int heroProfession(hero& self, Call& c) { return number(c, self.hero_class); }
int heroMana(hero& self, Call& c) { return number(c, self.mana); }
int heroMaxMana(hero& self, Call& c) { return number(c, spellLimit(&self)); }

int heroNightMana(hero& self, Call& c)
{
    return number(c, self.IsWieldingArtifact(eArtifactWizardsWell) ? nightMana(self, self.GetMaxMana()) : self.GetMysticismBonus());
}

int heroMovement(hero& self, Call& c) { return number(c, self.currMobility); }

int heroManaSet(hero& self, Call& c)
{
    if (c.args[0] < 0 || c.args[0] > SHRT_MAX)
        return refuse(c, "mana is 0 to 32767");
    self.mana = short(c.args[0]);
    return Done;
}

int heroMoraleBonus(hero& self, Call& c) { return number(c, self.moraleBonus); }
int heroMoraleBonusSet(hero& self, Call& c)
{
    if (c.args[0] < SCHAR_MIN || c.args[0] > SCHAR_MAX)
        return refuse(c, "a morale bonus is -128 to 127");
    self.moraleBonus = c.args[0];
    return Done;
}

int heroLuck(hero& self, Call& c) { return number(c, self.GetLuck(NULL, false, false)); }
int heroLuckBonus(hero& self, Call& c) { return number(c, self.luckBonus); }
int heroLuckBonusSet(hero& self, Call& c)
{
    if (c.args[0] < SCHAR_MIN || c.args[0] > SCHAR_MAX)
        return refuse(c, "a luck bonus is -128 to 127");
    self.luckBonus = c.args[0];
    return Done;
}

int heroMovementSet(hero& self, Call& c)
{
    if (c.args[0] < 0)
        return refuse(c, "movement cannot be negative");
    self.currMobility = c.args[0];
    return Done;
}

int heroPrimary(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills)
        return fault(c, "unknown primary skill");
    return number(c, self.GetPrimarySkill(c.args[0]));
}

int heroSkill(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSecSkills)
        return fault(c, "unknown secondary skill");
    return number(c, self.SSLevel[c.args[0]]);
}

// A skill above Expert exists only with a rule for it, see era_career.h.
int heroRank(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSecSkills)
        return fault(c, "unknown secondary skill");
    return number(c, skillRank(&self, c.args[0]));
}

int heroRanks(hero& self, Call& c)
{
    for (int i = 0; i < kNumSecSkills; ++i)
        append(c, skillRank(&self, i));
    return Done;
}

static int statRoom(const hero& self, int stat)
{
    return min(255, max(0, primaryLimit() - self.GetStoredPrimarySkill(stat)));
}

int heroPrimaryRoom(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills)
        return fault(c, "unknown primary skill");
    return number(c, statRoom(self, c.args[0]));
}

int heroBase(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills)
        return fault(c, "unknown primary skill");
    return number(c, innateSkill(&self, c.args[0]));
}

// The skill includes the worn artifacts. They stay on.
int heroSetPrimary(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills || c.args[1] < 0 || c.args[1] > SCHAR_MAX)
        return fault(c, "a primary skill is 0 to 127");
    self.SetPrimarySkill(c.args[0], c.args[1]);
    return Done;
}

int heroImprove(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills)
        return fault(c, "unknown primary skill");
    if (c.args[1] > statRoom(self, c.args[0]) || c.args[1] < -self.GetStoredPrimarySkill(c.args[0]))
        return refuse(c, "the skill cannot go that far");
    self.AdjustPrimarySkill(c.args[0], c.args[1]);
    return Done;
}

int heroAdjust(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills || c.args[1] < -100 || c.args[1] > 100)
        return fault(c, "a primary skill is 0 to 3, and the amount -100 to 100");
    self.AdjustPrimarySkill(c.args[0], c.args[1]);
    return Done;
}

int heroEquipped(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumArtifactTypes)
        return fault(c, "unknown artifact");
    int copies = 0;
    for (int i = 0; i < kNumArtifactSlots; ++i)
        copies += self.get_artifact(TArtifactSlot(i)).type == c.args[0];
    return number(c, copies);
}

int heroPacked(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumArtifactTypes)
        return fault(c, "unknown artifact");
    int copies = 0;
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        copies += self.get_backpack(i).type == c.args[0];
    return number(c, copies);
}

int heroHasten(hero& self, Call& c)
{
    if (c.args[0] <= 0 || c.args[0] > 10000 || c.args[1] <= 0)
        return fault(c, "1 to 10000 points for a number of days");
    return startBanner(&self, c.args[0], c.args[1]) ? Done : refuse(c, "too many effects are at work");
}

int heroHaste(hero& self, Call& c) { return number(c, fateValue(&self, Hastened)); }

int heroBook(hero& self, Call& c) { return number(c, self.IsWieldingArtifact(eArtifactSpellbook)); }

int heroBookSet(hero& self, Call& c)
{
    if ((c.args[0] != 0) == self.IsWieldingArtifact(eArtifactSpellbook))
        return Done;
    if (!c.args[0])
        return self.remove_artifact(eArtifactSpellbook) ? Done : refuse(c, "the book is part of something else");
    return self.equip_artifact(type_artifact(eArtifactSpellbook), eArtifactSlotSpellbook) ? Done
                                                                                        : refuse(c, "no room for a book");
}

int heroForget(hero& self, Call& c)
{
    if (!heroSpell(c.args[0]))
        return fault(c, "unknown spell");
    if (!self.is_in_spellbook(SpellID(c.args[0])))
        return refuse(c, "the hero does not know this spell");
    self.ForgetSpell(SpellID(c.args[0]));
    return Done;
}

int heroDailyMovement(hero& self, Call& c) { return number(c, self.maxMobility); }
int heroCursedGround(hero& self, Call& c) { return number(c, self.get_special_terrain() == CURSED_GROUND); }

int heroCanCast(hero& self, Call& c)
{
    return heroSpell(c.args[0]) ? number(c, self.SpellIsAvailable(c.args[0])) : fault(c, "unknown spell");
}

int heroMastery(hero& self, Call& c)
{
    if (!heroSpell(c.args[0]))
        return fault(c, "unknown spell");
    return number(c, max(int(eMasteryNone), int(self.get_spell_level(SpellID(c.args[0])))));
}

int heroSpellCost(hero& self, Call& c)
{
    if (!heroSpell(c.args[0]))
        return fault(c, "unknown spell");
    int points = self.GetManaCost(SpellID(c.args[0]), NULL, self.get_location_special_terrain());
    if (points && !pricesListed(self))
        points = spellPrice(self, c.args[0], points);
    return number(c, spellCost(self, c.args[0], points));
}

int heroSummons(hero& self, Call& c)
{
    const int id = c.args[0];
    if (id < eSpellSummonFireElemental || id > eSpellSummonAirElemental)
        return fault(c, "this spell summons nothing");
    int unit = get_elemental_type(SpellID(id));
    const int count = elemental(&self, id, self.GetPrimarySkill(ePriSkillPower), self.get_spell_level(SpellID(id)), unit);
    if (unitAvailable(unit) && count > 0) {
        append(c, unit);
        append(c, count);
    }
    return Done;
}

int heroKnows(hero& self, Call& c)
{
    if (!heroSpell(c.args[0]))
        return fault(c, "unknown spell");
    return number(c, self.is_in_spellbook(SpellID(c.args[0])));
}

int heroLend(hero& self, Call& c)
{
    const TSpellTraits* spell = heroSpell(c.args[0]);
    if (!spell || !(spell->m_flags & SPELL_FLAG_COMBAT))
        return fault(c, "expected a battle spell");
    return lendSpell(self, SpellID(c.args[0])) ? Done : refuse(c, "no battle of this hero is about to begin");
}
// The hero who is on the move is lifted off the map until the next stop.
static bool present(const hero& who)
{
    return who.is_on_map() || (gpAdvManager->bCurHeroMobile && &who == gpGame->GetCurrHero());
}

// The spell leaves the points alone. It can open a battle, move the hero or
// end the map.
int heroCast(hero& self, Call& c)
{
    const int spell = c.args[0], owner = self.playerOwner, mana = self.mana;
    if (unsigned(spell) >= kNumAdventureSpells)
        return fault(c, "expected a spell of the adventure map");
    if (unsigned(owner) >= kNumPlayers || !present(self))
        return refuse(c, "the hero is not on the map");
    if (gpGame->IsHuman(owner)) {
        if (!watching() || !gpAdvManager || gpGame->GetCurrHero() != &self)
            return refuse(c, "nobody can aim the spell");
        settle();
        gpAdvManager->CastSpell(SpellID(spell));
    } else {
        const TSkillMastery level = self.get_spell_level(SpellID(spell), self.get_location_special_terrain());
        if (spell == eSpellFlight && !(self.flags & hero::HERO_FLAG_IN_BOAT))
            self.Fly(level);
        else if (spell == eSpellWaterWalk && !self.CanWalkOnWater(false))
            self.WalkOnWater(level);
        else
            return refuse(c, "the computer can only fly or walk on water");
    }
    if (self.playerOwner == owner)
        self.mana = short(mana);
    return Done;
}

int heroTeach(hero& self, Call& c)
{
    if (!heroSpell(c.args[0]))
        return fault(c, "unknown spell");
    if (self.is_in_spellbook(SpellID(c.args[0])))
        return refuse(c, "the hero knows this spell");
    self.AddSpell(c.args[0]);
    return Done;
}

int heroExperienceRoom(hero& self, Call& c) { return number(c, experienceRoom(self)); }

int heroBlessed(hero& self, Call& c)
{
    static const struct { int object; unsigned flags; } marks[] = {
        { MAGIC_WELL, hero::HERO_FLAG_VISITED_MAGIC_WELL },
        { STABLES, hero::HERO_FLAG_VISITED_STABLES },
        { BUOY, hero::HERO_FLAG_VISITED_BUOY },
        { CLOVER_FIELD, hero::HERO_FLAG_VISITED_CLOVER_FIELD },
        { CLOVER_FIELD_2, hero::HERO_FLAG_VISITED_CLOVER_FIELD },
        { IDOL_OF_FORTUNE, hero::HERO_FLAG_IDOL_LUCK | hero::HERO_FLAG_IDOL_MORALE },
        { FOUNTAIN_OF_FORTUNE, hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1 | hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1 |
                    hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2 | hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3 },
        { WATERING_HOLE, hero::HERO_FLAG_VISITED_WATERING_HOLE },
        { OASIS, hero::HERO_FLAG_VISITED_OASIS },
        { TEMPLE, hero::HERO_FLAG_VISITED_TEMPLE },
        { FAERIE_RING, hero::HERO_FLAG_VISITED_FAERIE_RING },
        { FOUNTAIN_OF_YOUTH, hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH },
        { MERMAID, hero::HERO_FLAG_VISITED_MERMAID },
        { RALLY_FLAG, hero::HERO_FLAG_VISITED_RALLY_FLAG },
        { SIREN, hero::HERO_FLAG_VISITED_SIRENS },
        { WARRIOR_TOMB, hero::HERO_FLAG_VISITED_WARRIOR_TOMB }
    };
    for (unsigned i = 0; i < sizeof(marks) / sizeof(marks[0]); ++i)
        if (marks[i].object == c.args[0])
            return number(c, (self.flags & marks[i].flags) != 0);
    return fault(c, "a visit to this kind of object leaves no mark on the hero");
}


int heroDistance(hero& self, Call& c)
{
    const int cost = c.args[0] < 0 ? NoWay : distanceTo(self, squarePoint(c.args[0]));
    return cost < 0 ? refuse(c, "no way leads there") : number(c, cost);
}

int heroShow(hero& self, Call& c)
{
    return watching() && showGeneral(&self) ? Done : refuse(c, "the hero cannot be shown");
}

// The panels that the engine has about a hero.
int heroOpen(hero& self, Call& c)
{
    if (!watching())
        return refuse(c, "nobody is watching");
    if (!strcmp(c.text, "screen")) {
        if (gpMouseManager)
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        viewHero(&self);
        return Done;
    }
    return fault(c, "unknown page");
}

int heroSelect(hero& self, Call& c)
{
    if (!watching() || self.playerOwner != giCurPlayer || !gpAdvManager || !gpAdvManager->advWindow)
        return refuse(c, "the hero serves somebody else");
    gpAdvManager->SetHeroContext(THeroID(self.id), BETWEEN_HERO_MOVES, false, true);
    return Done;
}

int heroDismiss(hero& self, Call& c)
{
    if (unsigned(self.playerOwner) >= kNumPlayers || !gpAdvManager ||
        (&self == gpGame->GetCurrHero() && gpGame->IsHuman(giCurPlayer)))
        return refuse(c, "the hero serves nobody or is selected");
    self.Deallocate(true, false);
    if (watching() && gpAdvManager->advWindow) {
        gpAdvManager->Reseed(0, 0);
        gpAdvManager->UpdateRadar(true, true, false, false, false);
        gpAdvManager->advWindow->UpdateHeroLocators(KEEP_LOCATOR_TOP, true, true);
        gpAdvManager->RedrawAdvScreen(true, true);
    }
    return Done;
}

int heroPatrol(hero& self, Call& c)
{
    if (c.args[0] < CatalogPatrolAnywhere || c.args[0] > SCHAR_MAX)
        return fault(c, "a patrol has a radius of 0 to 127, or -1");
    if (c.args[0] >= 0) {
        self.patrolX = self.mapX;
        self.patrolY = self.mapY;
    }
    self.patrolRadius = char(c.args[0]);
    return Done;
}

int heroTrains(hero& self, Call& c) { return number(c, servicesOffered(&self)); }

int heroSkillOrder(hero& self, Call& c)
{
    const std::vector<int> skills = skillsInOrder(self);
    for (unsigned i = 0; i < skills.size(); ++i)
        append(c, skills[i]);
    return Done;
}

int heroArrangeSkills(hero& self, Call& c)
{
    if (!arrangeSkills(self, c.list, c.listc))
        return fault(c, "an order names every skill of skillOrder once");
    refreshDialog();
    return Done;
}

int heroShowSkill(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSecSkills)
        return fault(c, "unknown secondary skill");
    if (!showSkill(self, c.args[0]))
        return refuse(c, "the hero has no joined skill of this number");
    refreshDialog();
    return Done;
}

int heroRename(hero& self, Call& c)
{
    if (!validName(c.text, sizeof(self.name) - 1))
        return refuse(c, "a hero's name has 1 to 12 characters without %");
    strcpy(self.name, c.text);
    refreshDialog();
    return Done;
}

int heroRow(hero& self, Call& c)
{
    return number(c, findPlayer(self.playerOwner) ? locatorRow(findPlayer(self.playerOwner), false, self.id) + 1 : CatalogRowNone);
}

int heroRowSet(hero& self, Call& c)
{
    return moveLocator(self.playerOwner, false, self.id, c.args[0]) ? Done : refuse(c, "the hero is not in this list");
}

int heroFemale(hero& self, Call& c) { return number(c, self.get_sex() != eSexMale); }

int heroPortrait(hero& self, Call& c)
{
    return words(c, unsigned(self.portrait) < kNumHeroPortraits ? akHeroTraits[self.portrait].m_large_portrait_name : "");
}

int heroPortray(hero& self, Call& c)
{
    return portray(self.id, c.text, c.more) ? Done : refuse(c, "a picture is missing or no .pcx file");
}

int heroAddExperience(hero& self, Call& c)
{
    if (c.args[0] < 0)
        return fault(c, "experience cannot be taken away");
    if (self.experience > INT_MAX - c.args[0])
        return refuse(c, "the hero has too much experience");
    self.GiveExperience(c.args[0], CHECK_LEVEL_NOW, c.args[1] != 0);
    return Done;
}

int heroSailing(hero& self, Call& c) { return number(c, (self.flags & hero::HERO_FLAG_IN_BOAT) != 0); }

int heroTownPortal(hero& self, Call& c)
{
    if (!gpAdvManager || gpGame->GetCurrHeroId() != self.id || self.playerOwner != giCurPlayer)
        return refuse(c, "only the hero on the move can travel");
    if (!findTown(c.args[0]) && !watching())
        return refuse(c, "nobody can choose a town");
    if (watching())
        setMapWait(false);
    return gpAdvManager->TownGate(eMasteryExpert, true, c.args[0]) == advManager::GateArrived
        ? Done : refuse(c, "the hero did not travel");
}

int heroDetach(hero& self, Call& c)
{
    if (c.listc % 2 || c.listc > 2 * armyGroup::ARMY_GROUP_SLOT_COUNT)
        return fault(c, "expected up to seven pairs of a creature and a number");
    if (!gpGame->IsLocalHuman(self.playerOwner) || !facing())
        return refuse(c, "nobody can answer");
    armyGroup away;
    int slot;
    for (slot = 0; 2 * slot < c.listc; ++slot) {
        if (!unitAvailable(c.list[2 * slot]) || c.list[2 * slot + 1] <= 0)
            return fault(c, "expected creatures of this game");
        away.armies[slot] = TCreatureType(c.list[2 * slot]);
        away.numTroops[slot] = c.list[2 * slot + 1];
    }
    do_monster_join_dialog(&self, away, true);
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
        if (away.armies[slot] != eCreatureNone && away.numTroops[slot] > 0) {
            append(c, away.armies[slot]);
            append(c, away.numTroops[slot]);
        }
    return Done;
}

int heroWinOver(hero& self, Call& c)
{
    armyGroup* from = findArmy(c.args[0]);
    if (!from || from == &self.heroArmy || c.listc != armyGroup::ARMY_GROUP_SLOT_COUNT)
        return fault(c, "another army and a count for each of its seven places");
    bool any = false, stay = false;
    for (int i = 0; i < c.listc; ++i) {
        const int there = from->armies[i] == eCreatureNone ? 0 : max(0, int(from->numTroops[i]));
        if (c.list[i] < 0 || c.list[i] > there)
            return fault(c, "a count is larger than the troop");
        any = any || c.list[i];
        stay = stay || c.list[i] < there;
    }
    if (!any || !stay || unsigned(self.playerOwner) >= kNumPlayers)
        return refuse(c, "somebody has to come and somebody to stay");
    if (gpGame->IsLocalHuman(self.playerOwner) && !watching())
        return refuse(c, "nobody is watching");
    return winOver(self, *from, c.list, c.text) ? Done : refuse(c, "the army has no room");
}

int heroOfferTroops(hero& self, Call& c)
{
    const int unit = c.args[0], count = c.args[1];
    if (!unitAvailable(unit) || count <= 0)
        return fault(c, "an offer needs a creature of this game and a positive count");
    if (unsigned(self.playerOwner) >= kNumPlayers)
        return refuse(c, "the hero serves nobody");
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (self.heroArmy.armies[i] == unit && self.heroArmy.numTroops[i] > INT_MAX - count)
            return refuse(c, "the troop would be too large");
    if (!gpGame->IsLocalHuman(self.playerOwner)) {
        AI_join_decision(&self, TCreatureType(unit), short(min(count, int(SHRT_MAX))));
        return Done;
    }
    if (!facing())
        return refuse(c, "nobody can answer");
    do_monster_join_dialog(&self, TCreatureType(unit), count);
    return Done;
}

int heroUnused(hero& self, Call& c) { return number(c, unplacedExtensionHero(self.id)); }
int heroRecruitable(hero& self, Call& c) { return number(c, findPlayer(c.args[0]) && canRecruit(self.id, c.args[0])); }

int heroIdle(hero& self, Call& c) { return number(c, idleHero(self.id)); }

int heroEnlist(hero& self, Call& c)
{
    if (!findPlayer(c.args[0]) || !findSquare(c.args[1]))
        return fault(c, "enlisting needs a player and a square of the map");
    if (!enlistHero(self, c.args[0], squarePoint(c.args[1])))
        return refuse(c, "the hero is not free, the land is not clear or the player has no room");
    changedMap();
    return Done;
}

int heroRest(hero& self, Call&)
{
    self.maxMobility = self.currMobility = self.GetMobility();
    return Done;
}

int heroRenew(hero& self, Call& c)
{
    return renewHero(self) ? Done : refuse(c, "the hero serves somebody");
}

int heroSpecialize(hero& self, Call& c)
{
    return specialize(self.id, c.args[0], c.args[1], c.args[2], c.args[3]) ? Done
        : refuse(c, "this game lacks the specialty");
}

int heroOffer(hero& self, Call& c)
{
    return findPlayer(c.args[0]) && offerHero(self.id, c.args[0]) ? Done : refuse(c, "the map has a use for this hero");
}

int heroDecisive(hero& self, Call& c)
{
    const LossConditionStruct& loss = gpGame->sMapHeader.m_lossCondition;
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    return number(c, (loss.Type == eLCLoseHero && loss.HeroID == self.id) ||
                     (win.Type == eVCDefeatHero && win.HeroID == self.id));
}

int heroGuest(hero&, Call& c) { return number(c, c.id >= kNumHeroes); }
int heroStandsFor(hero&, Call& c) { return number(c, heroHandle(Encounter::represented(c.id - kNumHeroes))); }

int heroAppoint(hero& self, Call& c)
{
    const hero* likeness = findHero(c.args[1]);
    if (!likeness || unsigned(c.args[2]) >= kNumHeroClasses || c.args[3] < 1 || c.args[3] > HighestLevel)
        return fault(c, "expected a hero for the portrait, a class and a level of 1 to 74");
    if (!validName(c.text, sizeof(self.name) - 1))
        return refuse(c, "a hero's name has 1 to 12 characters without %");
    const hero* deputy = Encounter::appoint(self, *likeness, c.text, c.args[2], c.args[3], c.args[4] != 0);
    return deputy ? number(c, heroHandle(deputy)) : refuse(c, "no fight of this hero with the own army is about to begin");
}
int heroCaptive(hero& self, Call& c) { return number(c, gpGame->heroAllocInfo[self.id] == hero::HERO_AVAILABILITY_PRISON); }
int heroAvailable(hero& self, Call& c) { return number(c, gpGame->heroAllocInfo[self.id] == hero::HERO_AVAILABILITY_FREE); }
int heroAuthored(hero& self, Call& c) { return number(c, gpGame->heroExtraPool[self.id].bCustomSecondarySkills); }
// The row of the hero's number. Before the heroes of a map are read, the
// heroes themselves do not know theirs.
static const THeroSpecificAbility& ownSpecialty(const hero& self, const Call& c)
{
    return akHeroSpecificAbilities[c.id < kNumHeroes ? c.id : int(self.id)];
}

int heroSpecialty(hero& self, Call& c) { return number(c, ownSpecialty(self, c).m_type); }
int heroSpecialtyTitle(hero& self, Call& c) { return words(c, ownSpecialty(self, c).m_mediumText); }
int heroSpecialtyText(hero& self, Call& c) { return words(c, ownSpecialty(self, c).m_longText); }
int heroArmy(hero& self, Call& c) { return number(c, armyOf(HeldByHero, c.id)); }

// The upgrade of a pair of creatures stands for both.
int heroSpecialtySubject(hero& self, Call& c)
{
    const THeroSpecificAbility& own = ownSpecialty(self, c);
    return number(c, own.m_type == eHeroAbilityCreatureUpgrade ? int(own.m_upgradeResult) : int(own.m_subject));
}

// A guest bears the number of a hero of the map, whose saved ranks and orders
// are not the guest's. The screens show as many skills as they have room for.
static bool guestSkill(hero& self, int id, int rank)
{
    if (rank > eMasteryExpert)
        return false;
    const int place = self.SSOrder[id];
    if (rank && !self.SSLevel[id] && self.numSSs < maxSkills())
        self.SSOrder[id] = (unsigned char)++self.numSSs;
    else if (!rank && place) {
        for (int i = 0; i < kNumSecSkills; ++i)
            if (self.SSOrder[i] > place)
                --self.SSOrder[i];
        self.SSOrder[id] = 0;
        --self.numSSs;
    }
    self.SSLevel[id] = (signed char)rank;
    return true;
}

int heroSetSkill(hero& self, Call& c)
{
    const int id = c.args[0], rank = c.args[1];
    if (unsigned(id) >= kNumSecSkills || rank < 0 || rank > skillRanks())
        return fault(c, "unknown secondary skill or rank");
    if (c.id >= kNumHeroes)
        return guestSkill(self, id, rank) ? Done : refuse(c, "a guest has no rank above Expert");
    if (rank && !self.SSLevel[id] && self.numSSs >= maxSkills() && !c.args[2])
        return refuse(c, "the hero has no place for another skill");
    const int before = self.SSLevel[id];
    setRank(&self, id, rank);
    if (id == eSecSkillScouting && self.SSLevel[id] > before)
        lookAround(&self);
    return Done;
}

// The numbers of the machines in era_machines.cpp.

static int machineSlot(int creature)
{
    return creature == eCreatureBallista ? BallistaMachine : creature == eCreatureAmmoCart ? CartMachine
        : creature == eCreatureFirstAidTent ? TentMachine : NoMachine;
}

int heroMachines(hero& self, Call& c)
{
    const int slot = machineSlot(c.args[0]);
    return slot < 0 ? fault(c, "not a war machine that heroes own") : number(c, machineAmount(&self, slot));
}

int heroSetMachines(hero& self, Call& c)
{
    const int slot = machineSlot(c.args[0]);
    if (slot < 0 || c.args[1] < 0)
        return fault(c, "setting machines needs a Ballista, Ammo Cart or First Aid Tent and a count");
    if (c.args[1] > setting(World::SettingMachines))
        return refuse(c, "more than a hero may own");
    return setMachines(&self, slot, c.args[1]) ? Done : refuse(c, "the hero has no place for them");
}

int heroRawPrimary(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills)
        return fault(c, "unknown primary skill");
    return number(c, self.GetStoredPrimarySkill(c.args[0]));
}

int heroWears(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumArtifactTypes)
        return fault(c, "unknown artifact");
    return number(c, self.IsWieldingArtifact(TArtifact(c.args[0])));
}

int heroCanWear(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumArtifactTypes)
        return fault(c, "unknown artifact");
    for (int slot = 0; slot < kNumArtifactSlots; ++slot)
        if (self.can_equip_artifact(TArtifact(c.args[0]), TArtifactSlot(slot)))
            return number(c, true);
    return number(c, false);
}

int heroGiveScroll(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSpells)
        return fault(c, "unknown spell");
    return self.GiveArtifact(type_artifact(SpellID(c.args[0])), false, false) ? Done : refuse(c, "the pack is full");
}

int heroTitle(hero& self, Call& c) { return words(c, self.get_class_name()); }

int heroMayLearn(hero& self, Call& c)
{
    return unsigned(c.args[0]) < kNumSecSkills ? number(c, mayLearn(self, c.args[0])) : fault(c, "unknown secondary skill");
}

int heroBareSkills(hero& self, Call& c)
{
    const Undressed bare(&self);
    for (int i = 0; i < kNumSecSkills; ++i)
        append(c, min(int(eMasteryExpert), int(self.SSLevel[i])));
    return Done;
}

int heroRetrain(hero& self, Call& c)
{
    const int from = c.args[0], into = c.args[1];
    if (unsigned(from) >= kNumSecSkills || unsigned(into) >= kNumSecSkills)
        return fault(c, "unknown secondary skill");
    const Undressed bare(&self);
    const int rank = min(int(eMasteryExpert), int(self.SSLevel[from]));
    const bool joined = joinedSkill(from);
    if (!rank || self.SSLevel[into] || from == into || (joined && joinedSkill(into)))
        return refuse(c, "the hero has to know the one skill and lack the other");
    for (int i = 0; i < kNumSecSkills; ++i)
        if (i == from || (joined && joinedSkill(i)))
            setSkill(&self, i, eMasteryNone);
    setSkill(&self, into, rank);
    return Done;
}

int heroNecromancy(hero& self, Call& c) { return number(c, int(self.GetNecromancyFactor(false) * 100.0f)); }
int heroFreeSkills(hero& self, Call& c) { return number(c, max(0, maxSkills() - learnedSkills(&self))); }
int heroLevelStep(hero& self, Call& c) { return number(c, self.GetExperienceIncrement()); }
int heroExperienceFrom(hero& self, Call& c)
{
    return c.args[0] < 0 ? fault(c, "a lesson takes nothing away") :
        number(c, int(self.GetExperienceBonusFactor() * c.args[0]));
}

int heroSpellWorth(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSpells)
        return fault(c, "unknown spell");
    return number(c, max(0, int(AI_get_spell_value(&self, SpellID(c.args[0])))));
}

int heroExperienceWorth(hero& self, Call& c) { return number(c, inTenThousands(self.turnExperienceToRVRatio)); }

int heroPackRoom(hero& self, Call& c)
{
    return number(c, max(0, HERO_BACKPACK_CAPACITY - self.get_number_in_backpack(true)));
}

int heroStow(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumArtifactTypes || c.args[0] == eArtifactSpellScroll)
        return fault(c, "unknown artifact");
    return self.add_to_backpack(type_artifact(TArtifact(c.args[0]))) ? Done : refuse(c, "the pack is full");
}

int heroEquip(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumArtifactTypes || c.args[0] == eArtifactSpellScroll)
        return fault(c, "unknown artifact");
    return self.GiveArtifact(type_artifact(TArtifact(c.args[0])), c.args[1] != 0, false) ? Done : refuse(c, "the pack is full");
}

int heroForgetVisits(hero& self, Call& c)
{
    self.TrainingGroundFlags = self.DefenseTowerFlags = self.GardenOfRevelationFlags = 0;
    self.MercCampFlags = self.PowerSchoolFlags = self.TreeOfKnowledgeFlags = 0;
    self.LibraryFlags = self.ArenaFlags = self.MagicSchoolFlags = self.WarSchoolFlags = 0;
    return Done;
}

int heroSight(hero& self, Call& c) { return number(c, self.GetVisibility()); }

int heroSees(hero& self, Call& c)
{
    if (!findObject(c.args[0]))
        return fault(c, "expected an object");
    const type_point at = squarePoint(c.args[0]);
    const int range = self.GetVisibility();
    return number(c, at.z == self.mapZ && at.DistanceSquared(self.get_location()) <= range * range);
}

int heroIdentifies(hero& self, Call& c)
{
    if (!findObject(c.args[0]))
        return fault(c, "expected an object");
    return number(c, self.get_identify_level() > eMasteryInvalid && self.IsInIdentifyRange(squarePoint(c.args[0])));
}

int heroBargain(hero& self, Call& c) { return number(c, discount(&self)); }

int heroAfflicted(hero& self, Call& c)
{
    if (c.args[0] <= 0 || c.args[0] >= FateKinds)
        return fault(c, "unknown blessing or curse");
    return number(c, fated(&self, c.args[0]));
}

int heroLastStep(hero& self, Call& c)
{
    return number(c, max(0, read(StepStart, self.id) - max(0, int(self.currMobility))));
}

int heroDisguise(hero& self, Call& c)
{
    return number(c, unsigned(self.disguiseLevel) <= eMasteryExpert ? int(self.disguiseLevel) : eMasteryInvalid);
}

int heroDisguiseSet(hero& self, Call& c)
{
    if (c.args[0] < eMasteryInvalid || c.args[0] > eMasteryExpert)
        return fault(c, "a rank of Disguise is 0 to 3, or -1 without it");
    self.disguiseLevel = c.args[0] < 0 ? eMasteryInvalid : TSkillMastery(c.args[0]);
    return Done;
}

int heroConcealed(hero& self, Call& c) { return number(c, concealedDays(self)); }

int heroConceal(hero& self, Call& c)
{
    if (c.args[0] < 0 || c.args[0] > 10000)
        return fault(c, "a number of days from 0 to 10000");
    conceal(self, c.args[0]);
    return Done;
}

int heroAfflict(hero& self, Call& c)
{
    if (c.args[0] <= 0 || c.args[0] >= FateKinds || c.args[2] <= 0)
        return fault(c, "unknown blessing or curse, or no days");
    const bool laid = c.args[3] ? addFate(&self, c.args[0], c.args[1], c.args[2])
                                : setFate(&self, c.args[0], c.args[1], c.args[2]);
    return laid ? Done : refuse(c, "nothing is left to seal");
}

int heroX(hero& self, Call& c) { return number(c, self.mapX); }
int heroY(hero& self, Call& c) { return number(c, self.mapY); }
int heroZ(hero& self, Call& c) { return number(c, self.mapZ); }
int heroSquare(hero& self, Call& c) { return handle(c, squareOf(self.mapX, self.mapY, self.mapZ)); }

int heroTeleport(hero& self, Call& c)
{
    const NewmapCell* cell = findSquare(c.args[0]);
    if (!cell)
        return fault(c, "expected a square of the map");
    if (!gpAdvManager || unsigned(self.playerOwner) >= kNumPlayers || !present(self) || cell->IsBlocked ||
        cell->type == HERO || cell->type == BOAT || (cell->GroundSet == eTerrainWater) != ((self.flags & hero::HERO_FLAG_IN_BOAT) != 0))
        return refuse(c, "the hero cannot stand there");
    // The way to the new place may have changed with the map.
    settle();
    const THeroID shown = gpGame->GetCurrHeroId();
    gpAdvManager->TeleportTo(&self, squarePoint(c.args[0]), NULL, false, true, false);
    // The game takes whom it moves for the hero of the player whose turn it is.
    if (self.playerOwner != giCurPlayer) {
        gpAdvManager->DemobilizeCurrHero(false, true);
        gpCurPlayer->currHero = eHeroNone;
        gpAdvManager->SetHeroContext(shown, BETWEEN_HERO_MOVES, false, true);
    }
    return Done;
}

int heroMeet(hero& self, Call& c)
{
    if (!findObject(c.args[0]))
        return fault(c, "expected an object");
    if (!gpAdvManager || self.playerOwner != giCurPlayer || !present(self))
        return refuse(c, "it is not the turn of this hero");
    gpAdvManager->meet(self, squarePoint(c.args[0]));
    return Done;
}

namespace {
bool s_homeFight;
struct HomeFight {
    explicit HomeFight(bool home) { s_homeFight = home; }
    ~HomeFight() { s_homeFight = false; }
};
}

// The band is split like monsters that wait on the map. The engine runs the
// whole battle, with its own hooks, before this returns.
int heroFight(hero& self, Call& c)
{
    const int player = self.playerOwner;
    if (!unitAvailable(c.args[0]) || c.args[1] <= 0)
        return fault(c, "a fight needs a creature of this map and a positive count");
    const int square = squareOf(self.mapX, self.mapY, self.mapZ);
    // Before the map is on the screen, and during another battle, nobody
    // would run this one. Behind the town screen it can run at the gate.
    town* const home = gpTownManager && gpTownManager->townWindow ? gpTownManager->currTown : NULL;
    const bool gate = home && home->occupyingHero == self.id;
    if (!gpAdvManager || (!gate && gpAdvManager->status != baseManager::STATUS_ACTIVE) ||
        unsigned(player) >= kNumPlayers || square < 0 || !self.heroArmy.HasCreatures())
        return refuse(c, "the hero cannot fight here");
    int count = c.args[1];
    const type_point at = squarePoint(square);
    int winner;
    {
        const HomeFight here(gate);
        winner = gpAdvManager->CombatMonsterEvent(&self, TCreatureType(c.args[0]), &count, gpGame->get_cell(at),
            at, eCreatureNone, 0, 0, eCreatureNone, 0, 0);
    }
    // The town screen still shows the army of a hero who is gone.
    if (gate && home->occupyingHero < 0 && gpTownManager->currTown == home) {
        gpTownManager->RebuildStrips();
        refreshTown();
    }
    return winner == COMBAT_WINNER_LEFT && self.playerOwner == player ? Done : refuse(c, "the hero did not win");
}

}

bool homeFight() { return World::s_homeFight; }
}
