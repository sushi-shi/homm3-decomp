// The two windows of TrainerX, trainer.erm: 550 with the hero and 551 with his
// commander. A click becomes a command of the script (trainer.luau). The small
// arrows and the mouse wheel change a number at once and without a sound.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herotraits.h"
#include "artifact.h"
#include "creaturetype.h"
#include "inputmgr.h"
#include "spelldefs.h"
#include "sskilltraits.h"
#include "text.h"
#include "font.h"
#include "kb.h"
#include "textresource.h"
#include "resourcemanager.h"
#include "viewarmywindow.h"
#include "era.h"
#include "era_career.h"
#include "era_commander_window.h"
#include "era_commanders.h"
#include "era_creatures.h"
#include "era_ranks.h"
#include "era_skills.h"
#include "era_trainer.h"
#include "era_trainer_window.h"
#include "era_undressed.h"
#include "era_window.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <stdio.h>

namespace Era {

// Colours inside a text as the scripts store them (era/scripts/text.luau).
static const char GreenText[] = "\x17";
static const char RedText[] = "\x03\x07\x07\x07";
static const char ChartreuseText[] = "\x03\x08\x07\x07";
static const char EndOfColour[] = "\x1f";

static void setNumber(WindowResult& r, int item, int value)
{
    char text[16];
    sprintf(text, "%d", value);
    setText(r, item, text);
}

// "value" as long as it is on one of the pages from 0 to "last". Past an end
// the other end follows.
static int page(int value, int last)
{
    return value < 0 ? last : value > last ? 0 : value;
}

// trainer.erm 2136. The pages start with the Centaur's Axe and pass over the
// two empty numbers; the last three places are the book, the scroll and the grail.
static int itemAt(int page, int place)
{
    const int item = page * 15 + 7 + place;
    if (page == 10 && place >= 12)
        return place - 12;
    return item >= 144 ? item + 2 : item;
}

// trainer.erm 1832. A town has its creatures in two rows of eight, with the
// eighth level and a war machine or an emissary at the end. Two pages of
// neutral creatures follow.
static int creatureAt(int page, int place)
{
    static const short fortress[] = { eCreatureSerpentFly, eCreatureDragonFly, eCreatureBasilisk,
                                      eCreatureGreaterBasilisk, eCreatureCopperGorgon, eCreatureBronzeGorgon };
    static const short conflux[] = { eCreaturePixie, eCreatureSprite, eCreatureAirElemental, eCreatureStormElemental,
                                     eCreatureWaterElemental, eCreatureIceElemental, eCreatureFireElemental,
                                     eCreatureEnergyElemental, eCreatureEarthElemental, eCreatureMagmaElemental,
                                     eCreaturePsychicElemental, eCreatureMagicElemental, eCreatureFirebird,
                                     eCreaturePhoenix };
    static const short last[] = { eCreatureBallista, eCreatureFirstAidTent, eCreatureAmmoCart, eCreatureAmmoCart,
                                  eCreatureFirstAidTent, eCreatureBallista, eCreatureEmissaryOfWar,
                                  eCreatureEmissaryOfPeace, eCreatureEmissaryOfMana };
    if (page == 9)
        return place < 2 ? eCreatureGoldGolem + place : place < 15 ? eCreatureAzureDragon + place - 2 :
            eCreatureEmissaryOfLore;
    if (page == 10)
        return !place ? eCreatureGhost : place < 11 ? eCreatureFireMessenger + place - 1 :
            eCreatureSylvanCentaur + place - 11;
    if (place == 15)
        return last[page];
    if (place == 14)
        return eCreatureSupremeArchangel + page;
    if (page == 8)
        return conflux[place];
    if (page == 7 && place >= 4 && place < 10)
        return fortress[place - 4];
    return page * 14 + place;
}

// What both windows do with a number: a change is a click on an arrow or a turn
// of the wheel.
class TrainerWindow : public WindowDriver {
protected:
    Trainer& m_trainer;

    void apply(int command, int index, int value, int mode = 1)
    {
        EditDialogResult r = { 0 };
        r.command = command;
        r.index = index;
        r.value = value;
        r.mode = mode;
        trainerAction(m_trainer.who, NULL, NULL, r, false, m_trainer.player);
    }

    void help() { m_trainer.perform(EditReport); }

    explicit TrainerWindow(Trainer& trainer) : m_trainer(trainer) {}
};

// +----------------------------------------------------------+
// | spells of one school      | level | faction   |commander |
// |---------------------------+ creatures of the faction     |
// | 28 skills, 7 in a row     |------------------------------|
// |                           | attack   portrait   defense  |
// |                           | power    reveal...  knowledge|
// |---------------------------+------------------------------|
// | resources                 | artifacts, 5 in a row        |
// | army with ranks           |                              |
// |----------------------------------------------------------|
// | hint                                             |  OK   |
// +----------------------------------------------------------+
class HeroTrainer : public TrainerWindow {
    enum {
        Level = 1, Items = 2, Faction = 3, FactionFrame = 4, Creatures = 5, FactionBack = 7, FactionNext = 8, Help = 9,
        SpellBack = 10, School = 11, SchoolBack = 13, SchoolNext = 14, Primary = 15, Primaries = 19, Resources = 21,
        Reveal = 29, MoveBar = 30, Move = 31, ManaBar = 32, Mana = 33, Spells = 36, SchoolFrame = 54, Skills = 55,
        Unit = 83, Portrait = 99, Slot = 100, ItemsBack = 107, ItemsNext = 108, LearnAll = 109, ForgetAll = 110,
        Officer = 111, MithrilPicture = 113, MithrilText = 114, Hench = 115, AllSkills = 116, AnyCreature = 124,
        AnyItem = 125, SecondHench = 126, PrimaryText = 141, LevelFrame = 146, LevelText = 147, Rank = 154,
        SlotText = 161, SkillMark = 168, SpellMark = 196, Raise = 220, Lower = 224, HenchUnit = 228, LevelDown = 300,
        LevelUp = 301, RankPicture = 400, ItemMark = 426, Item = 526, Okay = 30722,

        SpellPlaces = 18, UnitPlaces = 16, ItemPlaces = 15, LastSchool = 3, LastFaction = 10, LastItems = 10
    };
    int m_school;
    int m_faction;
    int m_items;
    bool m_henchmen;
    std::string m_changeStack;
    std::string m_changeRank;

    hero* who() const { return m_trainer.who; }
    static bool within(int item, int first, int count) { return item >= first && item < first + count; }

    void spells(WindowResult& r) const
    {
        for (int i = 0; i < SpellPlaces; ++i) {
            const int spell = trainerSpell(m_school, i);
            setFrame(r, Spells + i, spell + 1);
            setFrame(r, SpellMark + i, who() && who()->is_in_spellbook(SpellID(spell)));
        }
        setFrame(r, School, m_school);
    }

    void creatures(WindowResult& r) const
    {
        if (m_faction <= 8)
            setSprite(r, Faction, "itpt.def", m_faction * 2);
        else
            setSprite(r, Faction, "trn_neut.def", (m_faction - 1) % 2);
        for (int i = 0; i < UnitPlaces; ++i) {
            const int unit = creatureAt(m_faction, i);
            setFrame(r, Unit + i, unitAvailable(unit) || unit < eCreatureSupremeArchangel ? unit + 2 : 0);
        }
    }

    void items(WindowResult& r) const
    {
        for (int i = 0; i < ItemPlaces; ++i) {
            const int item = itemAt(m_items, i);
            setFrame(r, Item + i, item);
            setFrame(r, ItemMark + i, who() && ownsItem(who(), item));
        }
    }

    void skills(WindowResult& r) const
    {
        // Nothing, basic, advanced, expert, master and grandmaster.
        static const char marks[] = { 0, 2, 3, 1, 4, 5 };
        const int top = advancedClasses() ? 5 : 3;
        for (int i = 0; i < kNumSecSkills; ++i) {
            const int rank = max(0, min(5, skillRank(who(), i)));
            setFrame(r, SkillMark + i, marks[rank]);
            setFrame(r, Skills + i, rank == top ? i + kNumSecSkills : i);
        }
    }

    void primaries(WindowResult& r) const
    {
        const int cap = primaryCap();
        for (int i = 0; i < 4; ++i) {
            const int value = who()->GetStoredPrimarySkill(i);
            const char* color = value == cap ? GreenText : value > cap || value < (i < 2 ? 0 : 1) ? RedText : "";
            char text[40];
            sprintf(text, "%s%d%s", color, value, *color ? EndOfColour : "");
            setText(r, PrimaryText + i, text);
        }
    }

    void army(WindowResult& r) const
    {
        for (int i = 0; i < 7; ++i) {
            const int unit = who() ? int(who()->heroArmy.armies[i]) : eCreatureNone;
            const bool there = unit != eCreatureNone;
            const char* hint = there ? m_changeStack.c_str() : "";
            int rank = 0;
            if (there) {
                int most;
                rank = rankOf(unit, training(who()->heroArmy, i, most));
                setNumber(r, SlotText + i, who()->heroArmy.numTroops[i]);
            } else {
                setText(r, SlotText + i, "");
            }
            setFrame(r, Slot + i, there ? unit + 2 : 1);
            setFrame(r, RankPicture + i, rank);
            setHint(r, Slot + i, hint);
            setHint(r, SlotText + i, hint);
            setHint(r, RankPicture + i, hint);
            setHint(r, Rank + i, there ? m_changeRank.c_str() : "");
            enableItem(r, HenchUnit + i, there && m_henchmen);
        }
    }

    static int bar(int value, int step, int full, int large, int most)
    {
        return value <= 0 ? 0 : value < full ? (value - 1) / step + 1 : value < large ? 23 : value < most ? 24 : 25;
    }

    void refresh(WindowResult& r) const
    {
        spells(r);
        creatures(r);
        army(r);
        items(r);
        if (who()) {
            change(r, WindowChangePicture, Portrait, 0, akHeroTraits[who()->portrait].m_large_portrait_name);
            primaries(r);
            skills(r);
            setFrame(r, MoveBar, bar(who()->currMobility, 100, 2300, 2500, 2800));
            setFrame(r, ManaBar, bar(who()->mana, 5, 111, 145, 170));
            setNumber(r, LevelText, m_trainer.level);
        }
        if (unsigned(m_trainer.player) < kNumPlayers) {
            for (int i = 0; i < NUM_RESOURCES; ++i)
                setNumber(r, Resources + i, gpGame->player[m_trainer.player].resources[i]);
            if (mithrilEnhancements())
                setNumber(r, MithrilText, read(Mithril, m_trainer.player));
        }
    }

    void open(WindowResult& r)
    {
        int i;
        EditDialogResult words;
        m_trainer.words(0, words);
        m_changeStack = words.labels[0];
        m_changeRank = words.labels[1];
        const bool owner = unsigned(m_trainer.player) < kNumPlayers;
        setOwner(r, m_trainer.player);
        setHint(r, SchoolFrame, words.labels[2]);
        if (advancedClasses()) {
            setHint(r, Skills + eSecSkillNavigation, words.labels[3]);
            setHint(r, Skills + eSecSkillBattleTactics, words.labels[4]);
        }
        if (!owner) {
            enableItem(r, Reveal, false);
            for (i = 0; i < NUM_RESOURCES; ++i) {
                setHint(r, Resources + i, "");
                enableItem(r, Resources + i, false);
            }
            enableItem(r, MithrilText, false);
        }
        if (!mithrilEnhancements())
            setFrame(r, MithrilPicture, 0);
        if (!owner || !mithrilEnhancements())
            setHint(r, MithrilText, "");
        if (!handles(onBattleExperience))
            for (i = 0; i < 7; ++i)
                enableItem(r, Rank + i, false);
        enableItem(r, Officer, commandersEnabled());
        enableItem(r, Hench, m_henchmen);
        // A second henchman needs a mod that does not belong to ERA Project.
        enableItem(r, SecondHench, false);
        refresh(r);
    }

    void press(int item)
    {
        if (within(item, Resources, NUM_RESOURCES) || (item == MithrilText && mithrilEnhancements())) {
            if (unsigned(m_trainer.player) < kNumPlayers)
                m_trainer.perform(EditResources, item == MithrilText ? NUM_RESOURCES : item - Resources);
        } else if (item == Portrait) {
            m_trainer.perform(EditInspect);
        } else if (!who()) {
            return;
        } else if (within(item, SpellMark, SpellPlaces)) {
            m_trainer.perform(EditSpells, m_school, trainerSpell(m_school, item - SpellMark));
        } else if (within(item, Skills, kNumSecSkills)) {
            m_trainer.perform(EditSkills, item - Skills, item - Skills);
        } else if (item == AllSkills) {
            m_trainer.perform(EditSkills);
        } else if (item == Level) {
            m_trainer.perform(EditClearSkills);
        } else if (item == LevelText) {
            m_trainer.perform(EditLevels);
        } else if (item == Primaries) {
            m_trainer.perform(EditPrimary, 4);
        } else if (within(item, Primary, 4)) {
            m_trainer.perform(EditPrimary, item - Primary);
        } else if (within(item, PrimaryText, 4)) {
            m_trainer.perform(EditPrimary, item - PrimaryText);
        } else if (slotOf(item) >= 0) {
            if (who()->heroArmy.armies[slotOf(item)] != eCreatureNone)
                m_trainer.perform(EditStack, slotOf(item));
        } else if (within(item, Unit, UnitPlaces)) {
            const int unit = creatureAt(m_faction, item - Unit);
            m_trainer.perform(EditTroops, unit, unit);
        } else if (within(item, ItemMark, ItemPlaces)) {
            const int thing = itemAt(m_items, item - ItemMark);
            m_trainer.perform(EditGear, thing, thing);
        }
    }

    // The picture, the number and the rank of a stack are one target.
    static int slotOf(int item)
    {
        return within(item, Slot, 7) ? item - Slot : within(item, SlotText, 7) ? item - SlotText :
            within(item, RankPicture, 7) ? item - RankPicture : -1;
    }

    void release(int item, WindowResult& r)
    {
        switch (item) {
        case Okay:
            // After new levels the window stays open and shows them (370).
            if (!m_trainer.giveLevel())
                r.close = WindowCloseAccept;
            return;
        case Help: help(); return;
        case SchoolBack: m_school = page(m_school - 1, LastSchool); return;
        case SchoolNext: m_school = page(m_school + 1, LastSchool); return;
        case FactionBack: m_faction = page(m_faction - 1, LastFaction); return;
        case FactionNext: m_faction = page(m_faction + 1, LastFaction); return;
        case ItemsBack: m_items = page(m_items - 1, LastItems); return;
        case ItemsNext: m_items = page(m_items + 1, LastItems); return;
        case Reveal: m_trainer.perform(EditReveal); return;
        }
        if (!who())
            return;
        switch (item) {
        case LearnAll: m_trainer.perform(EditSpells, 4); return;
        case ForgetAll: m_trainer.perform(EditSpells, 5); return;
        case LevelDown: m_trainer.perform(EditLevels, 2); return;
        case LevelUp: m_trainer.perform(EditLevels, 1); return;
        case AnyCreature: m_trainer.perform(EditTroops); return;
        case AnyItem: m_trainer.perform(EditGear); return;
        case Move: m_trainer.perform(EditMovement); return;
        case Mana: m_trainer.perform(EditMana); return;
        case Hench: m_trainer.perform(EditHenchman); return;
        case Officer: commander(false); return;
        }
        if (within(item, Raise, 4))
            step(item - Raise, 1);
        else if (within(item, Lower, 4))
            step(item - Lower, -1);
        else if (within(item, Rank, 7) && who()->heroArmy.armies[item - Rank] != eCreatureNone)
            m_trainer.perform(EditRanks, item - Rank);
        else if (within(item, HenchUnit, 7) && who()->heroArmy.armies[item - HenchUnit] != eCreatureNone)
            m_trainer.perform(EditHenchUnit, item - HenchUnit, who()->heroArmy.armies[item - HenchUnit]);
    }

    // The arrows beside a primary skill (1439).
    void step(int skill, int by)
    {
        apply(EditPrimary, skill, who()->GetStoredPrimarySkill(skill) + by);
    }

    void commander(bool look);

    void explain(int item)
    {
        if (item == Help) {
            m_trainer.explain(EditReport, -1, 0);
        } else if (item == SchoolFrame) {
            static const int magic[] = { eSecSkillSchoolOfAirMagic, eSecSkillSchoolOfFireMagic,
                                         eSecSkillSchoolOfWaterMagic, eSecSkillSchoolOfEarthMagic };
            showPopup(akSSkillTraits[magic[m_school]].m_name, RES_SECONDARY_SKILL, magic[m_school] * 3 + 5);
        } else if (within(item, SpellMark, SpellPlaces)) {
            const int spell = trainerSpell(m_school, item - SpellMark);
            showPopup(akSpellTraits[spell].m_description[0], RES_SPELL, spell);
        } else if (within(item, Skills, kNumSecSkills)) {
            const int skill = item - Skills;
            const int level = who() ? min(3, skillRank(who(), skill)) : 0;
            showPopup(level > 0 ? skillText(who(), skill) : akSSkillTraits[skill].m_name, RES_SECONDARY_SKILL,
                  skill * 3 + max(level, 1) + 2);
        } else if (within(item, Unit, UnitPlaces)) {
            Box box;
            beginBox(box, BoxCreature, "");
            boxPicture(box, RES_MONSTER, creatureAt(m_faction, item - Unit));
            showBox(box);
        } else if (within(item, ItemMark, ItemPlaces)) {
            const int thing = itemAt(m_items, item - ItemMark);
            showPopup(akArtifactTraits[thing].m_description, RES_ARTIFACT, thing);
        } else if (unsigned(m_trainer.player) < kNumPlayers
                   && (within(item, Resources, NUM_RESOURCES) || (item == MithrilText && mithrilEnhancements()))) {
            const int kind = item == MithrilText ? NUM_RESOURCES : item - Resources;
            showPopup(gResourceNames[kind], kind, kind == NUM_RESOURCES ? read(Mithril, m_trainer.player) :
                  gpGame->player[m_trainer.player].resources[kind]);
        }
        if (!who())
            return;
        if (item == Portrait) {
            HeroView(who()->id, 1, 1, true);
        } else if (item == Level || item == LevelText) {
            m_trainer.explain(EditLevels, -1, who()->experience);
        } else if (within(item, Primary, 4)) {
            basic(item - Primary);
        } else if (within(item, PrimaryText, 4)) {
            basic(item - PrimaryText);
        } else if (item == MoveBar || item == Move) {
            m_trainer.explain(EditMovement, -1, 0);
        } else if (item == ManaBar || item == Mana) {
            m_trainer.explain(EditMana, -1, 0);
        } else if (item == Officer) {
            commander(true);
        } else if (slotOf(item) >= 0 && who()->heroArmy.armies[slotOf(item)] != eCreatureNone) {
            gpGame->ViewArmy(who()->heroArmy, slotOf(item), who(), NULL, 119, 20, false, true);
        }
    }

    // The value without the bonuses of the artifacts.
    void basic(int skill)
    {
        int value;
        {
            Undressed bare(who());
            value = who()->GetStoredPrimarySkill(skill);
        }
        m_trainer.explain(EditPrimary, skill, value);
    }

    void wheel(const Window& e)
    {
        const int item = e.item;
        const int steps = e.steps;
        const int much = steps * (e.ctrl ? 10 : 1) * (e.alt ? 100 : 1);
        if (item == FactionFrame || item == Creatures) {
            m_faction = page(m_faction - steps, LastFaction);
        } else if (within(item, ItemMark, ItemPlaces) || item == Items) {
            m_items = page(m_items - steps, LastItems);
        } else if (within(item, SpellMark, SpellPlaces) || item == SchoolFrame || item == SpellBack) {
            m_school = page(m_school - steps, LastSchool);
        } else if (within(item, Resources, NUM_RESOURCES) || item == MithrilText) {
            if (unsigned(m_trainer.player) >= kNumPlayers)
                return;
            const bool mithril = item == MithrilText;
            const int kind = mithril ? NUM_RESOURCES : item - Resources;
            const int now = mithril ? read(Mithril, m_trainer.player) :
                gpGame->player[m_trainer.player].resources[kind];
            const double sum = double(now) + double(much) * (kind == GOLD ? 1000 : 1);
            apply(EditResources, kind, sum < 0 ? 0 : sum > INT_MAX ? INT_MAX : int(sum));
        } else if (!who()) {
            return;
        } else if (within(item, Primary, 4)) {
            const int skill = item - Primary;
            const int by = steps * (e.ctrl ? 5 : 1) * (e.alt ? 10 : 1);
            apply(EditPrimary, skill, by, 0);
        } else if (item == Level || item == LevelFrame || item == LevelText) {
            m_trainer.perform(EditLevels, much < 0 ? 2 : 1);
        } else if (within(item, Skills, kNumSecSkills)) {
            apply(EditSkills, item - Skills, steps, 0);
        } else if (item == MoveBar || item == Move) {
            const double sum = who()->currMobility + double(much) * 100;
            apply(EditMovement, -1, sum < 0 ? 0 : sum > INT_MAX ? INT_MAX : int(sum));
        } else if (item == ManaBar || item == Mana) {
            apply(EditMana, -1, max(0, min(10000, who()->mana + much * 5)));
        } else if (slotOf(item) >= 0) {
            add(slotOf(item), who()->heroArmy.armies[slotOf(item)], much);
        } else if (within(item, Unit, UnitPlaces)) {
            const int unit = creatureAt(m_faction, item - Unit);
            for (int i = 0; i < 7; ++i) {
                if (who()->heroArmy.armies[i] == unit) {
                    add(i, unit, much);
                    return;
                }
            }
            if (much > 0 && !isMachine(unit)) {
                EditDialogResult r = { 0 };
                r.command = EditTroops;
                r.index = unit;
                r.value = much;
                trainerAction(who(), NULL, NULL, r, true, m_trainer.player);
            }
        }
    }

    static bool isMachine(int unit) { return unit >= eCreatureCatapult && unit <= eCreatureArrowTower; }

    void add(int slot, int unit, int much)
    {
        if (unit == eCreatureNone || isMachine(unit))
            return;
        const double sum = double(who()->heroArmy.numTroops[slot]) + much;
        apply(EditStack, slot, sum < 0 ? 0 : sum > INT_MAX ? INT_MAX : int(sum));
    }

public:
    explicit HeroTrainer(Trainer& trainer)
        : TrainerWindow(trainer), m_school(0), m_faction(0), m_items(0), m_henchmen(handles(onHenchRules)) {}

    virtual void answer(const Window& e, WindowResult& r)
    {
        switch (e.action) {
        case WindowActionOpen:
            open(r);
            return;
        case WindowActionPress:
            press(e.item);
            break;
        case WindowActionRelease:
            release(e.item, r);
            break;
        case WindowActionRight:
            explain(e.item);
            return;
        case WindowActionWheel:
            wheel(e);
            break;
        case WindowActionKey:
            if (e.item == KEYCODE_F1)
                help();
            return;
        default:
            return;
        }
        if (r.close == WindowCloseStay)
            refresh(r);
    }
};

// +---------------------------------------+
// | portrait   | ten items to choose from |
// | class      | six items he wears       |
// |---------------------------------------|
// | nine classes                          |
// |---------------------------------------|
// | six skills with arrows                |
// |---------------------------------------|
// | hint                           |  OK  |
// +---------------------------------------+
class CommanderTrainer : public TrainerWindow {
    enum {
        Background = 1, Power = 4, Okay = 12, Worn = 22, Panel = 28, Figure = 30, Class = 31, PowerBar = 40, Raise = 46,
        ClassName = 59, Item = 70, ItemMark = 80, Lower = 116, Experience = 122, LevelText = 123
    };
    const bool m_popup;

    static bool within(int item, int first, int count) { return item >= first && item < first + count; }
    bool load(Commander& c) const { return commanderState(m_trainer.who, c); }

    void refresh(WindowResult& r)
    {
        static const char* const back[] = { "CRBKGCAS.pcx", "CRBKGRAM.pcx", "CRBKGTOW.pcx", "CRBKGINF.pcx",
                                            "CRBKGNEC.pcx", "CRBKGDUN.pcx", "CRBKGSTR.pcx", "CRBKGFOR.pcx",
                                            "CRBKGEle.pcx" };
        Commander c;
        int i;
        if (!load(c))
            return;
        for (i = 0; i < 6; ++i) {
            setFrame(r, Power + i, i * 6 + c.skills[i]);
            setFrame(r, PowerBar + i, c.skills[i]);
        }
        for (i = 0; i < 10; ++i)
            setFrame(r, ItemMark + i, 0);
        for (i = 0; i < 6; ++i) {
            const int item = c.equipment[i];
            if (item > 0) {
                setSprite(r, Worn + i, "artifact.def", item);
                if (item >= 146)
                    setFrame(r, ItemMark + item - 146, 1);
            } else {
                setSprite(r, Worn + i, "trn_noArt.def", 0);
            }
        }
        for (i = 0; i < 9; ++i)
            setFrame(r, Class + i, i == c.faction ? 1 : eCreatureCommanderAttacker + 2 + i);
        EditDialogResult words;
        m_trainer.words(1, words);
        setText(r, ClassName, words.title);
        change(r, WindowChangePicture, Background, 0, back[c.faction]);
        char name[16];
        sprintf(name, "zm%dnpc.def", eCreatureCommanderAttacker + c.faction);
        setSprite(r, Figure, name, 0);
        setNumber(r, LevelText, m_popup ? c.level + 1 : m_trainer.commandLevel);
    }

    void step(int skill, int value, int mode)
    {
        Commander c;
        if (load(c) && value >= 0 && value <= 5 && value != c.skills[skill])
            apply(EditCommandPower, skill, value, mode);
    }

    // The two abilities of a class, the texts of ZNPC00.TXT below their pictures.
    static void explainClass(int kind)
    {
        TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet("znpc00.txt");
        if (!sheet || sheet->GetNumberOfRows() < 28) {
            report("ZNPC00.TXT has no texts for the commander classes");
            return;
        }
        skillPictures(enhancedCommanders());
        std::string text = ChartreuseText;
        text += akCreatureTypeTraits[eCreatureCommanderAttacker + kind].m_name;
        text += std::string(EndOfColour) + "\n\n\n" + font::PictureText("dlg_npc1.def", 0, kind * 2) + "    "
            + font::PictureText("dlg_npc1.def", 0, kind * 2 + 1) + "\n\n\n";
        text += sheet->GetSpreadsheet(19 + kind, 1);
        text += "\n\n";
        text += sheet->GetSpreadsheet(19 + kind, 2);
        ResourceManager::Dispose(sheet);
        Box box;
        beginBox(box, BoxPopup, text.c_str());
        showBox(box);
    }

    void explain(int item)
    {
        Commander c;
        if (item == Panel) {
            commanderSheet(m_trainer.who);
        } else if (within(item, Item, 10)) {
            showPopup(akArtifactTraits[146 + item - Item].m_description, RES_ARTIFACT, 146 + item - Item);
        } else if (within(item, Class, 9)) {
            explainClass(item - Class);
        } else if (item == Experience || item == LevelText) {
            m_trainer.explain(EditCommandLevel, -1, 0);
        } else if (within(item, Worn, 6) && load(c) && c.equipment[item - Worn] >= 146) {
            const int thing = c.equipment[item - Worn];
            showPopup(akArtifactTraits[thing].m_name, RES_ARTIFACT, thing);
        }
    }

public:
    CommanderTrainer(Trainer& trainer, bool popup) : TrainerWindow(trainer), m_popup(popup) {}

    virtual void answer(const Window& e, WindowResult& r)
    {
        const int item = e.item;
        Commander c;
        switch (e.action) {
        case WindowActionOpen:
            break;
        case WindowActionPress:
            if (within(item, Class, 9))
                m_trainer.perform(EditCommandClass, item - Class);
            else if (within(item, Item, 10))
                m_trainer.perform(EditCommandGear, 146 + item - Item);
            else if (within(item, Worn, 6))
                m_trainer.perform(EditVictories, item - Worn);
            else if (item == Experience || item == LevelText)
                m_trainer.perform(EditCommandLevel);
            else if (item == Panel)
                commanderSheet(m_trainer.who);
            break;
        case WindowActionRelease:
            if (item == Okay) {
                m_trainer.giveCommandLevel();
                r.close = WindowCloseAccept;
                return;
            }
            if (within(item, Power, 6))
                m_trainer.perform(EditCommandPower, item - Power);
            else if (within(item, Raise, 6) && load(c))
                step(item - Raise, c.skills[item - Raise] + 1, 0);
            else if (within(item, Lower, 6) && load(c))
                step(item - Lower, c.skills[item - Lower] - 1, 2);
            break;
        case WindowActionWheel: {
            const int skill = within(item, PowerBar, 6) ? item - PowerBar : within(item, Power, 6) ? item - Power : -1;
            if (skill < 0 || !load(c))
                return;
            // The wheel sets resistance even when Magic is already at 0 or 5.
            apply(EditCommandPower, skill, max(0, min(5, c.skills[skill] + e.steps * (e.alt ? 3 : 1))));
            break;
        }
        case WindowActionRight:
            explain(item);
            return;
        case WindowActionKey:
            if (item == KEYCODE_F1)
                help();
            return;
        default:
            return;
        }
        refresh(r);
    }
};

// trainer.erm 2738. Ctrl and Alt bring a fallen commander back and Shift lets him
// fall, without the window. A plain click hires or revives him first. A right
// click only looks at a commander who is there.
void HeroTrainer::commander(bool look)
{
    const int keys = gpInputManager->GetCurrQuals();
    const bool shift = (keys & MESSAGE_MODIFIER_SHIFT) != 0;
    const bool other = (keys & (MESSAGE_MODIFIER_CONTROL | MESSAGE_MODIFIER_ALT)) != 0;
    if (shift != other) {
        m_trainer.perform(EditCommander);
        return;
    }
    Commander c;
    if (!commanderState(who(), c) || (look && c.status != 1))
        return;
    if (c.status != 1) {
        m_trainer.perform(EditCommander);
        if (!commanderState(who(), c) || c.status != 1)
            return;
    }
    m_trainer.commandLevel = c.level + 1;
    CommanderTrainer driver(m_trainer, look);
    WindowState state;
    state.player = giCurPlayer;
    state.popup = look;
    showWindow(WindowKindCommander, state, &driver);
    m_trainer.commandLevel = 0;
}

void trainerWindow(Trainer& trainer)
{
    trainer.level = trainer.who ? int(trainer.who->Level) : 0;
    HeroTrainer driver(trainer);
    WindowState state;
    state.player = trainer.player;
    state.subject = trainer.who ? int(trainer.who->id) : -1;
    showWindow(WindowKindTrainer, state, &driver);
    trainer.level = 0;
}

} // namespace Era
