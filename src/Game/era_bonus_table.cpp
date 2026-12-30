// The table of a hero's bonuses in Advanced Classes and the windows behind its
// fields, "advanced classes skills.erm" 14791 to 15365: ACMList.txt,
// Com_Class.txt, BonusInfo.txt and BonusInfo2.txt.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "kb.h"
#include "herotraits.h"
#include "herospec.h"
#include "spells.h"
#include "cmbtmgr.h"
#include "era.h"
#include "era_arcana.h"
#include "era_actor.h"
#include "era_window.h"
#include "era_bonus_table.h"
#include "era_career.h"
#include "era_commanders.h"
#include "era_engineering.h"
#include "era_field_training.h"
#include "era_hits.h"
#include "era_mastery.h"
#include "era_officers.h"
#include "bridge.h"
#include "state.h"

#include <string.h>

namespace Era {

enum BonusPart {
    PartTable = BonusTablePartTable, PartClass = BonusTablePartClass, PartAbility = BonusTablePartAbility,
    PartSpell = BonusTablePartSpell, PartPage = BonusTablePartPage
};
enum { ShownTexts = 12 };

static bool collect(hero& who, BonusTable& e, int& side)
{
    int i;
    if (gpCombatManager)
        for (i = 0; i < 2; ++i)
            if (gpCombatManager->Heroes[i] == &who)
                side = i;
    if (side >= 0) {
        spellSide(side, e.side);
    } else {
        e.side.present = true;
        adventurer(&who, e.side.leader);
        strncpy(e.side.name, who.name, sizeof(e.side.name) - 1);
        e.side.mana = who.mana;
        e.side.maximum = spellLimit(&who);
    }
    Commander npc;
    if (officerRecord(who, npc, e.side.officer))
        e.commanded = npc.status == 1 || (e.side.officer.second & 2);
    else
        e.side.officer.spell = -1;
    engineering(&who, e.plan);
    spellPower(&who, side, e.power);
    for (i = 0; i < kNumSpells; ++i)
        e.upgrade[i] = min(1000, max(0, careerValue(who.id, SpellUpgrade + i)));
    e.week = read(CurrentMagicWeek, 0);
    e.area = MAP_WIDTH;
    e.boosted = side >= 0 && castBoosted();
    e.specialtyKind = akHeroSpecificAbilities[who.id].m_type;
    e.specialtySubject = akHeroSpecificAbilities[who.id].m_subject;
    const float raised = who.GetNecromancyFactor(false) * 100.0f;
    e.necromancy = int(raised);
    e.limit = careerValue(who.id, ScoutLimit);
    e.capacity = careerValue(who.id, TentCapacity);
    e.threshold = careerValue(who.id, CharmLimit);
    // Outside battle there is no movement or summoning history to show.
    StackDescription note;
    memset(&note, 0, sizeof(note));
    note.chance = 100;
    if (side >= 0)
        officerScore(side, note);
    e.distance = note.distance;
    e.chance = note.chance;
    if (unsigned(giCurPlayer) < kNumPlayers)
        for (i = 0; i < 7; ++i)
            e.goods[i] = read(ScoutGoods, giCurPlayer * 7 + i);
    static const int found[5] = { ScoutingGold, EstateGold, BruteGold, TreatmentGold, GoblinGold };
    for (i = 0; i < 5; ++i)
        e.found[i] = careerValue(who.id, found[i]);
    e.battles = careerValue(who.id, BattlesWon);
    e.heroes = careerValue(who.id, HeroesDefeated);
    e.chambers = careerValue(who.id, ChambersTaken);
    e.weapons = careerValue(who.id, WeaponDamage);
    e.spells = careerValue(who.id, SpellDamage);
    if (unsigned(who.playerOwner) < kNumPlayers)
        e.minutes = read(MinutesPlayed, who.playerOwner);
    return true;
}

static bool compose(hero& who, int part, BonusTableResult& words, int subject = 0)
{
    static BonusTable e;
    int side = -1;
    memset(&e, 0, sizeof(e));
    memset(&words, 0, sizeof(words));
    if (part == PartSpell) {
        if (!officerOf(&who, e.side.officer))
            return false;
    } else if (!collect(who, e, side)) {
        return false;
    }
    if (unsigned(e.side.officer.spell) < kNumSpells)
        strncpy(e.spell, akSpellTraits[e.side.officer.spell].m_name, sizeof(e.spell) - 1);
    e.part = part;
    e.subject = subject;
    return battleWords(side, e, words);
}

static void showPage(int kind, const BonusTableResult& words, int first, int count)
{
    const char* texts[ShownTexts];
    for (int i = 0; i < count; ++i)
        texts[i] = words.text[1 + i];
    showTexts(kind, texts, first, count, true);
}

static void popup(const char* text)
{
    static Box box;
    beginBox(box, BoxPopup, text);
    showBox(box);
}

// +-------------------------------------------+
// | [pic]         Bonus Table                 |
// | Magic        Skills        Income         |
// | Class bonus  Commander     Battle stats   |
// | Artifacts    class  class                 |
// |              ability               [ OK ] |
// +-------------------------------------------+
class BonusWindow : public WindowDriver {
    enum { Commander = 4, Attributes = 8, MoreAttributes = 9, Ability = 10, Class = 12, Portrait = 20, Line = 30,
           Okay = 30722 };
    hero& m_who;
    const BonusTableResult& m_words;

    static bool classField(int item)
    {
        return item == Class || item == Attributes || item == MoreAttributes || item == Ability;
    }

    void classClick(bool left, WindowResult& r)
    {
        static BonusTableResult words;
        if (left) {
            if (studySpell(&m_who, false) && compose(m_who, PartSpell, words))
                setText(r, Ability, words.text[Ability]);
            return;
        }
        if (!compose(m_who, PartClass, words))
            return;
        if (!words.plain)
            showPage(WindowKindCommanderClass, words, 1, 5);
        // These open after the button is up, so nobody can read them.
        if (words.more[0])
            popup(words.more);
    }

public:
    BonusWindow(hero& who, const BonusTableResult& words) : m_who(who), m_words(words) {}

    virtual void answer(const Window& e, WindowResult& r)
    {
        const bool left = e.action == WindowActionPress;
        int i;
        if (e.action == WindowActionOpen) {
            for (i = 1; i <= ShownTexts; ++i) {
                setText(r, i, m_words.text[i]);
                setHint(r, i, m_words.hint[i]);
            }
            change(r, WindowChangePicture, Portrait, 0, akHeroTraits[m_who.portrait].m_large_portrait_name);
            setHint(r, Portrait, m_who.name);
            setHint(r, Line, m_words.hint[Class]);
            setHint(r, Okay, m_words.hint[0]);
        } else if (e.action == WindowActionRelease && e.item == Okay) {
            r.close = WindowCloseAccept;
        } else if (left || e.action == WindowActionRight) {
            if (classField(e.item)) {
                classClick(left, r);
            } else if (e.item == Commander) {
                static BonusTableResult words;
                if (!left && compose(m_who, PartAbility, words))
                    showPage(WindowKindCommanderAbility, words, 10, 3);
            } else if (e.item > 0 && e.item < ShownTexts && e.item != 5) {
                static BonusTableResult words;
                if (compose(m_who, PartPage, words, e.item))
                    showPage(WindowKindBonusPage, words, 10, 8);
            }
        }
    }
};

bool bonusTable(hero* who)
{
    if (!who || unsigned(who->id) >= kNumHeroes || !handles(onBonusTable))
        return false;
    static BonusTableResult words;
    if (!compose(*who, PartTable, words))
        return false;
    if (!haveWindow(WindowKindBonusTable)) {
        const MemoryActor actor = MemoryActor::forHero(who->id, who->playerOwner);
        static const int fields[] = {1, 2, 3, 6, 7, 11, 4};
        int selected = 0;
        while (actor.current()) {
            const char* rows[9];
            for (int i = 0; i < 7; ++i)
                rows[i] = words.hint[fields[i]];
            int count = 7;
            if (words.text[12][0])
                rows[count++] = "Commander abilities and spell";
            rows[count++] = "Done";
            selected = askRadio(words.text[5], rows, count, 0);
            if (!actor.current() || selected < 0 || selected >= count - 1)
                break;
            if (selected == 7) {
                if (!studySpell(who, false))
                    NormalDialog(words.text[10], NORMAL_DIALOG_DEFAULT);
                if (!actor.current() || !compose(*who, PartTable, words))
                    break;
            } else {
                NormalDialog(words.text[fields[selected]], NORMAL_DIALOG_DEFAULT);
            }
        }
        return true;
    }
    BonusWindow driver(*who, words);
    WindowState state;
    state.player = who->playerOwner;
    state.subject = who->id;
    state.name = who->name;
    showWindow(WindowKindBonusTable, state, driver);
    return true;
}

bool bonusTable(combatManager& battle, int hex)
{
    const int side = hex - combatManager::LEFT_GENERAL_GRIDINDEX;
    if (unsigned(side) > 1 || !battle.Heroes[side] || battle.iPlayer[side] < 0)
        return false;
    return bonusTable(battle.Heroes[side]);
}

static void localTime(SYSTEMTIME& now)
{
    GetLocalTime(&now);
}

TurnTime readTurnTime = localTime;

// Keep the saved minute stamp. Only the 31st needs a new representation,
// since Advanced Classes gave it the same date as the following first.
static int turnStamp(const SYSTEMTIME& date, int minute)
{
    const int days = (date.wYear * 12 + date.wMonth) * 30 + date.wDay;
    if (days > (INT_MAX - minute) / 1440)
        return 0;
    const int stamp = days * 1440 + minute;
    return date.wDay == 31 ? -stamp : stamp;
}

static void previousDate(SYSTEMTIME& date)
{
    if (--date.wDay)
        return;
    if (!--date.wMonth) {
        date.wMonth = 12;
        --date.wYear;
    }
    static const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    date.wDay = days[date.wMonth - 1];
    const int y = date.wYear;
    if (date.wMonth == 2 && !(y % 4) && (y % 100 || !(y % 400)))
        ++date.wDay;
}

// Advanced Classes counts only turns shorter than an hour. Therefore the
// start must be on the current date or immediately before midnight.
void turnClock(int player, bool start)
{
    if (!handles(onBonusTable) || unsigned(player) >= kNumPlayers || !gpGame->IsLocalHuman(player))
        return;
    SYSTEMTIME now;
    readTurnTime(now);
    if (!now.wYear || !now.wMonth || now.wMonth > 12 || !now.wDay)
        return;
    const int minute = now.wHour * 60 + now.wMinute;
    if (start) {
        store(TurnStart, player, turnStamp(now, minute));
        return;
    }
    const int saved = read(TurnStart, player);
    if (!saved)
        return;
    const int then = abs(saved % 1440);
    const int spent = (minute - then + 1440) % 1440;
    if (spent >= 60 || !spent)
        return;
    if (minute < then)
        previousDate(now);
    // For old positive stamps from a 31st, take the only date that can
    // explain a short turn. Longer idle intervals are ambiguous in old saves.
    const int expected = turnStamp(now, then);
    if (saved != expected && !(expected < 0 && saved == -expected))
        return;
    const int total = read(MinutesPlayed, player);
    store(MinutesPlayed, player, total > INT_MAX - spent ? INT_MAX : total + spent);
}

} // namespace Era
