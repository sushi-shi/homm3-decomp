#include "era_trainer_window.h"
#include "era_dialog.h"
#include "townmgr.h"

namespace TrainerRedraw {

// The console has no adventure window. Record the visible operations while
// leaving the roster, scanner, cheat menu and their replies in the game.
static int visits, delay, routes, reports, shown, released;
static type_point first, last;
static int pointer;
struct View {
    void camera(type_point place, int wait)
    {
        if (!visits++)
            first = place;
        last = place;
        delay = wait;
    }
    void draw(bool force) {}
    void present(int mouse, int force) {}
    void route(int update, int reseed, int button)
    {
        if (update && reseed && button && gpAdvManager->seedingValid)
            ++routes;
    }
    void point(int selected, mouseManager::EPointerSet set)
    {
        if (gpMouseManager->bNoChangePointer)
            return;
        pointer = selected;
        if (set == mouseManager::DEFAULT_SET && selected == mouseManager::DEFAULT_ARROW_POINTER)
            released = Headless::said.size();
    }
    void show(bool force)
    {
        if (!force)
            ++shown;
    }
};

static void closeRoster(Era::Trainer&) {}

// Stop at the file writer. The menu and confirmation precede the report.
static bool writeReport()
{
    check(gpMouseManager->bNoChangePointer && pointer == ADV_WAIT_POINTER && shown == 1 &&
          Headless::said.size() == 2, "WoG locks the hourglass after accepting the report");
    ++reports;
    return true;
}

static int portraits, dates;
static void showTowns()
{
    if (!gpGame->townPool.empty() && !gpGame->townPool[0].builtThisTurn)
        ++portraits;
}
static void showDate()
{
    if (gpGame->month == 2 && gpGame->week == 3 && gpGame->day == 4)
        ++dates;
}

static void tools()
{
    Headless::replace(Era::refreshDialog, showTowns);
    Headless::replace(Era::refreshMapResources, showDate);
    Era::startTrainer(true, false);
    gpGame->townPool.resize(1);
    gpGame->townPool[0].playerOwner = 0;
    gpGame->townPool[0].builtThisTurn = 1;
    Era::EditDialogResult r = {0};
    r.command = Era::EditFastBuild;
    check(Era::trainerAction(NULL, NULL, NULL, r, true) && portraits == 1 &&
          Era::trainerAction(NULL, NULL, NULL, r, true) && portraits == 1,
          "The F6 builder updates town portraits only when clearing the construction flag");
    gpGame->townPool.clear();
    r.command = Era::EditDay;
    r.month = 2;
    r.week = 3;
    r.day = 4;
    check(Era::trainerAction(NULL, NULL, NULL, r, false) && !dates &&
          Era::trainerAction(NULL, NULL, NULL, r, true) && dates == 1,
          "The F6 date appears on the resource bar before the tools reopen");
}

static int displayed;

static void leavePikeman(hero* who, armyGroup& troops, bool leaving)
{
    if (leaving) {
        troops.Add(eCreaturePikeman, 1, 0);
        --who->heroArmy.numTroops[0];
    }
}

static int picks;

static void leaveSplitStack(hero* who, armyGroup& troops, bool leaving)
{
    if (!leaving)
        return;
    if (!picks++) {
        troops.Add(eCreaturePikeman, 2048, 0);
        troops.Add(eCreaturePikeman, 2048, 1);
        who->heroArmy.numTroops[0] -= 4096;
    } else {
        check(troops.numTroops[0] == 2048 && troops.numTroops[1] == 2048,
              "The whole split selection returns to the player when it exceeds one map stack");
        --troops.numTroops[1];
        ++who->heroArmy.numTroops[0];
    }
}

static void heroPanel()
{
    displayed = gpGame->GetCurrHero()->heroArmy.numTroops[0];
}

static void leaveTroops(hero* who)
{
    BYTE oldKeys[256], pressed[256] = {0};
    if (!GetKeyboardState(oldKeys)) {
        check(false, "Read the keys before leaving troops");
        return;
    }
    void (advManager::*draw)(bool) = &advManager::CompleteDraw;
    replaceMember(draw, &View::draw);
    replaceMember(&advManager::UpdateScreen, &View::present);
    void (*choose)(hero*, armyGroup&, bool) = do_monster_join_dialog;
    Headless::replace(choose, leavePikeman);
    Headless::replace(Era::refreshMapLocators, heroPanel);
    unsigned short* oldExtra = mapExtra;
    static unsigned short marks[36*36];
    mapExtra = marks;
    // The headless map has no adventure sprite masks. Supply the pikeman's
    // one-cell trigger so InsertObject can put a guard on the clicked tile.
    NewfullMap& map = gpGame->worldMap;
    gpAdvManager->map = &map;
    CSprite blank("guard", RType_advobj, 32, 32);
    CObjectType shape = Maps::triggerShape(MONSTER, eCreaturePikeman, 1);
    map.m_objectTypeTemplates[MONSTER].push_back(shape);
    map.ObjectTypes.push_back(shape);
    map.Sprites.push_back(&blank);
    map.set_base_type_ids();
    const type_point spot(10, 7, 0);
    NewmapCell* tile = gpGame->get_cell(spot);
    tile->type = NOTHING;
    tile->GroundSet = eTerrainGrass;
    tile->is_trigger = tile->IsBlocked = false;
    tile->Passable = true;
    pressed[VK_CONTROL] = pressed[VK_LCONTROL] = 0x80;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(SetKeyboardState(pressed) && Era::leaveBehind(who, spot, "Grass") && !displayed &&
          tile->type == NOTHING, "Cancel leaves the active army panel alone");
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_1);
    check(Era::leaveBehind(who, spot, "Grass") && who->heroArmy.numTroops[0] == 2,
          "The selected hero leaves one of the three pikemen");
    check(tile->type == MONSTER && tile->is_trigger && tile->monster_info.qty == 1,
          "One pikeman guards the clicked tile");
    check(displayed == 2, "GEM shows the two pikemen left in the army");

    const type_point next(11,7,0);
    const int origin = Era::tile(spot), destination = Era::tile(next);
    const int masks = Era::read(Era::LeftTroops, origin);
    const int sourceFormation = (spot.y*256 + spot.x)*32;
    const int movedFormation = (next.y*256 + next.x)*32;
    Era::store(Era::NeutralOwner,origin,1);
    Era::store(Era::MonsterLoot,origin,eArtifactDiplomatsRing+1);
    Era::store(Era::MixedFormation,sourceFormation,1);
    Era::store(Era::MixedFormation,sourceFormation+2,1234);
    Era::store(Era::MixedFormation,sourceFormation+17,5678);
    Era::moveMonster(tile->object_type_index, tile->extraInfo, next);
    check((masks & 1) && !Era::read(Era::LeftTroops,origin) && !Era::read(Era::NeutralOwner,origin) &&
          !Era::read(Era::MonsterLoot,origin) && !Era::read(Era::MixedFormation,sourceFormation) &&
          Era::read(Era::LeftTroops,destination) == masks && Era::read(Era::NeutralOwner,destination) == 1 &&
          Era::read(Era::MonsterLoot,destination) == eArtifactDiplomatsRing+1 &&
          Era::read(Era::MixedFormation,movedFormation+2) == 1234 &&
          Era::read(Era::MixedFormation,movedFormation+17) == 5678,
          "The same moving stack keeps its owner, loot, seed and shares only at its destination");
    Era::forgetTroops(next);
    check(!Era::read(Era::MixedFormation,movedFormation+17) && !Era::read(Era::LeftTroops,destination),
          "Removing a moved stack clears the last share and the owner");

    Headless::replace(choose, leaveSplitStack);
    const type_point other(10, 8, 0);
    NewmapCell& ground = *gpGame->get_cell(other);
    ground.type = NOTHING;
    ground.GroundSet = eTerrainGrass;
    ground.is_trigger = ground.IsBlocked = false;
    ground.Passable = true;
    Era::store(Era::LeftTroops, Era::tile(other), 2 | (1 << (kNumPlayers+2)));
    who->heroArmy.numTroops[0] = 4097;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_1);
    check(Era::leaveBehind(who, other, "Grass") && picks == 2 && Headless::heard("4095") &&
          ground.type == MONSTER && ground.monster_info.qty == 4095 && who->heroArmy.numTroops[0] == 2,
          "Leaving 4096 reopens the picker and leaving 4095 conserves the original 4097 creatures");
    check(Era::read(Era::LeftTroops,Era::tile(other)) == masks,
          "A fresh stack of the same player gets no rights or stray settings from a previous owner");
    SetKeyboardState(oldKeys);
    map.Sprites.pop_back();
    mapExtra = oldExtra;
}

static void checkActions()
{
    advManager* oldMap = gpAdvManager;
    inputManager* oldKeys = gpInputManager;
    mouseManager* oldMouse = gpMouseManager;
    playerData* oldPlayer = gpCurPlayer;
    const int oldOwner = giCurPlayer;
    advManager map;
    inputManager keys;
    mouseManager mouse;
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
    gpAdvManager = &map;
    gpMouseManager = &mouse;
    gpInputManager = &keys;
    map.advWindow = NULL;
    map.seedingValid = 1;
    keys.iHead = keys.iTail = 0;
    mouse.status = baseManager::STATUS_ACTIVE;
    mouse.bNoChangePointer = 0;
    replaceMember(&advManager::showPlace, &View::camera);
    replaceMember(&advManager::ShowRoute, &View::route);
    replaceMember(&mouseManager::SetPointer, &View::point);
    replaceMember(&mouseManager::ShowPointer, &View::show);
    Headless::replace(Era::trainerWindow, closeRoster);
    Headless::replace(Era::exportState, writeReport);

    hero* who = gpGame->GetHero(eHeroGem);
    who->playerOwner = 0;
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreaturePikeman, 3, 0);
    who->mapX = 9;
    who->mapY = 7;
    who->mapZ = 0;
    gpCurPlayer->currHero = gpCurPlayer->heroes[0] = who->id;
    gpCurPlayer->numHeroes = 1;
    const type_point place = who->get_location();
    check(Era::train(NULL, Era::EditRoster, -1) && routes == 1 && !map.seedingValid &&
          keys.iTail == 1 && keys.iBuffer[0].id == MESSAGE_MOUSE_MOVE,
          "Closing TrainerX updates the route, invalidates the search and moves the cursor");
    Era::EditDialogResult r = {0};
    r.command = Era::EditCenter;
    who->mapZ = -1;
    check(Era::trainerAction(who, NULL, NULL, r, true) && !visits,
          "Seeker mode skips an unplaced hero with no map level");
    who->mapZ = 0;
    check(Era::trainerAction(who, NULL, NULL, r, false) && !visits &&
          Era::trainerAction(who, NULL, NULL, r, true) && visits == 1 && last == place && !delay,
          "Seeker mode shows the hero immediately only on a visible edit");
    visits = 0;
    Headless::silence();
    check(!Era::cheatUses() && Era::edit(who, NULL, Era::EditReveal, -1) && Era::cheatUses() == 1 &&
          visits == 2 && !delay &&
          first == type_point(MAP_WIDTH/2, MAP_HEIGHT/2, 0) && last == place,
          "Revealing the map shows its center and returns to the selected hero");

    Headless::silence();
    Headless::answers.push_back(11);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(Era::edit(who, &place, Era::EditHero, -1) && reports == 1 && released == 3 &&
          shown == 2 && !mouse.bNoChangePointer, "The report releases the cursor after its result message");
    Headless::silence();
    Headless::answers.push_back(11);
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(Era::edit(who, &place, Era::EditHero, -1) && reports == 1 && shown == 2,
          "Canceling a report leaves the cursor alone");

    tools();
    leaveTroops(who);
    visits = 0;
    who->obscure_cell();
    r.command = Era::EditMap;
    r.index = 3;
    check(Era::trainerAction(who, NULL, &place, r, true) && who->playerOwner == NO_PLAYER &&
          visits == 1 && last == place && delay == 10, "Deleting a hero shows the vacated tile for 10 ms");
    hero* other = gpGame->GetHero(eHeroSandro);
    other->playerOwner = 5;
    other->mapX = 12;
    other->mapY = 11;
    other->mapZ = 0;
    other->obscure_cell();
    const type_point target = other->get_location();
    r.index = 2;
    r.value = 8;
    check(Era::trainerAction(other, NULL, &target, r, true) && other->playerOwner == NO_PLAYER &&
          visits == 2 && last == target && delay == 10, "Choosing no owner shows the hero's vacated tile");
    // The first click dismisses the visitor. The next one may edit the
    // town even if the released hero retains its last coordinates.
    NewmapCell* gate = gpGame->get_cell(target);
    gate->type = TOWN;
    gate->is_trigger = true;
    gate->extraInfo = 0;
    gpGame->townPool.resize(1);
    town& city = *gpGame->GetTown(0);
    city.id = 0;
    city.mapX = target.x;
    city.mapY = target.y;
    city.mapZ = target.z;
    city.cName = "Windgate";
    other->mapX = target.x;
    other->mapY = target.y;
    other->mapZ = target.z;
    other->playerOwner = 5;
    other->obscure_cell();
    gpGame->player[5].heroes[0] = other->id;
    gpGame->player[5].numHeroes = 1;
    Headless::silence();
    Headless::answers.push_back(9);
    Headless::answers.push_back(9);
    check(Era::edit(NULL, &target, Era::EditHero, -1) && Headless::answers.empty() &&
          !Headless::heard("Windgate") && gate->type == TOWN && other->playerOwner == NO_PLAYER,
          "Dismissing a town guest consumes the click");
    Headless::silence();
    Headless::answers.push_back(12);
    check(Era::edit(NULL, &target, Era::EditHero, -1) && Headless::answers.empty() &&
          Headless::heard("Windgate"), "The next click opens the uncovered town");
    Headless::silence();
    Headless::trainerPrompts();
    who->playerOwner = 0;
    who->experience = hero::GetExperience(75);
    who->Level = 75;
    Headless::lines.push_back(Headless::TypedLine("1 level"));
    check(Era::edit(who, NULL, Era::EditExperience, -1) && Headless::lines.empty() &&
          who->Level == 88 && who->experience == 1810034207, "The next level from 75 is the extended level 88");
    Headless::lines.push_back(Headless::TypedLine("=80 levels"));
    check(Era::edit(who, NULL, Era::EditExperience, -1) && Headless::lines.empty() &&
          who->Level == 88 && who->experience == 1810034207, "Unsupported exact levels preserve the hero");
    const int threshold = hero::GetExperience(75);
    check(who->GiveExperience(1, true, false) == 0 && who->experience == threshold + 1 && who->Level == 88,
          "The first ordinary reward after setting level 88 does not demote the hero");
    check(who->GiveExperience(-1, true, false) == 0 && who->experience == threshold && who->Level == 88,
          "An extended hero keeps the selected level at the exact threshold");
    check(who->GiveExperience(-1, true, false) == 74 - 88 && who->experience == threshold - 1 && who->Level == 74,
          "A hero below the extended threshold follows the ordinary experience table");
    Headless::lines.push_back(Headless::TypedLine("=63 levels"));
    check(Era::edit(who, NULL, Era::EditExperience, -1) && Headless::lines.empty() &&
          who->Level == 63 && who->experience == 203009261, "The game computes the missing level 63 threshold");
    Era::forgetCheats();
    check(Era::cheatUses() == 0, "Opening another map starts a fresh use count");
    who->experience = threshold;
    who->Level = 88;
    check(Era::beginScenario(true, "wog_cheat_menu 1\n") && who->GiveExperience(1, true, false) == 0 &&
          who->Level == 88, "The WoG menu preserves extended levels without TrainerX");
    r.command = Era::EditLevels;
    r.level = 100;
    r.amount = 2073739175;
    check(Era::beginScenario(true, "trainer\n") && Era::trainerAction(who, NULL, NULL, r, false) &&
          who->Level == 100 && who->GiveExperience(1, true, false) == 0 && who->Level == 100,
          "TrainerX alone preserves its higher edits on the next reward");
    check(Era::beginScenario(true, "# no editors\n") && who->GiveExperience(1, true, false) == 75 - 100 &&
          who->Level == 75, "With both editors disabled the game computes the ordinary level");
    gpInputManager = oldKeys;
    gpMouseManager = oldMouse;
    gpAdvManager = oldMap;
    gpCurPlayer = oldPlayer;
    giCurPlayer = oldOwner;
}

}
