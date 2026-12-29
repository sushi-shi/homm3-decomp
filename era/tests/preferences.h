// Called from integration.cpp. A temporary profile owns the save below.
#include "era_before_battle.h"
#include "era_map_drag.h"
#include "era_settings.h"
#include "era_sounds.h"
#include "button.h"
#include "prefs.h"
#include "sample.h"
#include "soundmgr.h"
#include "window.h"
#include "winmgr.h"
#include <limits.h>

static void checkFlightSave(hero& walker, boat& ship)
{
    // On the next journey the first step goes over open water. The second
    // step starts in the air and cannot replace the last place to stand.
    const type_point start(8, 8, 0), between(9, 8, 0), target(10, 8, 0);
    walker.restore_cell();
    ship.occupied = 0;
    ship.obscure_cell();
    walker.flags = 0;
    walker.mapX = start.x;
    walker.mapY = start.y;
    walker.currMobility = 500;
    walker.flightLevel = eMasteryExpert;
    gpGame->get_cell(start)->Passable = true;
    gpGame->get_cell(between)->GroundSet = eTerrainWater;
    const i32 history = gpGame->recordedEventCount();
    {
        Era::Walk flight;
        Era::beforeStep(walker);
        gpGame->record_move(&walker, MAP_DIRECTION_EAST, between);
        walker.mapX = between.x;
        walker.currMobility = 400;
        Era::beforeStep(walker);
        gpGame->record_move(&walker, MAP_DIRECTION_EAST, target);
        walker.mapX = target.x;
        walker.currMobility = 300;
        walker.obscure_cell();
        Era::saveBeforeBattle(&walker);
    }
    check(walker.get_location() == target && walker.currMobility == 300 &&
          gpGame->recordedEventCount() == history + 2 && gpGame->get_cell(target)->type == HERO,
          "The flight reaches combat with both steps intact");
    check(gpGame->LoadGame("BATTLE!.GM1", 0, 0) && walker.get_location() == start &&
          walker.currMobility == 500 && walker.flightLevel == eMasteryExpert &&
          gpGame->recordedEventCount() == history && gpGame->get_cell(start)->type == HERO,
          "The pre-combat save goes back to land before the flight over water");
}

static void checkHotseatSave()
{
    char slot[MAX_PATH];
    if (!Era::savePath(slot, "BATTLE!.GM2")) {
        check(false, "Resolve the two-player battle slot");
        return;
    }
    const eNetGameType protocol = iMPNetProtocol;
    iMPNetProtocol = MP_HOTSEAT;
    giNumHumanPlayers = 2;
    giCurPlayer = 5;
    gpCurPlayer = &gpGame->player[5];
    gpCurPlayer->isLocal = gpCurPlayer->isHuman = true;
    Era::saveBeforeBattle(gpGame->GetHero(eHeroGem));
    check(GetFileAttributesA(slot) == (DWORD)-1, "The previous local player's hero cannot save on the next turn");
    hero& other = *gpGame->GetHero(eHeroRion);
    other.playerOwner = giCurPlayer;
    other.heroArmy.Initialize();
    other.heroArmy.Add(eCreaturePikeman, 1, 0);
    gpCurPlayer->numHeroes = 1;
    gpCurPlayer->heroes[0] = gpCurPlayer->currHero = other.id;
    other.mapX = 12;
    other.mapY = 8;
    other.mapZ = 0;
    other.obscure_cell();
    Era::saveBeforeBattle(&other);
    check(completeSaveStream("BATTLE!.GM2") && !strcmp(lastSaveName, "BATTLE!.GM2"),
          "A local hot seat attack uses the active player and the two-person slot");
    DeleteFileA(slot);
    iMPNetProtocol = protocol;
    giNumHumanPlayers = 1;
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
}

static void checkBattleSave()
{
    advManager* previous = gpAdvManager;
    searchArray* previousSearch = gpSearchArray;
    const int enabled = Era::settings().saveBeforeBattle;
    gpAdvManager = new advManager;
    gpSearchArray = new searchArray;
    gpAdvManager->bCurHeroMobile = false;
    giCurPlayer = giThisGamePos = 0;
    giNumHumanPlayers = 1;
    gpCurPlayer = &gpGame->player[0];
    gbInCampaign = gbInCombat = false;
    gpGame->is_tutorial = false;
    gpGame->sMapHeader.Name = "Pre-battle save";
    gpGame->sMapHeader.IsPlayable = 1;
    gpGame->sMapHeader.numTeams = 0;
    gpGame->sMapHeader.m_maxHeroLevel = 0;
    strcpy(gpGame->sSetup.cFilename, "Battle.h3m");
    gpGame->numPlayers = 2;
    gpGame->numDeadPlayers = 0;

    //    water  shore
    //     H ->    .       before the last move
    //     B       H       at combat entry, B is the boat that H left
    const type_point water(4, 4, 0), shore(5, 4, 0);
    gpGame->get_cell(water)->GroundSet = eTerrainWater;
    const int id = gpGame->CreateBoat(water.x, water.y, water.z, 0, true, 0);
    check(id >= 0, "Put a boat beside the shore");
    char slot[MAX_PATH];
    const bool valid = Era::savePath(slot, "BATTLE!.GM1");
    check(valid, "The battle slot belongs to the test profile");
    if (id >= 0 && valid) {
        hero& lead = *gpGame->GetHero(eHeroGem);
        lead.playerOwner = 0;
        lead.heroArmy.Initialize();
        lead.heroArmy.Add(eCreaturePikeman, 1, 0);
        gpCurPlayer->numHeroes = 1;
        gpCurPlayer->heroes[0] = gpCurPlayer->currHero = lead.id;
        boat& ship = gpGame->boatPool[id];
        ship.restore_cell();
        ship.occupying_hero = lead.id;
        ship.occupied = 1;
        lead.flags = hero::HERO_FLAG_IN_BOAT;
        lead.mapX = water.x;
        lead.mapY = water.y;
        lead.mapZ = water.z;
        lead.targetX = shore.x;
        lead.targetY = shore.y;
        lead.targetZ = shore.z;
        lead.facing = MAP_DIRECTION_SOUTH;
        lead.currMobility = 320;
        lead.maxMobility = 1900;
        lead.flightLevel = lead.waterWalkLevel = eMasteryInvalid;
        lead.obscure_cell();

        Era::settings().saveBeforeBattle = 0;
        Era::saveBeforeBattle(&lead);
        check(GetFileAttributesA(slot) == (DWORD)-1, "Save Before Battle can be switched off");
        Era::settings().saveBeforeBattle = 1;
        {
            Era::Walk sailing;
            Era::beforeStep(lead);
            lead.currMobility = 310;
            Era::saveBeforeBattle(&lead);
            check(GetFileAttributesA(slot) == (DWORD)-1, "A changed position at sea leaves the old slot alone");
        }

        gpGame->record_move(&lead, MAP_DIRECTION_EAST, water);
        const i32 history = gpGame->recordedEventCount();
        {
            Era::Walk landing;
            Era::beforeStep(lead);
            gpGame->record_move(&lead, MAP_DIRECTION_EAST, shore);
            lead.restore_cell();
            ship.occupied = 0;
            ship.obscure_cell();
            lead.mapX = shore.x;
            lead.flags = 0;
            lead.targetX = lead.targetY = NO_HERO_TARGET;
            lead.currMobility = 0;
            lead.maxMobility = 1600;
            lead.facing = MAP_DIRECTION_EAST;
            lead.flightLevel = eMasteryAdvanced;
            lead.waterWalkLevel = eMasteryBasic;
            lead.obscure_cell();
            Era::saveBeforeBattle(&lead);
        }
        check(completeSaveStream("BATTLE!.GM1"), "A landing saves a complete pre-combat game");
        check(lead.get_location() == shore && lead.is_on_map() && !lead.flags &&
              lead.currMobility == 0 && lead.maxMobility == 1600 && lead.targetX == NO_HERO_TARGET &&
              lead.flightLevel == eMasteryAdvanced && lead.waterWalkLevel == eMasteryBasic &&
              lead.facing == MAP_DIRECTION_EAST && gpGame->recordedEventCount() == history + 1,
              "Combat sees the landed hero and all moves");
        check(!ship.occupied && ship.is_on_map() && gpGame->get_cell(water)->type == BOAT &&
              gpGame->get_cell(shore)->type == HERO, "The empty boat stays visible during combat");
        // A second attack cannot replace the first save while another reader
        // holds it open. It must leave the live hero and file selection intact.
        HANDLE reader = CreateFileA(slot, GENERIC_READ, FILE_SHARE_READ, NULL,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        check(reader != INVALID_HANDLE_VALUE, "Lock the existing battle slot");
        if (reader != INVALID_HANDLE_VALUE) {
            strcpy(saved_game_filename, "Different");
            strcpy(lastSaveName, "Different.GM1");
            Headless::silence();
            {
                Era::Walk next;
                lead.flightLevel = lead.waterWalkLevel = eMasteryInvalid;
                Era::beforeStep(lead);
                lead.restore_cell();
                ++lead.mapX;
                lead.obscure_cell();
                Era::saveBeforeBattle(&lead);
            }
            CloseHandle(reader);
            check(!Headless::said.empty() && !strcmp(saved_game_filename, "Different") &&
                  !strcmp(lastSaveName, "Different.GM1") && lead.mapX == shore.x + 1 &&
                  gpGame->get_cell(lead.get_location())->type == HERO &&
                  gpGame->recordedEventCount() == history + 1,
                  "A failed replacement reports the error and restores both the live hero and selection");
        }
        const int loaded = gpGame->LoadGame("BATTLE!.GM1", 0, 0);
        check(loaded != 0, "The game loads the pre-combat slot");
        if (loaded) {
            const hero& back = *gpGame->GetHero(eHeroGem);
            boat* occupied = gpGame->GetHeroBoat(back.id, true);
            check(back.get_location() == water && (back.flags & hero::HERO_FLAG_IN_BOAT) &&
                  occupied && occupied->id == id && !occupied->is_on_map() && back.is_on_map() &&
                  gpGame->get_cell(water)->type == HERO && gpGame->get_cell(shore)->type != HERO,
                  "Reloading puts the hero back on board and frees the shore");
            check(back.currMobility == 310 && back.maxMobility == 1900 && back.targetX == shore.x &&
                  back.targetY == shore.y && back.facing == MAP_DIRECTION_SOUTH &&
                  back.flightLevel == eMasteryInvalid && back.waterWalkLevel == eMasteryInvalid &&
                  gpGame->recordedEventCount() == history,
                  "The slot restores movement, spells and replay history through the last legal step");
            if (occupied)
                checkFlightSave(lead, *occupied);
            checkHotseatSave();
        }
        DeleteFileA(slot);
    }
    Era::settings().saveBeforeBattle = enabled;
    delete gpSearchArray;
    delete gpAdvManager;
    gpSearchArray = previousSearch;
    gpAdvManager = previous;
}

static void checkStoredSettings()
{
    // Round-trip through the same Win32 reader and writer, away from the player's
    // installation and from the launcher's shared H3ERA registry key.
    char name[96];
    sprintf(name, "Software\\H3ERA-Test-%lu-%lu", GetCurrentProcessId(), GetTickCount());
    HKEY key = NULL;
    DWORD disposition = 0;
    const LONG result = RegCreateKeyExA(HKEY_CURRENT_USER, name, 0, NULL, REG_OPTION_VOLATILE,
                                         KEY_ALL_ACCESS, NULL, &key, &disposition);
    const bool created = result == ERROR_SUCCESS && disposition == REG_CREATED_NEW_KEY;
    check(created, "Create a private key for the preference checks");
    if (!created) {
        if (result == ERROR_SUCCESS)
            RegCloseKey(key);
        return;
    }
    Era::Settings before;
    before.load(key);
    check(!before.quickAutoResolve && before.battleQueue && before.quickCombatType == Era::ManualCombat &&
          before.healthBar && before.smoothMapScroll && before.saveBeforeBattle &&
          !before.alternativeClick && before.backgroundLooping,
          "The eight extra switches start at their shipped values");
    check(!before.barHeld && !before.barProgressive && before.barKey == VK_CONTROL &&
          before.barFill == 0.4f && before.barLoss == 0.975f && before.barSaturation == 0.8f &&
          before.barShift == 4.f, "The health bar starts with the original key, colours and position");
    before.quickAutoResolve = before.alternativeClick = before.barHeld = before.barProgressive = 1;
    before.battleQueue = before.healthBar = before.smoothMapScroll = 0;
    before.saveBeforeBattle = before.backgroundLooping = 0;
    before.quickCombatType = Era::QuickCombatWithoutSpells;
    before.barKey = 'G';
    before.barFill = 0.03846154f;
    before.barLoss = 0.9108765f;
    before.barSaturation = 0.73f;
    before.barShift = -7.5f;
    before.armyDialog = before.creatureSkills = 0;
    Era::Settings after;
    HKEY readOnly = NULL;
    const bool opened = RegOpenKeyExA(HKEY_CURRENT_USER, name, 0, KEY_READ, &readOnly) == ERROR_SUCCESS;
    check(opened && !before.retrySave && !before.save(readOnly) && before.retrySave,
          "System Options keeps a failed write pending");
    if (opened)
        RegCloseKey(readOnly);
    check(before.save(key) && !before.retrySave, "A successful retry stores all extra preferences");
    after.load(key);
    check(after.quickAutoResolve && !after.battleQueue && after.quickCombatType == Era::QuickCombatWithoutSpells &&
          !after.healthBar && !after.smoothMapScroll && !after.saveBeforeBattle &&
          after.alternativeClick && !after.backgroundLooping, "Every switch survives a fresh read");
    check(after.barHeld && after.barProgressive && after.barKey == 'G' &&
          after.barFill == before.barFill && after.barLoss == before.barLoss &&
          after.barSaturation == before.barSaturation && after.barShift == before.barShift &&
          !after.armyDialog && !after.creatureSkills && after.battleDialog,
          "Health bar and creature options survive a fresh read without rounding");
    before.quickCombatType = 8;
    before.smoothMapScroll = -3;
    before.barHeld = -7;
    before.barProgressive = 2;
    check(before.save(key) && RegDeleteValueA(key, "Combat.SaveBeforeBattle") == ERROR_SUCCESS,
          "Leave one switch absent and some switches outside their ranges");
    after.load(key);
    check(after.quickCombatType == Era::AskForCombat && !after.smoothMapScroll &&
          after.barHeld == 1 && after.barProgressive == 1 && after.saveBeforeBattle &&
          !after.backgroundLooping, "Bounded integers and nonzero switches follow their separate reading rules");
    RegCloseKey(key);
    check(RegDeleteKeyA(HKEY_CURRENT_USER, name) == ERROR_SUCCESS, "Release the test preferences");
}

static void checkClickSounds()
{
    char folder[MAX_PATH];
    if (!Headless::profileFolder(folder)) {
        check(false, "Create a private sample directory");
        return;
    }
    const std::string path = std::string(folder) + "\\";
    const std::string down = path + "BUTTON0.wav", up = path + "BUTTON1.wav";
    // The headless mixer never decodes sound. Short markers identify each
    // sample loaded by ResourceManager and the channel chosen by button::Draw.
    const bool ready = Era::replaceFile(down.c_str(), "press") && Era::replaceFile(up.c_str(), "release");
    check(ready, "Write two temporary button sample markers");
    if (ready) {
        ResourceManager::SetPath(path.c_str());
        const int before = Era::settings().alternativeClick;
        sample* normal = button::click_sample;
        Era::settings().alternativeClick = 1;
        Era::switchClickSounds();
        sample* first = button::click_sample;
        sample* second = ResourceManager::GetSample("BUTTON1.wav");
        check(first && first != normal && first->memSample.m_size == 5 && second && second->memSample.m_size == 7,
              "The alternate click uses separate press and release samples");
        if (first && second) {
            heroWindowManager* previous = gpWindowManager;
            gpWindowManager = new heroWindowManager;
            heroWindow front(0, 0, 4, 4, 0), cover(0, 0, 4, 4, 0);
            gpWindowManager->AddWindow(&front, 0, false);
            button one, two;
            one.parentWindow = two.parentWindow = &front;
            one.status = two.status = widget::WIDGET_ACTIVE | widget::WIDGET_SELECTED;
            second->memSample.memVolume = 0;
            one.Draw();
            two.Draw();
            one.Draw();
            check(!second->memSample.memVolume, "Redrawing a pressed button does not release it");
            one.status = widget::WIDGET_ACTIVE;
            one.Draw();
            check(second->memSample.memVolume == BUTTON_CLICK_VOLUME &&
                  second->memSample.memLooping == MILES_PLAY_ONCE &&
                  second->memSample.memCindex == SOUND_CHANNEL_EFFECTS && !gpSoundManager->m_playSounds,
                  "Release uses one effects sample and restores the previous sound state");
            second->memSample.memVolume = 0;
            one.Draw();
            check(!second->memSample.memVolume, "One release is heard once");
            two.status = widget::WIDGET_ACTIVE;
            two.Draw();
            check(second->memSample.memVolume == BUTTON_CLICK_VOLUME, "The second pressed button releases independently");

            second->memSample.memVolume = 0;
            one.status = widget::WIDGET_ACTIVE | widget::WIDGET_SELECTED;
            one.Draw();
            gpWindowManager->AddWindow(&cover, 1, false);
            one.Draw();
            gpWindowManager->RemoveWindow(&cover);
            one.status = widget::WIDGET_ACTIVE;
            one.Draw();
            check(!second->memSample.memVolume, "Covering the button during a redraw cancels its pending release");
            gpWindowManager->RemoveWindow(&front);
            delete gpWindowManager;
            gpWindowManager = previous;
        }
        ResourceManager::Dispose(second);
        Era::settings().alternativeClick = 0;
        Era::switchClickSounds();
        check(button::click_sample == normal, "Disabling separate clicks restores the original sample");
        Era::settings().alternativeClick = before;
        Era::switchClickSounds();
        ResourceManager::SetPath(tableFolder());
    }
    DeleteFileA(down.c_str());
    DeleteFileA(up.c_str());
    check(RemoveDirectoryA(folder) != 0, "Remove the temporary sample directory");
}

// Use the map's own sound selection and priority updates. Only the mixer
// is absent. The campfire sample is already in the map's cache.
static void checkMapSounds(advManager& map)
{
    char marker = 0;
    sample fire("LoopCamp.wav", &marker, 1, 0, 0, MILES_PLAY_ONCE);
    map.loopedSample[campfire_sound] = &fire;
    for (int i = 0; i < advManager::ADVENTURE_ACTIVE_SOUND_COUNT; ++i) {
        map.soundArray[i].soundId = invalid_sound;
        map.soundArray[i].priority = advManager::SOUND_PRIORITY_UNSET;
    }
    const type_point here(10, 10, 0);
    NewmapCell* tile = gpGame->get_cell(here);
    const TAdventureObjectType oldType = tile->type;
    const bool trigger = tile->is_trigger;
    tile->type = CAMPFIRE;
    tile->is_trigger = true;
    const int volume = gConfig.soundOn;
    gConfig.soundOn = 4;
    gpSoundManager->m_playSounds = 1;

    const int looping = Era::settings().backgroundLooping;
    Era::settings().backgroundLooping = 1;
    map.SetEnvironmentOrigin(here, 0);
    check(map.soundArray[0].soundId == campfire_sound && !map.soundArray[0].priority &&
          fire.memSample.memVolume == 32 && fire.memSample.memLooping == MILES_LOOP_FOREVER &&
          fire.memSample.memCindex == SOUND_CHANNEL_EFFECTS,
          "The adventure map loops a campfire on the effects channel");
    Era::settings().backgroundLooping = 0;
    map.SetEnvironmentOrigin(here, 0);
    check(map.soundArray[0].soundId == invalid_sound, "Muted map sounds leave the active sound list");
    Era::settings().backgroundLooping = 1;
    map.SetEnvironmentOrigin(type_point(12, 10, 0), 0);
    check(map.soundArray[0].soundId == campfire_sound && map.soundArray[0].priority == 2 &&
          fire.memSample.memVolume == 20,
          "Resuming ambience uses the listener's new distance from the campfire");

    Era::settings().backgroundLooping = looping;
    map.SetEnvironmentOrigin(type_point(-1, 0, 0), 1);
    map.loopedSample[campfire_sound] = NULL;
    gConfig.soundOn = volume;
    tile->is_trigger = trigger;
    tile->type = oldType;
}

static void checkPreferences()
{
    checkStoredSettings();
    soundManager* oldSound = gpSoundManager;
    gpSoundManager = new soundManager;
    checkClickSounds();
    Era::Settings& options = Era::settings();
    const Era::Settings previous = options;
    Era::resetSettings();
    check(!Era::mapSoundsOff(), "Map sounds start enabled");
    options.backgroundLooping = options.healthBar = 0;
    options.barKey = 'G';
    options.barShift = -2.5f;
    Era::resetHealthBar();
    check(options.healthBar && options.barKey == VK_CONTROL && options.barShift == 4.f &&
          Era::mapSoundsOff(), "Resetting the health bar leaves muted map sounds alone");
    check(Era::barKeyAllowed('G') && Era::barKeyAllowed(VK_SHIFT) && !Era::barKeyAllowed(VK_ESCAPE) &&
          !Era::barKeyAllowed(VK_RETURN), "The key chooser accepts typing keys and modifiers");

    check(!Era::draggedFar(25, -25) && Era::draggedFar(0, -26) && Era::draggedFar(26, 0),
          "Dragging begins at 26 pixels on either axis");
    check(Era::dragButton(false) == VK_RBUTTON && Era::dragButton(true) == VK_LBUTTON,
          "an idle drag follows the physical button assigned to a logical right-click");
    const Era::ScrollOffset forward(10, -37, 9, 36), back(10, 37, 9, 36);
    check(forward.tile == 11 && forward.pixels == -5 && back.tile == 9 && back.pixels == 5,
          "A drag keeps the signed sub-tile remainder");
    const Era::ScrollOffset left(-9, 1, 9, 36), right(26, -1, 9, 36);
    check(left.tile == -9 && !left.pixels && right.tile == 26 && !right.pixels,
          "The view centre stops at both edges of the map");

    advManager* old = gpAdvManager;
    gpAdvManager = new advManager;
    gpAdvManager->scrollX = 31;
    gpAdvManager->scrollY = -31;
    check(Era::hoverColumn(30) == -1 && Era::hoverColumn(31) == 0 &&
          Era::hoverRow(1) == 1, "The visible part of a tile responds to the pointer");
    options.smoothMapScroll = 0;
    check(Era::hoverColumn(30) == 0 && Era::hoverRow(1) == 0, "Ordinary map input ignores drag offsets");
    options.smoothMapScroll = 1;
    gpAdvManager->map = &gpGame->worldMap;
    gpAdvManager->map_origin = type_point(4, 5, 0);
    playerData* seat = gpCurPlayer;
    gpCurPlayer = &gpGame->player[0];
    const THeroID selected = gpCurPlayer->currHero;
    gpCurPlayer->currHero = eHeroGem;
    hero* caster = gpGame->GetCurrHero();
    hero before = *caster;
    caster->mapX = 7;
    caster->mapY = 8;
    caster->mapZ = 0;
    const int boats = gpGame->boatPool.size();
    gpGame->boatPool.resize(boats + 1);
    NewmapCell& place = *gpAdvManager->GetCell(8, 8, 0);
    const NewmapCell saved = place;
    const int offsets[] = {1, 16, 31};
    for (int step = 0; step < 3; ++step) {
        const int offset = offsets[step], x = 4 * ADV_TILE_SIZE + offset, y = 3 * ADV_TILE_SIZE - offset;
        gpAdvManager->scrollX = offset;
        gpAdvManager->scrollY = -offset;
        check(!Era::aimMapSpell(x - 1, y, false) && gpAdvManager->get_mouse_map_point() == caster->get_location() &&
              Era::aimMapSpell(x, y, false) && gpAdvManager->get_mouse_map_point() == type_point(8, 8, 0),
              "Dimension Door follows the precise boundary of a partially scrolled tile");
        place.GroundSet = eTerrainWater;
        place.type = BOAT;
        place.is_trigger = 1;
        place.extraInfo = boats;
        check(!Era::aimMapSpell(x, y, false) && !Era::aimMapSpell(x, y - 1, true) &&
              Era::aimMapSpell(x, y, true) && gpAdvManager->get_mouse_map_point() == type_point(8, 8, 0),
              "Scuttle Boat selects the visible boat and Dimension Door still refuses water from land");
        place = saved;
    }
    gpGame->boatPool.resize(boats);
    *caster = before;
    gpCurPlayer->currHero = selected;
    gpCurPlayer = seat;

    gpAdvManager->lastHoverX = gpAdvManager->lastHoverY = 2;
    Era::straightenMap();
    check(!gpAdvManager->scrollX && !gpAdvManager->scrollY &&
          gpAdvManager->lastHoverX == INT_MIN && gpAdvManager->lastHoverY == INT_MIN,
          "Selecting a hero recentres the view and invalidates the last hover");
    checkMapSounds(*gpAdvManager);
    delete gpSoundManager;
    gpSoundManager = oldSound;
    delete gpAdvManager;
    gpAdvManager = old;
    options = previous;
}
