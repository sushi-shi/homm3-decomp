// The cards of the help window, "ERA_HelpDialog.era": what the game's own tables say about
// a creature, an artifact, a hero, a spell, a skill or a town.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "armygrp.h"
#include "artifact.h"
#include "bitmap816.h"
#include "creature_flags.h"
#include "creaturetype.h"
#include "csprite.h"
#include "font.h"
#include "herospec.h"
#include "herotraits.h"
#include "inputmgr.h"
#include "expansion.h"
#include "modpicture.h"
#include "resourceptr.h"
#include "spelldefs.h"
#include "sskilltraits.h"
#include "text.h"
#include "textresource.h"
#include "textscroller.h"
#include "town.h"
#include "viewarmywindow.h"
#include "era.h"
#include "era_choices.h"
#include "era_none.h"
#include "era_balance.h"
#include "era_help_objects.h"
#include "era_language.h"
#include "era_panels.h"
#include "era_profile.h"

#include <map>
#include <stdio.h>
#include <string>
#include <string.h>
#include <vector>

namespace Era {
namespace {
const char Small[] = "smalfont.fnt";
const char Medium[] = "medfont.fnt";

const char* text(const char* name) { return name ? name : ""; }

bool commander(int id) { return id >= eCreatureCommanderAttacker && id < eCreatureCommanderDefender + kNumTownTypes; }

int artifactPlace(const TArtifactTraits& item)
{
    enum { Other = 15, EitherHand = 16 };
    const std::bitset<kNumArtifactSlots>& slots = item.getAllowableSlots();
    if (slots[eArtifactSlotRightHand] && slots[eArtifactSlotLeftHand])
        return EitherHand;
    return item.m_allowableSlotMask ? item.m_allowableSlotMask : Other;
}

HelpObject object(int id, const std::string& name, const char* sprite, int frame)
{
    HelpObject made;
    made.id = id;
    made.name = name;
    made.categories = 0;
    made.level = NotSet;
    made.facets[0] = made.facets[1] = HelpObject::NoOption;
    made.town = eTownNeutral;
    made.sprite = sprite;
    made.frame = frame;
    return made;
}

void listCreatures(std::vector<HelpObject>& list)
{
    enum { NoTown = 10, Machines = 11, Commanders = 12 };
    enum { Walking = 1, Flying };   // the options of the first filter
    enum { Melee = 1, Shooting };   // and of the second
    for (int id = 0; id < kNumCreatureAndSiegeWeaponTypes; ++id) {
        const TCreatureTypeTraits& kind = akCreatureTypeTraits[id];
        // Four places in the table that the game never filled.
        if (!*text(kind.m_name) || id == CatalogCreatureNotUsed1 || id == CatalogCreatureNotUsed2 ||
            id == CatalogCreatureNotUsed3 || id == CatalogCreatureNotUsed4)
            continue;
        HelpObject made = object(id, kind.m_name, "TwCrPort.def", id + CREATURE_PORTRAIT_FIRST_FRAME);
        made.town = kind.townType;
        const int category = commander(id) ? Commanders : kind.attributes & creatureSiegeWeapon ? Machines
                             : kind.townType >= 0 ? kind.townType + 1 : NoTown;
        made.categories = 1 << (category - 1);
        made.level = kind.level;
        made.facets[0] = kind.attributes & creatureFlyingArmy ? Flying : Walking;
        made.facets[1] = kind.attributes & creatureShootingArmy ? Shooting : Melee;
        list.push_back(made);
    }
}

void listArtifacts(std::vector<HelpObject>& list)
{
    enum { Treasures = 1, Minor, Major, Relics, Special };
    enum { Alone = 1, PartOfSet };   // the options of the second filter
    for (int id = 0; id < kNumArtifactTypes; ++id) {
        const TArtifactTraits& item = akArtifactTraits[id];
        // The two pictures of the hero window between the relics and WoG's artifacts.
        if (id == ARTIFACT_HIGHLIGHT_FRAME || id == ARTIFACT_LOCKED_FRAME || !*text(item.m_name) || !*text(item.m_description))
            continue;
        HelpObject made = object(id, item.m_name, "artifact.def", id);
        const int category = item.m_class == ArtifactClassTreasure ? Treasures
                             : item.m_class == ArtifactClassMinor ? Minor
                             : item.m_class == ArtifactClassMajor ? Major
                             : item.m_class == ArtifactClassRelic ? Relics : Special;
        made.categories = 1 << (category - 1);
        made.facets[0] = artifactPlace(item);
        made.facets[1] = item.m_targetCombo == NO_ARTIFACT_COMBINATION ? Alone : PartOfSet;
        list.push_back(made);
    }
}

void listHeroes(std::vector<HelpObject>& list)
{
    for (int id = 0; id < kNumHeroes; ++id) {
        const THeroTraits& who = akHeroTraits[id];
        if (!*text(who.m_name) || unsigned(who.m_class) >= kNumHeroClasses)
            continue;
        HelpObject made = object(id, who.m_name, NULL, 0);
        made.categories = 1 << akHeroClassTraits[who.m_class].m_townType;
        made.facets[0] = (who.m_class & 1) + 1;
        list.push_back(made);
    }
}

// The abilities of creatures that have no picture of their own among the spells show the
// creature that has them.
int abilityCreature(int spell)
{
    static const int creatures[] = {
        eCreatureBasilisk, eCreatureWyvernMonarch, eCreatureTreefolk, eCreatureZombieLord, eCreatureScorpicore,
        eCreatureGhostDragon, eCreatureLich, eCreatureThunderbird, eCreatureSerpentFly, eCreatureBronzeGorgon,
        eCreatureRustDragon
    };
    return creatures[spell - kNumSpells];
}

bool creatureSpell(int id) { return id >= kNumSpells || (akSpellTraits[id].m_flags & SPELL_FLAG_CREATURE_EFFECT); }

bool blankSpell(int id)
{
    if (id < kNumSpells)
        return false;
    CSprite* sprite = havePicture("of the help", "spells.def", true) ? ResourceManager::GetSprite("spells.def") : NULL;
    const bool blank = !sprite || !sprite->HasFrame(0, id) || sprite->GetCroppedWidth(0, id) <= 0;
    ResourceManager::Dispose(sprite);
    return blank;
}

void listSpells(std::vector<HelpObject>& list)
{
    enum { CreatureAbilities = 5, Harmless = 1, Damaging };
    for (int id = 0; id < kNumSpellsAndCreatureEffects; ++id) {
        const TSpellTraits& spell = akSpellTraits[id];
        if (!*text(spell.m_name))
            continue;
        const bool blank = blankSpell(id);
        HelpObject made = object(id, spell.m_name, blank ? "TwCrPort.def" : "spells.def",
                                 blank ? abilityCreature(id) + CREATURE_PORTRAIT_FIRST_FRAME : id);
        // Spells have levels 0 through 5. Their first filter includes
        // the creature abilities (unlike creatures, which start at 1).
        if (creatureSpell(id)) {
            made.level = 0;
            made.categories = 1 << (CreatureAbilities - 1);
            made.facets[0] = SpellsOfCreatures;
        } else {
            made.level = spell.m_level;
            static const int schools[] = { eSchoolFire, eSchoolAir, eSchoolWater, eSchoolEarth };
            for (int i = 0; i < kNumSpellSchools; ++i)
                if (spell.m_school & schools[i])
                    made.categories |= 1 << i;
            made.facets[0] = spell.m_flags & SPELL_FLAG_ADVENTURE ? AdventureSpells : BattleSpells;
        }
        made.facets[1] = spell.m_flags & SPELL_FLAG_DAMAGE ? Damaging : Harmless;
        list.push_back(made);
    }
}

void listSkills(std::vector<HelpObject>& list)
{
    enum { Adventure = 1, Combat, Magic, Economy };
    static const char kinds[] = {
        Adventure, Combat, Adventure, Adventure, Economy, Adventure, Economy, Magic, Magic, Economy,
        Combat, Magic, Magic, Economy, Magic, Magic, Magic, Magic, Magic, Combat,
        Combat, Economy, Combat, Combat, Magic, Magic, Combat, Combat
    };
    for (int id = 0; id < kNumSecSkills; ++id) {
        HelpObject made = object(id, text(akSSkillTraits[id].m_name), "secskill.def", (id + 1) * kNumMasteries);
        made.categories = 1 << (kinds[id] - 1);
        list.push_back(made);
    }
}

void listTowns(std::vector<HelpObject>& list)
{
    for (int id = 0; id < kNumTownTypes; ++id) {
        HelpObject made = object(id, text(gTownTypeNames[id + 1]), "itpa.def", id * 2 + 2);
        made.categories = 1 << id / 3;
        list.push_back(made);
    }
}

// ---- the cards ----

struct CardIcon {
    const char* sprite;
    int frame;
    std::string text;
    int table, id;       // what a click on it opens
};

struct CardRow {
    std::string name, text;
    std::vector<CardIcon> icons;
    bool grid;           // the names stand below the pictures
    CardRow(const std::string& called, const std::string& says) : name(called), text(says), grid(false) {}
};

struct Mastery { std::string name, mana, strength, effect; };

struct Card {
    int table, id;
    std::string title, summary, statsTitle, text;
    std::vector<std::pair<std::string, std::string> > stats;
    std::vector<CardRow> rows;
    std::vector<Mastery> masteries;
    const char* portrait;  // a .pcx in place of the sprite
    const char* sprite;
    int frame;

    Card() : table(HelpNoTable), id(CatalogIdNone), portrait(NULL), sprite(NULL), frame(0) {}

    void stat(const char* name, const std::string& value) { stats.push_back(std::make_pair(name, value)); }
    void row(const char* name, const std::string& value)
    {
        if (!value.empty())
            rows.push_back(CardRow(helpText(name), value));
    }
};

CardIcon cardIcon(const char* sprite, int frame, const std::string& text, int table, int id)
{
    CardIcon made;
    made.sprite = sprite;
    made.frame = frame;
    made.text = text;
    made.table = table;
    made.id = id;
    return made;
}

std::string townName(int town) { return town >= 0 && town < kNumTownTypes ? std::string(text(gTownTypeNames[town + 1])) : helpText("ui.neutral"); }

void creatureCard(Card& card)
{
    const TCreatureTypeTraits& kind = akCreatureTypeTraits[card.id];
    int i;
    card.summary = fillText(helpText("formats.creature_summary"), townName(kind.townType), numberText(kind.level + 1));
    card.stat(helpText("text.attack").c_str(), numberText(kind.attackSkill));
    card.stat(helpText("text.defense").c_str(), numberText(kind.defenseSkill));
    card.stat(helpText("text.damage").c_str(), numberText(kind.damageLowBound) + "-" + numberText(kind.damageHighBound));
    card.stat(helpText("text.health").c_str(), numberText(kind.hitPoints));
    card.stat(helpText("text.speed").c_str(), numberText(kind.speed));
    std::string cost;
    for (i = 0; i < NUM_RESOURCES; ++i)
        if (kind.cost[i])
            cost += (cost.empty() ? "" : ", ") + numberText(kind.cost[i]) + " " + text(gResourceNames[i]);
    card.row("text.recruitment", fillText(helpText("formats.recruitment"), cost.empty() ? "0" : cost, numberText(kind.growthRate)));
    std::string charges;
    if (kind.numShots > 0)
        charges = fillText(helpText("formats.shots"), numberText(kind.numShots));
    if (kind.m_numSpells > 0)
        charges += (charges.empty() ? "" : " / ") + fillText(helpText("formats.spell_charges"), numberText(kind.m_numSpells));
    card.row("text.charges", charges);
    static const struct { unsigned flag; const char* name; } traits[] = {
        { creatureFlyingArmy, "text.flying" }, { creatureShootingArmy, "text.ranged" }, { creatureUndead, "text.undead" },
        { creatureDoubleWide, "text.two_hexes" }, { creatureTwoAttacks, "text.double_attack" },
        { creatureFreeAttack, "text.no_retaliation" }, { creatureImmuneToMindSpells, "text.mind_immunity" },
        { creatureImmuneToFireSpells, "text.fire_immunity" }, { creatureNoMeleePenalty, "text.no_melee_penalty" },
        { creatureHasExtendedAttack, "text.extended_attack" }, { creatureMultiHeaded, "text.attacks_adjacent_enemies" },
        { creatureDragon, "text.dragon" }
    };
    std::string has;
    for (i = 0; i < sizeof(traits) / sizeof(traits[0]); ++i)
        if (kind.attributes & traits[i].flag)
            has += helpText(traits[i].name);
    if (commander(card.id))
        has += helpText("text.commander");
    if (kind.attributes & creatureSiegeWeapon)
        has += helpText("text.war_machine");
    card.row("text.traits", has);
    card.row("text.abilities", text(kind.special_ability));
    const TCreatureType upgrade = UpgradedCreatureType(TCreatureType(card.id));
    if (upgrade >= 0 && upgrade != card.id)
        card.row("text.upgrade", text(akCreatureTypeTraits[upgrade].m_name));
}

std::string specialtyText(int id)
{
    // At the main menu the mod's HeroSpec.txt is already mounted, but
    // the map has yet to run UN:G2. During play use the live entries.
    const THeroSpecificAbility& special = akHeroSpecificAbilities[id];
    const char* name = text(special.m_mediumText);
    const char* detail = text(special.m_longText);
    TSpreadsheetResource* sheet = previewClassHelp() ? ResourceManager::PreviewClassTable("HeroSpec.txt") : NULL;
    if (sheet && sheet->GetNumberOfRows() > id + FirstTalent && sheet->GetNumberOfColumns(id + FirstTalent) >= TalentColumns) {
        const TSpreadsheetResource::TStringVector& row = sheet->GetRow(id + FirstTalent);
        name = text(row[MediumText]);
        detail = text(row[LongText]);
    }
    // ERA_HelpDialog 0x1001A934 keeps the separator even when the
    // Advanced Classes script has left the full name empty.
    const std::string result = std::string(name) + "\n" + detail;
    delete sheet;
    return result;
}

void heroCard(Card& card, bool held)
{
    const THeroTraits& who = akHeroTraits[card.id];
    const THeroClassTraits& type = akHeroClassTraits[who.m_class];
    int i;
    card.portrait = who.m_large_portrait_name;
    card.summary = *text(type.m_name) ? std::string(type.m_name) : helpText("text.unknown_class");
    card.summary += " / " + townName(type.m_townType);
    card.statsTitle = helpText("text.starting_primary_skills");
    for (i = 0; i < kNumPrimarySkills; ++i)
        card.stat(text(gStatNames[i]), numberText(type.m_initialPrimarySkill[i]));
    card.row("text.specialty", specialtyText(card.id));

    CardRow skills(helpText("text.starting_skills"), helpText("text.none"));
    const int kinds[] = { who.m_1stSkill, who.m_2ndSkill }, levels[] = { who.m_1stSkillLevel, who.m_2ndSkillLevel };
    for (i = 0; i < 2; ++i)
        if (kinds[i] >= 0 && kinds[i] < kNumSecSkills && levels[i] > eMasteryNone && levels[i] <= kNumMasteries)
            skills.icons.push_back(cardIcon("secskill.def", kinds[i] * kNumMasteries + 2 + levels[i],
                                            std::string(text(gSecondarySkillLevels[levels[i] - 1])) + " " +
                                                text(akSSkillTraits[kinds[i]].m_name),
                                            HelpSkills, kinds[i]));
    card.rows.push_back(skills);

    CardRow army(helpText("text.starting_army"), helpText("text.none"));
    const int units[] = { who.m_1stStack, who.m_2ndStack, who.m_3rdStack };
    const int least[] = { who.m_1stStackLow, who.m_2ndStackLow, who.m_3rdStackLow };
    const int most[] = { who.m_1stStackHigh, who.m_2ndStackHigh, who.m_3rdStackHigh };
    for (i = 0; i < 3; ++i)
        if (units[i] >= 0 && units[i] < kNumCreatureAndSiegeWeaponTypes && most[i] > 0)
            army.icons.push_back(cardIcon("cprsmall.def", units[i] + CREATURE_PORTRAIT_FIRST_FRAME,
                                          std::string(text(akCreatureTypeTraits[units[i]].m_plural_name)) + ": " +
                                              numberText(least[i]) + "-" + numberText(most[i]),
                                          HelpCreatures, units[i]));
    card.rows.push_back(army);

    CardRow book(helpText("text.spellbook"), helpText("text.no"));
    if (who.m_startsWithSpellbook) {
        const bool spell = who.m_startingSpell >= 0 && who.m_startingSpell < kNumSpells;
        book.text = fillText(helpText("formats.spellbook"), spell ? std::string(text(akSpellTraits[who.m_startingSpell].m_name)) : helpText("text.none"));
        if (spell)
            book.icons.push_back(cardIcon("spellint.def", who.m_startingSpell + ACTIVE_SPELL_FIRST_FRAME, book.text,
                                          HelpSpells, who.m_startingSpell));
    }
    card.rows.push_back(book);
    // The full card alone includes the biography. VisibleCardRows at
    // 0x1002256B skips the row marked at 0x1001BABF for a held preview.
    if (!held)
        card.row("text.biography", text(biography(card.id, gHeroBio[card.id])));
}

void spellCard(Card& card)
{
    const TSpellTraits& spell = akSpellTraits[card.id];
    if (creatureSpell(card.id)) {
        card.summary = helpText("text.creature_ability");
    } else {
        std::string schools;
        for (int c = 0; c < kNumSpellSchools; ++c)
            if (helpObject(HelpSpells, card.id)->categories >> c & 1)
                schools += (schools.empty() ? "" : ", ") + helpText(("spells.categories." + numberText(c + 1) + ".name").c_str());
        card.summary = fillText(helpText("formats.level"), numberText(spell.m_level));
        if (!schools.empty())
            card.summary += " / " + schools;
    }
    if (spell.m_power_factor)
        card.summary += helpText("text.sp_hero_spell_power");
    static const char* const names[] = { "text.none", "text.basic", "text.advanced", "text.expert" };
    for (int level = 0; level <= kNumMasteries; ++level) {
        Mastery made;
        made.name = helpText(names[level]);
        made.mana = numberText(spell.m_manaCost[level]);
        const int factor = spell.m_power_factor;
        made.strength = factor ? fillText(helpText("formats.spell_strength"), numberText(spell.m_mastery_bonus[level]), factor < 0 ? "-" : "+",
                                      numberText(abs(factor)))
                               : numberText(spell.m_mastery_bonus[level]);
        made.effect = text(spell.m_description[level]);
        card.masteries.push_back(made);
    }
}

void artifactCard(Card& card)
{
    const TArtifactTraits& item = akArtifactTraits[card.id];
    card.summary = fillText(helpText("formats.artifact_summary"), numberText(item.m_cost),
                        helpText(("artifacts.facets.0.options." + numberText(artifactPlace(item))).c_str()));
    card.row("text.effect", text(item.m_description));
    if (item.m_disabled)
        card.row("text.availability", helpText("text.disabled_in_the_artifact_pool"));
    if (item.m_givesSpells)
        card.row("text.magic", helpText("text.provides_spells"));
    if (item.m_targetCombo != NO_ARTIFACT_COMBINATION) {
        CardRow result(helpText("text.combines_into"), helpText("text.unknown_combination"));
        const int id = item.m_targetCombo >= 0 && item.m_targetCombo < kNumCombinationArtifacts
                           ? g_combinationArtifacts[item.m_targetCombo].m_artifactId : eArtifactNone;
        if (id >= 0 && id < kNumArtifactTypes) {
            result.grid = true;
            result.icons.push_back(cardIcon("artifact.def", id, text(akArtifactTraits[id].m_name), HelpArtifacts, id));
        }
        card.rows.push_back(result);
    }
    if (item.m_comboType >= 0 && item.m_comboType < kNumCombinationArtifacts) {
        CardRow parts(helpText("text.components"), "");
        parts.grid = true;
        for (int id = 0; id < kNumArtifactTypes; ++id)
            if (g_combinationArtifacts[item.m_comboType].m_components[id])
                parts.icons.push_back(cardIcon("artifact.def", id, text(akArtifactTraits[id].m_name), HelpArtifacts, id));
        card.rows.push_back(parts);
    }
}

void skillCard(Card& card)
{
    static const char* const names[] = { "text.basic", "text.advanced", "text.expert" };
    for (int level = 0; level < kNumMasteries; ++level) {
        Mastery made;
        made.name = helpText(names[level]);
        made.effect = text(akSSkillTraits[card.id].m_levelDescriptions[level]);
        card.masteries.push_back(made);
    }
}

void townCard(Card& card)
{
    int i;
    card.text = helpText("text.creature_roster_base_upgraded");
    for (i = 0; i < TOWN_DWELLING_SLOTS / 2; ++i) {
        const int base = gDwellingType[card.id][i], better = gDwellingType[card.id][i + TOWN_DWELLING_SLOTS / 2];
        card.text += fillText(helpText("formats.town_roster"), numberText(i + 1),
                          base >= 0 ? std::string(text(akCreatureTypeTraits[base].m_name)) : helpText("text.unavailable"),
                          better >= 0 ? std::string(text(akCreatureTypeTraits[better].m_name)) : helpText("text.unavailable"));
    }
    card.text += helpText("text.hero_classes");
    for (i = 0; i < kNumHeroClasses; ++i)
        if (akHeroClassTraits[i].m_townType == card.id)
            card.text += std::string(text(akHeroClassTraits[i].m_name)) + "\n";
}

// The heights that the rows get if they need more than there is: pictures keep theirs, a
// text gets at least three lines, and the texts share the rest by what they lack.
void fitRows(std::vector<int>& heights, const std::vector<bool>& pictures, int room)
{
    enum { Least = 44 };
    int need = 0, least = 0, lack = 0;
    unsigned i;
    for (i = 0; i < heights.size(); ++i) {
        const int floor = pictures[i] ? heights[i] : min(heights[i], int(Least));
        need += heights[i];
        least += floor;
        lack += heights[i] - floor;
    }
    if (need <= room || lack <= 0)
        return;
    const int rest = max(0, room - least);
    for (i = 0; i < heights.size(); ++i)
        if (!pictures[i]) {
            const int floor = min(heights[i], int(Least));
            heights[i] = floor + (heights[i] - floor) * rest / lack;
        }
}

//   +--------------------------------------------+ 620 wide, up to 560 high, as high as
//   |                 [picture]                  | its contents
//   |                   title                    |
//   |                  summary                   |
//   | +------+-------+--------+--------+-------+ |  numbers, only creatures and heroes
//   | | name | name  | ...    |        |       | |
//   | | 12   | 10    |        |        |       | |
//   | +------+-------+--------+--------+-------+ |
//   | +----------+-----------------------------+ |  rows: a text, or pictures with their
//   | | name     | text                        | |  texts beside or below. A spell and a
//   | +----------+-----------------------------+ |  skill have a row for each mastery
//   | | name     | [i] text   [i] text         | |
//   | +----------+-----------------------------+ |
//   |                                       [ok] |
//   +--------------------------------------------+
class CardWindow : public PanelWindow {
    enum { Width = 620, Most = 560, Side = 18, Inner = Width - 2 * Side, Top = 16, BelowWithButton = 58, Below = 18 };
    enum { Close = 1, Open, IdsOfTable = 1000, NoPicture = -1 };
    std::vector<Part> m_fixed;
    const Card& m_card;
    const bool m_held;

    void keep(const Part& made) { m_fixed.push_back(made); }

    // A text in a cell, with a slider if it needs more room.
    void cell(int x, int y, int w, int h, const std::string& text, const char* font = Small)
    {
        if (textHeight(font, text, w) <= h)
            keep(label(x, y, w, h, text, font, font::PRIMARY));
        else
            append(new type_text_scroller(text.c_str(), x, y, w, h, font, font::PRIMARY, slider::BROWN));
    }

    // ShowObjectDetails leaves room for the name and article below the
    // first illustration. An absent or oversized illustration is skipped.
    int picture()
    {
        if (m_card.portrait) {
            int w = HERO_PORTRAIT_WIDTH, h = HERO_PORTRAIT_HEIGHT;
            if (m_card.id < 0) {
                if (!helpBitmapSize(m_card.portrait, w, h) || w > Inner || h > Most - 190)
                    return NoPicture;
            }
            keep(plate((Width - w) / 2, Top, w, h, m_card.portrait));
            return h;
        }
        const CSprite* used = m_card.sprite ? sprite(m_card.sprite) : NULL;
        if (!used || !used->HasFrame(0, m_card.frame) || used->GetWidth() > Inner || used->GetHeight() > Most - 190)
            return NoPicture;
        int h = used->GetHeight();
        if (m_card.table == HelpArtifacts) {
            h = max(47, h);
            keep(plate((Width - 47) / 2, Top + (h - 47) / 2, 47, 47, "artslot.pcx"));
        }
        const char* behind = m_card.table == HelpSpells ? spellBack(m_card.id) : NULL;
        if (const CSprite* back = behind ? sprite(behind) : NULL) {
            h = max(h, back->GetHeight());
            keep(icon((Width - back->GetWidth()) / 2, Top + (h - back->GetHeight()) / 2, behind, 0));
        }
        keep(icon((Width - used->GetWidth()) / 2, Top + (h - used->GetHeight()) / 2, m_card.sprite, m_card.frame));
        return h;
    }

    int nameColumn() const { return m_card.table == HelpArtifacts ? 78 : 107; }

    int iconHeight(const CardIcon& shown)
    {
        const CSprite* used = sprite(shown.sprite);
        return used ? used->GetHeight() : 0;
    }

    int columnsOf(int w) const { return max(1, (w - 18) / 96); }

    int rowHeight(const CardRow& row)
    {
        const int w = Inner - nameColumn();
        int h = 0;
        if (row.icons.empty()) {
            h = textHeight(Small, row.text, w - 26);
        } else if (row.grid) {
            const int columns = columnsOf(w - 8);
            h = (row.icons.size() + columns - 1) / columns * (47 + 38);
        } else {
            for (int i = 0; i < row.icons.size(); ++i)
                h = max(h, iconHeight(row.icons[i]));
        }
        return max(28, max(textHeight(Small, row.name, nameColumn() - 8), h) + 8);
    }

    void opens(Part& made, const CardIcon& shown)
    {
        if (!m_held)
            made.does(Open, shown.table * IdsOfTable + shown.id);
        keep(made);
    }

    // The pictures stand side by side in shares of the row, their texts to the right.
    //   |[icon] text        |[icon] text        |
    void iconsWithTexts(const CardRow& row, int x, int y, int w, int h)
    {
        const int count = row.icons.size(), share = w / count;
        for (int i = 0; i < count; ++i) {
            const CardIcon& shown = row.icons[i];
            const CSprite* used = sprite(shown.sprite);
            const int own = i + 1 < count ? share : w - share * (count - 1);
            const bool fits = used && used->GetHeight() <= h && own >= used->GetWidth() + 24;
            const int left = x + i * share, indent = fits ? used->GetWidth() + 6 : 0;
            if (fits)
                opens(icon(left, y + (h - used->GetHeight()) / 2, shown.sprite, shown.frame), shown);
            opens(label(left + indent, y, own - indent - 4, h, shown.text, Small, font::PRIMARY, font::LEFT_JUSTIFIED), shown);
        }
    }

    // Artifacts on the squares of the hero window, each in a cell of 96 x 85.
    void iconGrid(const CardRow& row, int x, int y, int w)
    {
        enum { Cell = 96, Box = 47, Down = Box + 38 };
        const int columns = columnsOf(w);
        for (int i = 0; i < row.icons.size(); ++i) {
            const CardIcon& shown = row.icons[i];
            const int left = x + i % columns * Cell, top = y + i / columns * Down;
            keep(plate(left + (Cell - Box) / 2, top, Box, Box, "artslot.pcx"));
            if (const CSprite* used = sprite(shown.sprite))
                opens(icon(left + (Cell - used->GetWidth()) / 2, top + (Box - used->GetHeight()) / 2, shown.sprite, shown.frame), shown);
            opens(strip(left, top + Box + 2, Cell - 4, 32, shown.text), shown);
        }
    }

    int numbers(int y)
    {
        const int count = m_card.stats.size();
        if (!count)
            return y;
        int i, names = 22, values = 22;
        const int share = Inner / count;
        for (i = 0; i < count; ++i) {
            names = max(names, textHeight(Small, m_card.stats[i].first, share - 8) + 8);
            values = max(values, textHeight(Small, m_card.stats[i].second, share - 8) + 8);
        }
        if (!m_card.statsTitle.empty()) {
            const int h = textHeight(Small, m_card.statsTitle, Inner) + 4;
            keep(label(Side, y, Inner, h, m_card.statsTitle, Small, font::PRIMARY_DIM, font::VERT_CENTER_JUSTIFIED));
            y += h;
        }
        keep(outline(Side, y, Inner, names + values, TableColor));
        keep(outline(Side, y + names, Inner, 1, TableColor));
        const unsigned middle = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
        for (i = 0; i < count; ++i) {
            const int left = Side + i * share, w = i + 1 < count ? share : Inner - share * (count - 1);
            if (i)
                keep(outline(left, y, 1, names + values, TableColor));
            keep(label(left + 4, y + 4, w - 8, names - 8, m_card.stats[i].first, Small, font::PRIMARY_DIM, middle));
            keep(label(left + 4, y + names + 4, w - 8, values - 8, m_card.stats[i].second, Small, font::PRIMARY, middle));
        }
        return y + names + values + 8;
    }

    int table(int y, int room)
    {
        const int names = nameColumn();
        std::vector<int> heights;
        std::vector<bool> pictures;
        unsigned i;
        for (i = 0; i < m_card.rows.size(); ++i) {
            heights.push_back(rowHeight(m_card.rows[i]));
            pictures.push_back(!m_card.rows[i].icons.empty());
        }
        fitRows(heights, pictures, room);
        const int top = y;
        for (i = 0; i < m_card.rows.size(); ++i) {
            const CardRow& row = m_card.rows[i];
            const int h = heights[i], left = Side + names + 4, w = Inner - names - 8;
            if (i)
                keep(outline(Side, y, Inner, 1, TableColor));
            keep(label(Side + 4, y + 4, names - 8, h - 8, row.name, Small, font::PRIMARY_DIM));
            if (row.icons.empty())
                cell(left, y + 4, w, h - 8, row.text);
            else if (row.grid)
                iconGrid(row, left, y + 4, w);
            else
                iconsWithTexts(row, left, y + 4, w, h - 8);
            y += h;
        }
        if (y > top) {
            keep(outline(Side, top, Inner, y - top, TableColor));
            keep(outline(Side + names, top, 1, y - top, TableColor));
        }
        return y;
    }

    //   | mastery | mana | strength | effect        |   mana and strength only for spells
    int masteries(int y, int room)
    {
        enum { Header = 24 };
        const bool spell = m_card.table == HelpSpells;
        const int first = spell ? 84 : 96, mana = spell ? 48 : 0, strength = spell ? 110 : 0;
        const int effect = Inner - first - mana - strength;
        const unsigned middle = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
        std::vector<int> heights;
        unsigned i;
        for (i = 0; i < m_card.masteries.size(); ++i) {
            const Mastery& row = m_card.masteries[i];
            heights.push_back(max(28, max(textHeight(Small, row.effect, effect - 30), textHeight(Small, row.strength, strength - 12)) + 12));
        }
        fitRows(heights, std::vector<bool>(heights.size(), false), room - Header);
        int h = Header;
        for (i = 0; i < heights.size(); ++i)
            h += heights[i];
        const int secondX = Side + first, thirdX = secondX + mana, lastX = thirdX + strength;
        keep(outline(Side, y, Inner, h, TableColor));
        keep(outline(secondX, y, 1, h, TableColor));
        if (spell) {
            keep(outline(thirdX, y, 1, h, TableColor));
            keep(outline(lastX, y, 1, h, TableColor));
            keep(label(secondX + 2, y + 3, mana - 4, 18, helpText("ui.mana"), Small, font::PRIMARY_DIM, middle));
            keep(label(thirdX + 6, y + 3, strength - 12, 18, helpText("ui.strength"), Small, font::PRIMARY_DIM, middle));
        }
        keep(label(Side + 6, y + 3, first - 12, 18, helpText("ui.mastery"), Small, font::PRIMARY_DIM, font::VERT_CENTER_JUSTIFIED));
        keep(label(lastX + 6, y + 3, effect - 12, 18, helpText("ui.effect"), Small, font::PRIMARY_DIM, font::VERT_CENTER_JUSTIFIED));
        int top = y + Header;
        for (i = 0; i < heights.size(); ++i) {
            const Mastery& row = m_card.masteries[i];
            const int own = heights[i] - 12;
            keep(outline(Side, top, Inner, 1, TableColor));
            keep(label(Side + 6, top + 6, first - 12, own, row.name, Small, font::PRIMARY_DIM));
            if (spell) {
                keep(label(secondX + 2, top + 6, mana - 4, own, row.mana, Small, font::PRIMARY, font::CENTER_JUSTIFIED));
                keep(label(thirdX + 6, top + 6, strength - 12, own, row.strength, Small, font::PRIMARY, font::CENTER_JUSTIFIED));
            }
            cell(lastX + 6, top + 6, effect - 12, own, row.effect);
            top += heights[i];
        }
        return y + h;
    }

protected:
    virtual void build() { m_parts = m_fixed; }
    virtual void act(int action, int value)
    {
        if (action == Close)
            leave(0);
        else
            showHelpObject(value / IdsOfTable, value % IdsOfTable, false);
    }
    virtual void explain(int action, int value)
    {
        if (action == Open)
            showHelpObject(value / IdsOfTable, value % IdsOfTable, true);
    }

public:
    // The window is as high as it can be until its contents are placed.
    CardWindow(const Card& card, bool held) : PanelWindow(0, 0, Width, Most), m_card(card), m_held(held)
    {
        const int below = held ? Below : BelowWithButton;
        const bool plain = card.rows.empty() && card.masteries.empty();
        const unsigned middle = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
        // ShowObjectDetails (0x1001ead0) leaves eight pixels below
        // the town picture. The tables start six below their pictures.
        const int h = picture();
        int y = h < 0 ? Top : Top + h + (plain ? 8 : 6);
        if (plain) {
            keep(label(Side, y, Inner, 32, card.title, "bigfont.fnt", font::PRIMARY_DIM, middle));
            y += 38;
            if (!card.summary.empty()) {
                keep(label(Side, y, Inner, 26, card.summary, Small, font::PRIMARY, middle));
                y += 30;
            }
            append(articleText(card.text.c_str(), Side, y, Width - 54, Most - (held ? 20 : 62) - y));
            y = Most;
        } else {
            const int title = max(24, textHeight(Medium, card.title, Inner));
            keep(label(Side, y, Inner, title, card.title, Medium, font::PRIMARY_DIM, middle));
            y += title;
            if (!card.summary.empty()) {
                const int h = textHeight(Small, card.summary, Inner) + 4;
                keep(label(Side, y, Inner, h, card.summary, Small, font::PRIMARY, middle));
                y += h;
            }
            y = numbers(y + 8);
            const int note = card.text.empty() ? 0 : min(72, textHeight(Small, card.text, Inner - 30)) + 8;
            const int room = Most - below - note - y;
            y = card.masteries.empty() ? table(y, room) : masteries(y, room);
            if (note)
                cell(Side, y + 8, Inner, note - 8, card.text);
            y += note + below;
        }
        height = min(int(Most), y);
        CenterWindow();
        if (!held) {
            // CloseButtonRight (0x10018500) calls H3BaseDlg::CreateOKButton.
            keep(plate(Width - 83, height - 49, 66, 32, "Box64x30.pcx"));
            keep(pressable(Width - 82, height - 48, 64, 30, "iOkay.def", "", Small, font::PRIMARY)
                     .does(Close).key(KEYCODE_ENTER).key(KEYCODE_ESCAPE).key(KEYCODE_F1));
        }
        ready();
    }
};

// The creature window of the game, with the number of the creature after its name.
bool creatureWindow(const HelpObject& creature)
{
    enum { NameLine = 203 };
    // ERA_HelpDialog.era 0x100186b0 falls back to the compact card
    // when the creature has no animation. Keep the sprite in memory
    // until the window has closed.
    const char* name = text(akCreatureTypeTraits[creature.id].m_sprite_name);
    if (!*name || !ResourceManager::PointToSpriteResource(name))
        return false;
    TResourcePtr<CSprite> sprite(ResourceManager::GetSprite(name));
    if (!sprite.get() || sprite->GetWidth() <= 0 || sprite->GetHeight() <= 0 || sprite->GetNumSeqs() <= 0)
        return false;
    const int reply = gpWindowManager->dialogReturn;
    TViewArmyWindow* window = new TViewArmyWindow(TCreatureType(creature.id), 0, 0, true);
    const std::string title = helpTitle(creature.name, creature.id);
    window->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, NameLine, reinterpret_cast<int>(title.c_str()));
    window->x = max(0, (SCREEN_WIDTH - window->width) / 2);
    window->y = max(0, (SCREEN_HEIGHT - window->height) / 2);
    // 0x100188a3 calls heroWindow::DoModal directly even during play.
    // TViewArmyWindow::DoModal changes the animation timer and needs
    // a current player.
    window->DoModal(false);
    gpWindowManager->dialogReturn = reply;
    delete window;
    return true;
}
}

bool previewClassHelp()
{
    return !running() && nextProvider("careers");
}

// ModContentPage::RebuildObjects (0x1003b950) skips missing or
// oversized pictures. Only caption buttons can trigger actions.
bool helpBitmapSize(const char* name, int& w, int& h)
{
    if (!*name)
        return false;
    if (const ModPicture* image = ResourceManager::GetModPicture(name)) {
        w = image->width;
        h = image->height;
    } else {
        if (!ResourceManager::PointToBitmapResource(name))
            return false;
        Bitmap816* bitmap = ResourceManager::GetBitmap816(name);
        if (!bitmap)
            return false;
        w = bitmap->GetWidth();
        h = bitmap->GetHeight();
        ResourceManager::Dispose(bitmap);
    }
    return w > 0 && h > 0;
}

type_text_scroller* articleText(const char* body, int x, int y, int w, int h)
{
    type_text_scroller* text = new type_text_scroller("", x, y, w, h, Medium, font::PRIMARY, slider::BROWN);
    text->setArticle(body);
    return text;
}

std::string helpText(const char* place) { return richText(modText(std::string("help.") + place)); }

const char* helpTableName(int table)
{
    switch (table) {
    case HelpCreatures: return "creatures";
    case HelpArtifacts: return "artifacts";
    case HelpTowns: return "towns";
    case HelpHeroes: return "heroes";
    case HelpSkills: return "skills";
    case HelpSpells: return "spells";
    }
    return "";
}

// The tables are read again when a scenario brings other names or artifacts.
const std::vector<HelpObject>& helpObjects(int table)
{
    static std::map<int, std::vector<HelpObject> > lists;
    std::vector<HelpObject>& list = lists[table];
    list.clear();
    switch (table) {
    case HelpCreatures: listCreatures(list); break;
    case HelpArtifacts: listArtifacts(list); break;
    case HelpTowns: listTowns(list); break;
    case HelpHeroes: listHeroes(list); break;
    case HelpSkills: listSkills(list); break;
    case HelpSpells: listSpells(list); break;
    }
    return list;
}

const HelpObject* helpObject(int table, int id)
{
    const std::vector<HelpObject>& list = helpObjects(table);
    for (int i = 0; i < list.size(); ++i)
        if (list[i].id == id)
            return &list[i];
    return NULL;
}

std::string helpTitle(const std::string& name, int id)
{
    return id < 0 ? name : fillText(helpText("formats.object_title"), name, numberText(id));
}

bool objectBanned(int table, int id)
{
    if (!running())
        return false;
    int p, r;
    switch (table) {
    case HelpArtifacts:
        return akArtifactTraits[id].m_disabled || (id < kNumArtifacts && gpGame->artifactAllocInfo[id]);
    case HelpSpells:
        return id < kNumSpells && gpGame->m_spellDisabledInfo[id];
    case HelpSkills:
        return gpGame->m_ssDisabled[id];
    case HelpHeroes: {
        enum { Barred = 0x40 };
        for (p = 0; p < kNumPlayers; ++p)
            for (r = 0; r < playerData::TAVERN_RECRUIT_COUNT; ++r)
                if (gpGame->player[p].recruits[r] == id)
                    return false;
        const int owner = gpGame->heroAllocInfo[id];
        if (owner >= 0 && owner < kNumPlayers)
            return false;
        return owner == Barred || gpGame->m_heroPoolMap[id].none();
    }
    }
    return false;
}

const char* spellBack(int id)
{
    static const char* const pictures[] = { "SpLevA.def", "SpLevF.def", "SpLevW.def", "SpLevE.def" };
    if (creatureSpell(id))
        return NULL;
    for (int i = 0; i < kNumSpellSchools; ++i)
        if (akSpellTraits[id].m_school & 1 << i)
            return pictures[i];
    return NULL;
}

bool showHelpObject(int table, int id, bool held)
{
    const HelpObject* found = helpObject(table, id);
    if (!found)
        return false;
    const HelpObject shown = *found;
    if (table == HelpCreatures && !held && creatureWindow(shown))
        return true;
    Card card;
    card.table = table;
    card.id = id;
    card.title = helpTitle(shown.name, shown.id);
    card.sprite = shown.sprite;
    card.frame = shown.frame;
    switch (table) {
    case HelpCreatures: creatureCard(card); break;
    case HelpArtifacts: artifactCard(card); break;
    case HelpTowns: townCard(card); break;
    case HelpHeroes: heroCard(card, held); break;
    case HelpSkills: skillCard(card); break;
    case HelpSpells: spellCard(card); break;
    }
    // What a mod adds.
    const std::string note = std::string("help.") + helpTableName(table) + ".entries." + numberText(id) + ".description";
    if (hasModText(note)) {
        if (card.rows.empty())
            card.text += (card.text.empty() ? "" : "\n\n") + richText(modText(note));
        else
            card.row("ui.notes", richText(modText(note)));
    }
    ArrowCursor cursor;
    CardWindow window(card, held);
    if (held)
        window.hold();
    else
        window.run();
    return true;
}

void previewHelpArticle(const std::string& title, const std::string& mod, const std::string& text,
                        const std::string& picture, int frame)
{
    Card card;
    card.title = title;
    card.summary = mod;
    card.text = text;
    if (picture.size() >= 4 && !_stricmp(picture.c_str() + picture.size() - 4, ".def")) {
        card.sprite = picture.c_str();
        card.frame = frame;
    } else if (!picture.empty())
        card.portrait = picture.c_str();
    ArrowCursor cursor;
    CardWindow window(card, true);
    window.hold();
}
}
