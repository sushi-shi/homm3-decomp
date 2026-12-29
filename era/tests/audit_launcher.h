#include "era_career.h"
#include "era_commanders.h"
#include "era_commander_window.h"
#include "era_window.h"
#include "era_options.h"
#include "era_ranks.h"
#include "era_trainer_window.h"
#include "soundmgr.h"
#include "savegame.h"

namespace TrainerChecks {

static int modifiers, recruits, beacons;

struct Input {
    int keys() { return modifiers; }
};

static void sound(const char* sample, int, int)
{
    if (!stricmp(sample, "recruit.wav"))
        ++recruits;
    if (!stricmp(sample, "Lighthouse.wav"))
        ++beacons;
}

static void ranks(Era::Trainer& trainer)
{
    armyGroup& group = trainer.who->heroArmy;
    int maximum;
    Era::setTraining(group, 0, 17500);
    modifiers = MESSAGE_MODIFIER_CONTROL;
    trainer.perform(Era::EditRanks, 0);
    int xp = Era::training(group, 0, maximum);
    check(xp == 29750 && xp == maximum && Era::rankOf(group.armies[0], xp) == 10 && recruits == 1,
          "Ctrl takes the Pikemen from rank 10 to 11 with sound and keeps icon 10");
    trainer.perform(Era::EditRanks, 0);
    check(Era::training(group, 0, maximum) == 29750 && recruits == 1,
          "Ctrl at rank 11 is silent");
    modifiers = MESSAGE_MODIFIER_SHIFT;
    trainer.perform(Era::EditRanks, 0);
    xp = Era::training(group, 0, maximum);
    check(xp == 17500 && Era::rankOf(group.armies[0], xp) == 10 && recruits == 2,
          "Shift drops the reserve with sound and keeps icon 10");
    modifiers = MESSAGE_MODIFIER_ALT;
    trainer.perform(Era::EditRanks, 0);
    trainer.perform(Era::EditRanks, 0);
    check(Era::training(group, 0, maximum) == 29750 && recruits == 3,
          "Alt goes to rank 11 and only sounds once");
    modifiers = 0;
}

static int visits, reveals;
struct MapView {
    void camera(type_point place, int wait)
    {
        check(place == type_point(9, 7, 0) && !wait, "Seeker centers the view immediately");
        ++visits;
    }
    void visible(int x, int y, int z, int player, int radius, bool remote)
    {
        check(x == 9 && y == 7 && !z && !player && radius == 2 && !remote,
              "Seeker reveals radius two to the current player");
        ++reveals;
    }
};

static void seeker(Era::Trainer& trainer)
{
    advManager map;
    advManager* oldMap = gpAdvManager;
    gpAdvManager = &map;
    map.advWindow = NULL;
    replaceMember(&advManager::showPlace, &MapView::camera);
    replaceMember(&game::SetVisibility, &MapView::visible);
    hero* who = trainer.who;
    who->mapX = 9;
    who->mapY = 7;
    who->mapZ = -1;
    modifiers = MESSAGE_MODIFIER_CONTROL;
    trainer.perform(Era::EditInspect);
    who->mapX = -1;
    who->mapZ = 0;
    trainer.perform(Era::EditInspect);
    check(!visits && !reveals && !beacons, "An unplaced hero makes no Seeker sound");
    who->mapX = 9;
    gpCurPlayer->currHero = eHeroNone;
    check(!who->is_on_map(), "The hero has coordinates but occupies no tile");
    trainer.perform(Era::EditInspect);
    check(visits == 1 && reveals == 1 && beacons == 1,
          "Seeker follows the recorded position even without an occupied tile");
    gpCurPlayer->currHero = who->id;
    modifiers = 0;
    gpAdvManager = oldMap;
}

static int request(const Era::Box& box, Era::BoxResult& result)
{
    if (box.kind != Era::BoxQuestion)
        return Headless::trainerRequest(box, result);
    Headless::said.push_back(box.text);
    memset(&result, 0, sizeof(result));
    result.reply = Headless::nextAnswer(-1);
    return result.reply;
}

static void troops(Era::Trainer& trainer)
{
    armyGroup& group = trainer.who->heroArmy;
    const int keys[] = { MESSAGE_MODIFIER_CONTROL, MESSAGE_MODIFIER_ALT, MESSAGE_MODIFIER_SHIFT };
    const char* names[] = { "1", akCreatureTypeTraits[eCreatureHalberdier].m_name,
                          akCreatureTypeTraits[eCreatureHalberdier].m_plural_name };
    for (int i = 0; i < 3; ++i) {
        Headless::silence();
        Headless::lines.push_back(Headless::TypedLine(names[i]));
        Headless::lines.push_back(Headless::TypedLine(i == 2 ? "0" : "7"));
        modifiers = keys[i];
        trainer.perform(Era::EditTroops);
        check(Headless::lines.empty() && Headless::heard(names[2]),
              "A typed creature still asks its quantity using the plural");
        check(group.armies[1] == eCreatureHalberdier && group.numTroops[1] == (i ? 14 : 7),
              "Typed Halberdiers join in the requested number and zero does nothing");
    }
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("197"));
    modifiers = 0;
    trainer.perform(Era::EditTroops);
    check(Headless::lines.empty() && Headless::heard("sound like any creature") &&
          group.numTroops[1] == 14, "The creature selector refuses 197 before asking the amount");
    const char* machines[] = { "146", akCreatureTypeTraits[eCreatureFirstAidTent].m_name,
                             akCreatureTypeTraits[eCreatureAmmoCart].m_plural_name };
    const int items[] = { eArtifactBallista, eArtifactFirstAidTent, eArtifactAmmoCart };
    const armyGroup saved = group;
    for (int j = 0; j < 3; ++j) {
        if (j == 1)
            for (int slot = 2; slot < 7; ++slot)
                group.Add(TCreatureType(slot), slot, slot);
        if (Era::ownsItem(trainer.who, items[j])) {
            Era::EditDialogResult remove = {0};
            remove.command = Era::EditGear;
            remove.index = items[j];
            remove.mode = 2;
            check(Era::trainerAction(trainer.who, NULL, NULL, remove, false), "Clear any starting machine");
        }
        modifiers = keys[j];
        for (int accept = 0; accept <= 1; ++accept) {
            Headless::silence();
            Headless::lines.push_back(Headless::TypedLine(machines[j]));
            Headless::answers.push_back(accept ? 1 : -1);
            trainer.perform(Era::EditTroops);
            check(Headless::answers.empty() && Headless::lines.empty() && Headless::heard("Pass the ") &&
                  Era::ownsItem(trainer.who, items[j]) == bool(accept),
                  "Typed machine IDs and names confirm one artifact even with a full army");
        }
        Headless::silence();
        Headless::lines.push_back(Headless::TypedLine(machines[j]));
        trainer.perform(Era::EditTroops);
        check(Headless::heard("has owned a") && group.armies[1] == eCreatureHalberdier &&
              group.armies[2] == (j ? TCreatureType(2) : eCreatureNone),
              "The same machine cannot create another artifact or a creature stack");
    }
    group = saved;
    modifiers = MESSAGE_MODIFIER_SHIFT;
    trainer.perform(Era::EditSpells, 5);
    check(trainer.who->is_in_spellbook(eSpellMagicBolt) &&
          !trainer.who->is_in_spellbook(eSpellTitansLightningBolt), "Shift on Forget learns all ordinary spells");
    trainer.perform(Era::EditSpells, 4);
    check(!trainer.who->is_in_spellbook(eSpellMagicBolt), "Shift on Learn forgets spells");
    modifiers = 0;
    Headless::silence();
}

static void artifacts(Era::Trainer& trainer)
{
    const char* names[] = { "144", "145", "-1", "-2" };
    for (int i = 0; i < 4; ++i) {
        const int id = 144 + i % 2;
        Headless::silence();
        Headless::lines.push_back(Headless::TypedLine(names[i]));
        trainer.perform(Era::EditGear);
        check(Headless::lines.empty() && Era::ownsItem(trainer.who, id) &&
              Headless::firstIcon.resource == RES_ARTIFACT && Headless::firstIcon.qualifier == id &&
              Headless::heard(akArtifactTraits[id].m_description),
              "A typed WoG placeholder gives the requested item and shows its description and icon");
    }
    {
        TGzFile file("trainer-hero.gz", "wb6");
        check(trainer.who->save(&file) == 0, "Write the hero with WoG placeholder equipment");
    }
    {
        hero restored;
        TGzFile file("trainer-hero.gz", "rb");
        check(restored.load(&file, SAVE_FORMAT_WIDE_POOLS) == 0 &&
              Era::ownsItem(&restored, 144) && Era::ownsItem(&restored, 145),
              "Both placeholder IDs survive a hero save and reload");
    }
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("171"));
    trainer.perform(Era::EditGear);
    check(Headless::lines.empty() && Headless::heard("sound like any artifact"),
          "The typed selector still refuses 171");
    Headless::silence();
}

static int expectedCap()
{
    return Era::moduleSetting("gem_fixes") < 0 ? 99 : 249;
}

static void primaries(Era::Trainer& trainer)
{
    hero* who = trainer.who;
    const int cap = expectedCap();
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("250"));
    trainer.perform(Era::EditPrimary, 0);
    check(Headless::lines.empty() && Headless::heard(cap == 99 ? "0..99" : "0..249") &&
          who->GetStoredPrimarySkill(0) == cap,
          "The typed Attack limit in the question and on the hero follows prima.dll");
    Headless::silence();
    modifiers = MESSAGE_MODIFIER_ALT;
    trainer.perform(Era::EditPrimary, 4);
    for (int i = 0; i < 4; ++i)
        check(who->GetPrimarySkill(i) == cap, "Alt raises every primary skill to the current maximum");
    modifiers = MESSAGE_MODIFIER_SHIFT;
    trainer.perform(Era::EditPrimary, 4);
    check(!who->GetPrimarySkill(0) && !who->GetPrimarySkill(1) &&
          who->GetPrimarySkill(2) == 1 && who->GetPrimarySkill(3) == 1,
          "Shift still resets all four skills to their own minima");
    modifiers = 0;
}

static void primaryControls(Era::WindowDriver& driver, Era::WindowResult& rows)
{
    const int cap = expectedCap();
    hero* who = gpGame->GetHero(eHeroGem);
    who->SetPrimarySkill(0, cap - 1);
    Era::Window e = {0};
    e.window = Era::WindowKindTrainer;
    e.action = Era::WindowActionRelease;
    e.item = 220;
    memset(&rows, 0, sizeof(rows));
    driver.answer(e, rows);
    bool green = false;
    for (int i = 0; i < rows.count; ++i) {
        const Era::WindowChange& row = rows.changes[i];
        if (row.item == 141 && row.op == Era::WindowChangeText)
            green = row.text[0] == 0x17 && atoi(row.text + 1) == cap;
    }
    check(green && who->GetStoredPrimarySkill(0) == cap, "The Attack arrow turns the capped value green");
    e.action = Era::WindowActionWheel;
    e.item = 15;
    e.steps = 1;
    memset(&rows, 0, sizeof(rows));
    driver.answer(e, rows);
    check(who->GetStoredPrimarySkill(0) == cap, "Turning up at the primary cap leaves it unchanged");
    who->SetPrimarySkill(0, cap - 11);
    for (int step = 10; step >= 0; --step) {
        memset(&rows, 0, sizeof(rows));
        driver.answer(e, rows);
        check(who->GetStoredPrimarySkill(0) == cap - step, "The primary wheel can reach all ten final points");
    }
    e.ctrl = true;
    e.steps = -1;
    memset(&rows, 0, sizeof(rows));
    driver.answer(e, rows);
    check(who->GetStoredPrimarySkill(0) == cap - 5, "Ctrl rolls a primary down five");
    e.ctrl = false;
    e.alt = true;
    e.steps = 1;
    memset(&rows, 0, sizeof(rows));
    driver.answer(e, rows);
    check(who->GetStoredPrimarySkill(0) == cap, "Alt rolls a primary up ten within its cap");
    e.alt = false;
    e.item = 55;
    const int top = Era::moduleSetting("advanced_classes") < 0 ? 3 : 5;
    Era::setRank(who, eSecSkillPathfinding, 2);
    for (int rank = 3; rank <= top + 1; ++rank) {
        memset(&rows, 0, sizeof(rows));
        driver.answer(e, rows);
        check(Era::skillRank(who, eSecSkillPathfinding) == min(top, rank) &&
              who->SSLevel[eSecSkillPathfinding] == 3, "The wheel uses every available secondary rank");
    }
    e.steps = 2 - top;
    memset(&rows, 0, sizeof(rows));
    driver.answer(e, rows);
    check(Era::skillRank(who, eSecSkillPathfinding) == 2, "A multi-step wheel demotion reaches Advanced");
    e.steps = 1;
    memset(&rows, 0, sizeof(rows));
    driver.answer(e, rows);
    check(Era::skillRank(who, eSecSkillPathfinding) == 3, "Returning to Expert cannot restore an old Master rank");
}

static void classes(Era::WindowDriver& driver, Era::WindowResult& panel)
{
    Era::Window e = {0};
    e.window = Era::WindowKindCommander;
    const int order[] = {0, 8, 8};
    for (int step = 0; step < 3; ++step) {
        e.item = 31 + order[step];
        e.action = step == 2 ? Era::WindowActionOpen : Era::WindowActionPress;
        memset(&panel, 0, sizeof(panel));
        driver.answer(e, panel);
        int selected = -1, marks = 0;
        bool portrait = false;
        char expected[16];
        sprintf(expected, "zm%dnpc.def", eCreatureCommanderAttacker + order[step]);
        for (int i = 0; i < panel.count; ++i) {
            const Era::WindowChange& row = panel.changes[i];
            if (row.item >= 31 && row.item <= 39 && row.op == Era::WindowChangeFrame && row.value == 1) {
                selected = row.item - 31;
                ++marks;
            }
            if (row.item == 30 && row.op == Era::WindowChangeSprite)
                portrait = !strcmp(row.text, expected);
        }
        check(selected == order[step] && marks == 1 && portrait,
              "The Commander portrait and selected class agree on change and reopen");
    }
}

static int sheets;

static Era::CommanderReply inspect(const Era::CommanderView& view, int& number)
{
    check(view.who == gpGame->GetHero(eHeroGem) && !view.commands && !view.leveled,
          "The trainer picture opens the hero's read-only Commander sheet");
    ++sheets;
    number = -1;
    return Era::CommanderClosed;
}

static void magicWheel(Era::WindowDriver& driver)
{
    hero* who = gpGame->GetHero(eHeroGem);
    Era::Commander npc;
    if (!Era::commanderState(who, npc)) {
        check(false, "Read the Commander before wheeling Magic");
        return;
    }
    npc.skills[4] = 5;
    npc.resistanceRank = 1;
    Era::saveCommander(who->id, npc);
    check(Era::commanderState(who, npc) && npc.resistanceRank == 1, "Start with different Magic and resistance ranks");
    Era::Window e = {0};
    static Era::WindowResult rows;
    e.window = Era::WindowKindCommander;
    e.action = Era::WindowActionWheel;
    e.item = 44;
    e.steps = 1;
    driver.answer(e, rows);
    check(Era::commanderState(who, npc) && npc.skills[4] == 5 && npc.resistanceRank == 5,
          "Turning up the Magic bar at its cap still sets resistance");
    e.item = 8;
    e.steps = -1;
    e.alt = true;
    memset(&rows, 0, sizeof(rows));
    driver.answer(e, rows);
    check(Era::commanderState(who, npc) && npc.skills[4] == 2 && npc.resistanceRank == 2,
          "Alt and the wheel on the Magic picture lower both ranks by three");
}

// Drive the real roster and commander windows up to the drawing calls.
static bool window(int kind, Era::WindowState&, Era::WindowDriver* driver)
{
    if (!driver)
        return false;
    Era::Window e = {0};
    e.window = kind;
    if (kind == Era::WindowKindTrainer) {
        static Era::WindowResult roster;
        e.action = Era::WindowActionRelease;
        e.item = 111;
        driver->answer(e, roster);
        primaryControls(*driver, roster);
    } else if (kind == Era::WindowKindCommander) {
        static Era::WindowResult panel;
        e.action = Era::WindowActionPress;
        e.item = 28;
        driver->answer(e, panel);
        check(sheets == 1, "Left press opens the Commander sheet");
        e.action = Era::WindowActionRight;
        driver->answer(e, panel);
        check(sheets == 2, "Right press opens the same sheet");
        classes(*driver, panel);
        magicWheel(*driver);
    }
    return true;
}

static void commander(Era::Trainer& trainer)
{
    Era::EditDialogResult r = {0};
    r.command = Era::EditCommandClass;
    r.value = 3;
    check(Era::trainerAction(trainer.who, NULL, NULL, r, false), "Hire the selected hero's Commander");
    bool (*show)(int, Era::WindowState&, Era::WindowDriver*) = Era::showWindow;
    Headless::replace(show, window);
    Headless::replace(Era::showCommander, inspect);
    Era::trainerWindow(trainer);
    check(sheets == 2, "The roster opens the Commander picture with both buttons");
}

static void builder()
{
    town city;
    city.id = -1;
    city.playerOwner = giCurPlayer;
    city.builtThisTurn = 1;
    Era::trainerBuilding(city);
    check(city.builtThisTurn == 1, "The ordinary construction limit applies before enabling the builder");
    Era::EditDialogResult r = {0};
    r.command = Era::EditFastBuild;
    check(Era::trainerAction(NULL, NULL, NULL, r, false), "Enable the builder");
    gpCurPlayer->isHuman = false;
    Era::trainerBuilding(city);
    check(city.builtThisTurn == 1, "TrainerX never enables another building on a computer turn");
    gpCurPlayer->isHuman = true;
    Era::trainerBuilding(city);
    check(!city.builtThisTurn, "A human turn can build again immediately");
    check(Era::trainerAction(NULL, NULL, NULL, r, false), "Disable the builder");
}

static void run()
{
    inputManager keys;
    inputManager* oldKeys = gpInputManager;
    playerData* oldPlayer = gpCurPlayer;
    const int oldOwner = giCurPlayer;
    gpInputManager = &keys;
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
    gpCurPlayer->isHuman = gpCurPlayer->isLocal = true;
    replaceMember(&inputManager::GetCurrQuals, &Input::keys);
    Headless::replace(launch_sample, sound);
    Era::startTrainer(true, false);
    hero* who = gpGame->GetHero(eHeroGem);
    who->initialize(eHeroGem);
    who->playerOwner = 0;
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreaturePikeman, 3, 0);
    gpCurPlayer->currHero = gpCurPlayer->heroes[0] = who->id;
    gpCurPlayer->numHeroes = 1;
    Era::Trainer trainer(NULL);
    trainer.who = who;
    ranks(trainer);
    seeker(trainer);
    int (*box)(const Era::Box&, Era::BoxResult&) = Era::showBox;
    Headless::replace(box, request);
    troops(trainer);
    artifacts(trainer);
    primaries(trainer);
    commander(trainer);
    builder();
    gpInputManager = oldKeys;
    gpCurPlayer = oldPlayer;
    giCurPlayer = oldOwner;
}

}
