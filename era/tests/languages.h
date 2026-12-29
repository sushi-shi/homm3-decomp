// The same private Lang folder is visible from the game's tables, the script
// callback and the map. No registry changes or extra mod files are needed.
#include "advmgr_objects.h"
#include "era_attack_choice.h"
#include "era_buttons.h"
#include "era_config_export.h"
#include "era_bank_rewards.h"
#include "era_creature_bank.h"
#include "era_object_sounds.h"
#include "era_dwelling_types.h"
#include "era_lang.h"
#include "era_levels.h"
#include "era_map_names.h"
#include "era_generation.h"
#include "era_profile.h"
#include "era_restart.h"
#include "era_translation.h"
#include "era_town_marks.h"
#include "overview.h"
#include "resourcedisplay.h"

static bool commandBy(const char* module, const Era::ScreenCommand& e, Era::ScreenCommandResult& r)
{
    Era::Listener who;
    r.picture = -1;
    for (bool more = Era::firstListener(Era::onScreenCommand, who); more; more = Era::nextListener(who))
        if (!strcmp(module, who.module))
            return Era::emitOne(who, e, r);
    return false;
}

static void checkExports();
static void checkObjectExport();
static void checkTableOverrides();
static void checkObjectSounds();

static void checkDwellingSaves()
{
    loadEmptySurface();
    NewfullMap& map = gpGame->worldMap;
    const int subtypes[] = {7, 127, 128, 255, 256, 301, SHRT_MAX};
    enum { count = sizeof(subtypes) / sizeof(*subtypes) };
    generator homes[count];
    const char* base = reinterpret_cast<const char*>(homes);
    check(sizeof(generator) == 92 && reinterpret_cast<const char*>(homes[0].type) - base == 4 &&
          reinterpret_cast<const char*>(&homes[0].mapX) - base == 84,
          "the full subtype fits before the same creature and position fields");
    int i;
    for (i = 0; i < count; ++i) {
        generator& home = homes[i];
        home.mapX = i + 1;
        home.mapY = 4;
        home.mapZ = 0;
        NewmapCell* tile = map.cell(home.mapX, home.mapY, home.mapZ);
        tile->type = i % 2 ? CREATURE_GENERATOR_4 : CREATURE_GENERATOR_1;
        tile->objectIndex = short(subtypes[i]);
        home.genClass = char(tile->type);
        home.genType = tile->objectIndex;
        if (subtypes[i] == 256)
            tile->type = HERO;
        if (subtypes[i] == 301)
            tile->type = BOAT;
        home.type[0] = eCreaturePikeman;
        if (home.genClass == CREATURE_GENERATOR_4) {
            home.type[1] = eCreatureSylvanCentaur;
            home.type[2] = eCreatureWerewolf;
            home.type[3] = eCreatureDracolich;
        }
        home.population[0] = 18 + i;
    }
    bool good;
    {
        TGzFile file("dwelling-map.gz", "wb6");
        good = map.Save(&file, 36, false) == 0;
    }
    {
        TGzFile file("dwelling-pool.gz", "wb6");
        for (i = 0; i < count; ++i)
            good = homes[i].save(&file) && good;
    }
    {
        TGzFile file("dwelling-pool.gz", "rb");
        unsigned char record[75];
        for (i = 0; i < count; ++i)
            good = good && file.read(record, sizeof(record)) == sizeof(record) &&
                   record[1] == homes[i].genClass && record[2] == (subtypes[i] & 255) &&
                   record[3] == eCreaturePikeman && record[6] == (i % 2 ? eCreatureDracolich : 255) &&
                   record[15] == i + 1;
    }
    check(good, "each dwelling keeps its original 75-byte wire record and low subtype byte");
    {
        TGzFile file("dwelling-map.gz", "rb");
        good = good && map.Load(&file, 36, false, game::SavedGameVersion) == 0;
    }
    {
        TGzFile file("dwelling-pool.gz", "rb");
        for (i = 0; i < count; ++i) {
            generator restored;
            good = good && restored.load(&file) && restored.genType == subtypes[i] &&
                   restored.genClass == homes[i].genClass && restored.population[0] == 18 + i &&
                   !memcmp(restored.type, homes[i].type, sizeof(restored.type));
        }
    }
    check(good, "both dwelling classes keep all creature IDs and recover high subtypes even under heroes and boats");
    Era::endScenario();
    {
        TGzFile file("dwelling-pool.gz", "rb");
        for (i = 0; i < count; ++i) {
            generator restored;
            good = good && restored.load(&file) && restored.genType == static_cast<signed char>(subtypes[i]);
        }
    }
    check(good, "without ERA, the game reads the original signed subtype byte alone");
    DeleteFileA("dwelling-map.gz");
    DeleteFileA("dwelling-pool.gz");
}

static void checkEnhancementPictures()
{
    using namespace Era;
    Maps::PlaceTexts texts("{\"gem_plugin.map_item_view.54.id.0\":\"AH01f_.def\","
                           "\"gem_plugin.map_item_view.54.id.1\":\"../AH00_.def\","
                           "\"gem_plugin.map_item_view.54.id.2\":\"AVCcasf0.def\","
                           "\"gem_plugin.map_item_view.54.class.0\":[\"AH00f_.def\",\"AH00_.def\"],"
                           "\"gem_plugin.map_item_view.98.0.fort\":\"avcramf0.def\","
                           "\"gem_plugin.map_item_view.98.0.citadel\":\"AVCnecc0.def\","
                           "\"choose_attack_type.name\":\"icm003q.def\"}");
    check(beginScenario(true, "gem_fixes\n") && archRepairs(), "open the GEM graphics profile");
    check(spaceConfirms(DIALOG_RETURN_OK, 0, "iOkay.def") &&
          spaceConfirms(DIALOG_RETURN_ACCEPT, 0, "iDemo.def") &&
          spaceConfirms(100, KEYCODE_ENTER, "iOkay.def") &&
          !spaceConfirms(DIALOG_RETURN_CANCEL, KEYCODE_ESCAPE, "iCancel.def"),
          "GEM adds Space to OK, Yes and Enter buttons");
    check(!spaceConfirms(DIALOG_RETURN_CLOSE, KEYCODE_ENTER, "tsbtns.def") &&
          !spaceConfirms(DIALOG_RETURN_OK, KEYCODE_ENTER, "ICM012.def") &&
          !spaceConfirms(DIALOG_RETURN_OK, KEYCODE_ENTER, "icm012Q.def"),
          "Space still swaps town heroes and advances the next stack on both placement bars");
    check(!gemSprite("../AH00_.def", RType_hero, 96, 64) &&
          !gemSprite("filetoolong1234.def", RType_hero, 96, 64),
          "configured pictures must fit one archive name without a path");
    if (modFile("Game Enhancement Mod", "gem_hota.pac")) {
        hero who = *gpGame->GetHero(eHeroGem);
        who.hero_class = eClassKnight;
        who.set_sex(eSexMale);
        who.id = THeroID(0);
        CSprite* named = mapHero(who, NULL);
        who.id = THeroID(1);
        CSprite* male = mapHero(who, NULL);
        who.id = THeroID(2);
        who.set_sex(eSexFemale);
        CSprite* female = mapHero(who, NULL);
        check(named && !stricmp(named->get_Name(), "AH01f_.def") &&
              male && !stricmp(male->get_Name(), "AH00f_.def") &&
              female && !stricmp(female->get_Name(), "AH00_.def"),
              "a personal sprite overrides the class, and a bad path or town sprite falls back to class and sex");
        who.id = eHeroNone;
        who.hero_class = kNumHeroClasses;
        check(mapHero(who, named) == named, "an unknown hero and class keep the normal hero picture");
        releaseMapHeroes();
        town city;
        city.townType = 0;
        city.set_mask(bitNumber[CASTLE_FORT_ID]);
        check(!stricmp(mapTown(city, "base"), "avcramf0.def"), "a fort uses its configured map picture");
        city.set_mask(bitNumber[CASTLE_CITADEL_ID]);
        check(!stricmp(mapTown(city, "base"), "AVCnecc0.def"), "a citadel can use a separate picture");
        city.set_mask(bitNumber[CASTLE_CASTLE_ID]);
        check(!strcmp(mapTown(city, "base"), "base"), "a castle keeps the normal picture");
    }
    if (modFile("Game Enhancement Mod", "gem_interface.pac"))
        check(!strcmp(attackChoiceIcon(), "icm003q.def") && !gemSprite("icm012q.def", RType_interface, 44, 36),
              "the alternate action button accepts its configured picture but rejects a wider tactics button");
    endScenario();
    check(!strcmp(attackChoiceIcon(), "icm003.def"), "the game without GEM keeps its own battle buttons");
}

static void checkTownUpgradeSwitch()
{
    using namespace Era;
    const struct { const char* text; bool enabled; } cases[] = {
        { "{}", true },
        { "{\"gem_plugin.modules.town_upgrades\":false}", false },
        { "{\"gem_plugin.modules.town_upgrades\":true}", true },
        { "{\"gem_plugin.modules.town_upgrades\":0}", false },
        { "{\"gem_plugin.modules.town_upgrades\":1}", true },
        { "{\"gem_plugin.modules.town_upgrades\":\" -000 \"}", false },
        { "{\"gem_plugin.modules.town_upgrades\":\"0x0\"}", true }
    };
    const int player = giCurPlayer;
    giCurPlayer = 0;
    playerData& p = gpGame->player[0];
    const bool human = p.isHuman, local = p.isLocal;
    const i32 gold = p.resources[GOLD];
    p.isHuman = p.isLocal = true;
    for (unsigned i = 0; i < sizeof(cases)/sizeof(cases[0]); ++i) {
        Maps::PlaceTexts texts(cases[i].text);
        check(beginScenario(true, i % 2 ? "gem_settings\ngem_scripts\n" : "gem_scripts\ngem_settings\n"),
              "load the town upgrade module with a local configuration");
        store(EnhancementOptions, 0, 2);
        const bool enabled = cases[i].enabled;
        ScreenControls bar = { TownScreen, 0, enhancements(), 800, 600, 16 };
        ScreenControlsResult buttons = {0};
        check(emit(bar, buttons) && buttons.count == int(enabled) &&
              (!enabled || !strcmp(buttons.items[0].name,"gem_town_upgrade_all")),
              "the town upgrade button respects the module switch");
        ScreenCommand press = {0};
        press.screen = TownScreen;
        press.device = InputLeft;
        press.heldA = press.down = true;
        press.role = TargetGarrisonSlot;
        press.enhancements = bar.enhancements;
        press.upgrades.units[0].target = eCreatureHalberdier;
        press.upgrades.units[0].count = 1;
        ScreenCommandResult click = {0}, release = {0};
        check(commandBy("gem_scripts", press, click) && click.action == (enabled ? RequestUpgrade : RequestNone) &&
              !click.prompt.kind && (click.selected[0] != 0) == enabled,
              "A-click cannot bypass the module switch");
        press.down = false;
        press.role = TargetButton;
        strcpy(press.button, "gem_town_upgrade_all");
        check(commandBy("gem_scripts", press, release) && release.action == (enabled ? RequestUpgrade : RequestNone) &&
              (release.prompt.kind == PromptQuestion) == enabled && (release.selected[0] != 0) == enabled,
              "a queued button release uses the current module switch");

        town city;
        city.id = 12;
        city.playerOwner = 0;
        city.townType = eTownCastle;
        city.occupyingHero = city.garrisonHero = eHeroNone;
        city.set_mask(bitNumber[HALL_CITY_ID] | bitNumber[DWELLING_0_ID] | bitNumber[DWELLING_0_UPG_ID]);
        armyGroup& home = city.get_army();
        home.Initialize();
        home.Add(eCreaturePikeman, 1, 0);
        const i32 cost = akCreatureTypeTraits[eCreatureHalberdier].cost[GOLD] -
                          akCreatureTypeTraits[eCreaturePikeman].cost[GOLD];
        p.resources[GOLD] = cost;
        check(cost > 0 && UpgradeChecks::buy(city, TargetGarrisonSlot, 0) == enabled &&
              home.armies[0] == (enabled ? eCreatureHalberdier : eCreaturePikeman) &&
              p.resources[GOLD] == (enabled ? 0 : cost) && enhancements() == 1,
              "only an active module upgrades troops and takes payment, preserving the saved preference");
        store(EnhancementOptions, 0, 1);
        press.enhancements = enhancements();
        ScreenCommandResult response = {0};
        check(commandBy("gem_scripts", press, response) && response.action == RequestNone,
              "the module cannot override a disabled game preference");
        endScenario();
    }
    p.isHuman = human;
    p.isLocal = local;
    p.resources[GOLD] = gold;
    giCurPlayer = player;
}

static void checkBuildingHints()
{
    using namespace Era;
    {
        Maps::PlaceTexts texts("{\"gem_plugin.modules.building_hints\":true}");
        check(beginScenario(true, "gem_fixes\n") && buildingHints(),
              "the building hints module allows town marks in a new game");
        heroWindow overview(0, 0, 800, 600, 0);
        for (int row = 0; row < 4; ++row) {
            const int first = OVERVIEW_ROW_FIRST_ID + row * OVERVIEW_ROW_STRIDE;
            iconWidget recruit(0, 0, 32, 32, first + OVERVIEW_TOWN_RECRUIT_FIRST_ID + 6, NULL, 77);
            overview.AddWidget(&recruit, APPEND_PRIORITY);
            recruit.status |= widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
            const int status = recruit.status;
            markOverviewTowns(overview, -1);
            check(recruit.Frame == 77 && recruit.status == status,
                  "hiding the construction mark leaves seventh-tier recruits visible and clickable");
            overview.RemoveWidget(&recruit);
        }
        endScenario();
        check(!buildingHints(), "town marks are off again on leaving GEM");
    }
    {
        Maps::PlaceTexts texts("{\"gem_plugin.modules.building_hints\":false}");
        check(beginScenario(true, "gem_fixes\n") && archRepairs() && !buildingHints(),
              "disabling building hints leaves the other GEM functions active");
        endScenario();
    }
    const char* values[] = { " -2147483648 ", "+3", "-0", "0x1", "3.0", "2147483648" };
    for (unsigned i = 0; i < sizeof(values)/sizeof(values[0]); ++i) {
        const std::string json = std::string("{\"gem_plugin.modules.building_hints\":\"") + values[i] + "\"}";
        Maps::PlaceTexts texts(json.c_str());
        check(beginScenario(true, "gem_fixes\n") && buildingHints() == (i < 2),
              "the building hint switch accepts only nonzero signed decimal integers in range");
        endScenario();
    }
}

static void checkArtifactLabels()
{
    using namespace Era;
    check(beginScenario(true, "gem_hints\ngem_settings\n") && handles(onArtifactDetails),
          "open the GEM artifact hint profile");
    check(!spaceConfirms(DIALOG_RETURN_OK, KEYCODE_ENTER, "iOkay.def"),
          "A profile with artifact hints alone keeps ordinary confirmation keys");
    hero* who = gpGame->GetHero(eHeroGem);
    hero saved = *who;
    who->initialize(eHeroGem);
    check(who->equip_artifact(eArtifactBlackshardOfTheDeadKnight, eArtifactSlotRightHand),
          "equip a weapon with three attack for the artifact comparison");
    store(EnhancementOptions, 0, 1 + 64);
    {
        Maps::PlaceTexts texts("{\"gem_plugin.artifact_hints.primary_skills\":{"
                               "\"text_format\":\"%s/%s/%s/%s\",\"increase_format\":\"up %d\","
                               "\"external_widget\":true,\"external_widget_font\":\"tiny.fnt\","
                               "\"place_below_text\":true}}");
        const std::string info = artifactDetails(eArtifactGreaterGnollsFlail, "Flail", who);
        ArtifactPopup popup(info.c_str());
        {
            ArtifactPopup nested("Another dialog");
            check(!ArtifactPopup::takeLabel() && !nested.m_extraHeight,
                  "a nested dialog does not inherit the artifact label or height");
        }
        check(info == "Flail\n\n" && popup.m_line == "4 up 1/0/0/0" && popup.m_below &&
              popup.m_font && !strcmp(popup.m_font, "tiny.fnt") && popup.m_extraHeight == 100 &&
              ArtifactPopup::takeLabel() == &popup && !ArtifactPopup::takeLabel(),
              "the separate lower label uses the selected font and the gain against the equipped weapon once");
    }
    {
        Maps::PlaceTexts texts("{\"gem_plugin.artifact_hints.primary_skills\":{"
                               "\"text_format\":\"%s/%s/%s/%s\",\"decrease_format\":\"down %d\","
                               "\"external_widget\":false,\"place_below_text\":false}}");
        hero* previous = g_dealHero;
        g_dealHero = who;
        const std::string info = artifactDetails(eArtifactCentaursAxe, "Axe");
        ArtifactPopup popup(info.c_str());
        check(info == "2/0/0/0\n\nAxe" && !ArtifactPopup::takeLabel() && popup.m_extraHeight == 100,
              "an unowned description shows only base skills after a market visit");
        hero other = *who;
        other.remove_artifact(eArtifactSlotRightHand);
        other.playerOwner = 5;
        check(artifactDetails(eArtifactCentaursAxe, "Axe", &other) == info &&
              artifactDetails(eArtifactCentaursAxe, "Axe", who) == "2 down -1/0/0/0\n\nAxe",
              "the selected exchange or kingdom row has its own comparison");
        const type_artifact axe(eArtifactCentaursAxe);
        Headless::silence();
        who->ViewArtifact(axe, 1);
        check(Headless::heard("2 down -1/0/0/0"), "the market visitor sees the worn weapon's difference");
        Headless::silence();
        other.ViewArtifact(axe, 1);
        check(Headless::heard("2/0/0/0") && !Headless::heard("down -1"),
              "an altar visitor never compares equipment with the last market visitor");
        Headless::silence();
        g_dealHero = &other;
        who->inspectArtifact(axe, 1);
        check(Headless::heard("2 down -1/0/0/0"), "switching back restores the correct comparison");
        Headless::silence();
        g_dealHero = previous;
    }
    {
        Maps::PlaceTexts texts("{\"gem_plugin.artifact_hints.primary_skills\":{"
                               "\"text_format\":\"%s/%s/%s/%s\",\"external_widget\":true,"
                               "\"external_widget_font\":\"../tiny.fnt\",\"place_below_text\":false}}");
        const std::string info = artifactDetails(eArtifactBlackshardOfTheDeadKnight, "Sword", who);
        ArtifactPopup popup(info.c_str());
        check(info == "\nSword" && popup.m_line == "3/0/0/0" && !popup.m_below &&
              popup.m_font && !strcmp(popup.m_font, "medfont.fnt"),
              "a weapon compared with itself has no changes and an invalid font uses the plugin default");
    }
    {
        hero titan = *who;
        titan.remove_artifact(eArtifactSlotRightHand);
        check(titan.equip_artifact(eArtifactTitansThunder,eArtifactSlotRightHand) &&
              titan.get_artifact(eArtifactSlotSpellbook).type == eArtifactSpellbook,
              "equipping Titan's Thunder really grants a spellbook");
        titan.remove_artifact(eArtifactSlotSpellbook);
        const int helm = akArtifactTraits[eArtifactHelmOfHeavenlyEnlightenment].m_allowableSlotMask;
        const int attack = titan.GetPrimarySkill(ePriSkillAttack);
        const std::string info = artifactDetails(eArtifactCentaursAxe, "Axe", &titan);
        check(info != "Axe" && titan.canReplaceArtifactInSlot(eArtifactTitansThunder,eArtifactSlotRightHand) &&
              !titan.canReplaceArtifactInSlot(eArtifactHelmOfHeavenlyEnlightenment,eArtifactSlotHead) &&
              titan.get_artifact(eArtifactSlotRightHand).type == eArtifactTitansThunder &&
              titan.get_artifact(eArtifactSlotSpellbook).type == eArtifactNone &&
              titan.getLockedSlotCount(helm) == 1 && titan.GetPrimarySkill(ePriSkillAttack) == attack,
              "a preview tests the vacated slots without granting a book or changing bonuses and locks");
    }
    store(EnhancementOptions, 0, 1 + 128);
    {
        check(who->equip_artifact(eArtifactRingOfLife, eArtifactSlotRightRing) &&
              who->add_to_backpack(eArtifactVialOfLifeblood, -1) &&
              who->add_to_backpack(eArtifactVialOfLifeblood, -1),
              "wear one recipe piece and carry two copies of another");
        const std::string info = artifactDetails(eArtifactRingOfLife, "Ring", who);
        ArtifactPopup recipe(info.c_str());
        check(recipe.m_extraHeight == 300 && !ArtifactPopup::takeLabel() &&
              info.find("(1/3)") != std::string::npos &&
              info.find(std::string(akArtifactTraits[eArtifactVialOfLifeblood].m_name)+" (2)") != std::string::npos,
              "a recipe counts the selected hero's worn and packed components separately");
        check(artifactDetails(eArtifactRingOfLife, "Ring", who, true) == "Ring" &&
              artifactDetails(eArtifactRingOfLife, "Ring") == "Ring",
              "the combination prompt and a context without a hero omit ownership colors");
    }
    *who = saved;
    endScenario();
}

static void checkMapHover()
{
    using namespace Era;
    advManager view;
    searchArray paths;
    advManager* previousMap = gpAdvManager;
    gpAdvManager = &view;
    searchArray* previous = gpSearchArray;
    playerData* current = gpCurPlayer;
    gpSearchArray = &paths;
    gpCurPlayer = gpGame->GetLocalPlayer();
    const THeroID selected = gpCurPlayer->currHero;
    gpCurPlayer->currHero = eHeroGem;
    hero* who = gpGame->GetHero(eHeroGem);
    const hero saved = *who;
    who->initialize(eHeroGem);
    who->playerOwner = gpGame->GetLocalPlayerGamePos();
    who->mapX = who->mapY = 2;
    who->mapZ = 0;
    who->currMobility = 100;
    strcpy(who->name, "Gem");
    paths.SeedPosition(who, who->get_location(), who->get_location(), 0, false, const_normal_search, 100, false);
    view.seedingValid = view.fullySeeded = 1;
    view.last_map_hover = type_point(2, 3, 0);
    pathCell* dest = paths.get_cell(view.last_map_hover, false);
    dest->visited = 1;
    dest->cost = 100;
    message key;
    key.id = MESSAGE_KEY_DOWN;
    key.codeX = KEYCODE_ALT;
    unsigned short& bits = *GetMapExtraPtr(2, 3, 0);
    const unsigned short oldBits = bits;
    const int viewer = gpGame->GetLocalPlayerGamePos();
    bits = MAP_EXTRA_MONSTER | (1 << ((viewer + 1) % kNumPlayers));
    check(!changePathHint(key, false, view.last_map_hover), "Alt cannot inspect a square only another player sees");
    key.id = MESSAGE_KEY_UP;
    check(!changePathHint(key, false, view.last_map_hover), "Releasing Alt cannot reveal a hidden object");
    bits |= 1 << viewer;
    key.id = MESSAGE_KEY_DOWN;
    check(!changePathHint(key, true, view.last_map_hover) && !pathHint(view), "Chat keeps the Alt status line off");
    check(changePathHint(key, false, view.last_map_hover) && pathHint(view) && !strcmp(gText, "Gem spends 100 leaving 0"),
          "Pressing Alt on a reachable map square includes a zero movement balance");
    dest->cost = 101;
    check(pathHint(view) && !strcmp(gText, "Gem needs 101"), "A longer route shows only its price");
    dest->visited = 0;
    check(pathHint(view) && !strcmp(gText, "No path for Gem"), "Alt distinguishes unreachable squares");
    view.last_map_hover = who->get_location();
    check(!pathHint(view), "The selected hero keeps the original hover text");
    view.last_map_hover = type_point(2, 3, 0);
    key.id = MESSAGE_KEY_UP;
    check(changePathHint(key, false, view.last_map_hover) && !pathHint(view), "Releasing Alt restores the object text without a mouse move");
    bits = oldBits;

    const i32 gold = gpCurPlayer->resources[GOLD];
    const char* name = gResourceNames[GOLD];
    gResourceNames[GOLD] = "Gold";
    gpCurPlayer->resources[GOLD] = 9999;
    check(resourceHint(TResourceDisplay::GOLD_ICON_ID) && !strcmp(gText, "{Gold}: 9999"),
          "The adventure resource icon shows its full four-digit balance");
    gpCurPlayer->resources[GOLD] = 1000123;
    check(resourceHint(TResourceDisplay::GOLD_ID) && !strcmp(gText, "{Gold}: 1 000 123") &&
          !resourceHint(TResourceDisplay::DAY_ID), "A resource hover expands millions and leaves the date alone");
    gResourceNames[GOLD] = name;
    gpCurPlayer->resources[GOLD] = gold;
    *who = saved;
    gpCurPlayer->currHero = selected;
    gpCurPlayer = current;
    gpSearchArray = previous;
    gpAdvManager = previousMap;
}

static void checkEnhancementTexts()
{
    using namespace Era;
    Maps::PlaceTexts texts("{\"gem_settings.town_menu.dlg_run_bttn\":\"84\","
                           "\"gem_plugin.town_upgrade.free\":\"No charge\","
                           "\"gem_plugin.adventure_hints.creature_format\":\"%s: %s %% %n\","
                           "\"gem_plugin.adventure_hints.visited_format\":\"Here %s\","
                           "\"gem_plugin.adventure_hints.not_visited_format\":\"Away %s\","
                           "\"gem_plugin.adventure_map_dlg.pathfinder_hints.enough\":\"%s spends %d leaving %d\","
                           "\"gem_plugin.adventure_map_dlg.pathfinder_hints.not_enough\":\"%s needs %d\","
                           "\"gem_plugin.adventure_map_dlg.pathfinder_hints.cannot_reach\":\"No path for %s\","
                           "\"era.locale.thousand_separator\":\" \","
                           "\"gem_plugin.adventure_map_dlg.pathfinder_hints.movepoints_left\":\" [%d of %d]\","
                           "\"gem_plugin.town_upgrade.resource\":\"Pay %d of resource %d\"}");
    check(beginScenario(true, "gem_town\ngem_scripts\ngem_settings\ngem_fixes\n") && handles(onScreenCommand), "open the GEM town menu profile");
    ScreenCommand press = {0};
    press.screen = TownScreen;
    press.down = true;
    screenKey(press, 'T');
    ScreenCommandResult changed = {0}, previous = {0};
    check(press.key == PressT && press.townShortcut && commandBy("gem_town", press, changed) &&
          changed.action == RequestPanel && changed.panel == OpenTownMenu,
          "the town menu accepts the virtual key in the common language folder");
    screenKey(press, 0xc0);
    check(press.key == PressTilde && !press.townShortcut &&
          commandBy("gem_town", press, previous) && previous.action == RequestNone,
          "a reassigned town shortcut leaves the previous tilde key free");
    ScreenCommand upgrade = {0};
    upgrade.screen = TownScreen;
    upgrade.role = TargetButton;
    upgrade.device = InputLeft;
    strcpy(upgrade.button, "gem_town_upgrade_all");
    upgrade.enhancements = 1;
    upgrade.upgrades.units[0].target = 1;
    upgrade.upgrades.units[0].count = 1;
    ScreenCommandResult noCharge = {0}, paid = {0};
    check(commandBy("gem_scripts", upgrade, noCharge) && noCharge.prompt.kind == PromptQuestion &&
          strstr(noCharge.prompt.text, "No charge"),
          "the upgrade button reads the free price from GEM");
    upgrade.upgrades.wallet.resources[6] = upgrade.upgrades.units[0].price[6] = 125;
    check(commandBy("gem_scripts", upgrade, paid) && paid.prompt.kind == PromptQuestion &&
          strstr(paid.prompt.text, "Pay 125 of resource 6"),
          "the upgrade button fills the amount and resource in the selected order");

    check(mapHint(MonsterHint, "lots", "Pikemen") == "lots: Pikemen % %n" &&
          mapHint(VisitedHint, "Y") == "Here Y" && mapHint(UnvisitedHint, "N") == "Away N",
          "Alt labels format monsters and both visit states without evaluating arbitrary conversions");
    recallEnhancements();
    hero* who = gpGame->GetHero(THeroID(0));
    const signed char owner = who->playerOwner;
    who->playerOwner = gpGame->GetLocalPlayerGamePos();
    char name[96] = "Orrin";
    addSteps(name, sizeof(name), 0);
    const std::string expected = "Orrin [" + numberText(who->currMobility) + " of " + numberText(who->maxMobility) + "]";
    check(expected == name, "GEM adds both movement values to the local hero name using the selected language");
    strcpy(name, "Orrin");
    addSteps(name, 6, 0);
    check(!strcmp(name, "Orrin"), "a short hover line keeps the name without a partial movement suffix");
    who->playerOwner = owner;
    checkMapHover();
    endScenario();
    check(!resourceHint(TResourceDisplay::GOLD_ID), "Without GEM the original resource hover stays in use");
}

static void checkLanguage()
{
    // The launcher stages all mods. A hero template owned by an optional
    // script must never enter the global startup table just by being present.
    CreateDirectoryA("Mods", NULL);
    CreateDirectoryA("Mods\\Advanced Classes Mod", NULL);
    CreateDirectoryA("Mods\\Advanced Classes Mod\\Lang", NULL);
    const char* templates = "Mods\\Advanced Classes Mod\\Lang\\heroesStartingParameters.json";
    const bool created = GetFileAttributesA(templates) == (DWORD)-1;
    if (created)
        check(Era::replaceFile(templates, "{\"era.heroes.3.sskills.0.type\":5}"), "stage optional hero templates");
    Era::reloadPlaceTexts();
    check(!Era::hasModText("era.heroes.3.sskills.0.type"), "Advanced Classes owns its starting hero templates");
    if (created)
        DeleteFileA(templates);
    CreateDirectoryA("Mods\\WoG", NULL);
    CreateDirectoryA("Mods\\WoG\\Lang", NULL);
    CreateDirectoryA("Mods\\WoG Scripts", NULL);
    CreateDirectoryA("Mods\\WoG Scripts\\Lang", NULL);
    CreateDirectoryA("Mods\\WoG\\Data", NULL);
    CreateDirectoryA("Mods\\WoG\\Data\\zvs", NULL);
    CreateDirectoryA("Mods\\WoG\\Data\\zvs\\Lib1.res", NULL);
    const char* native = "Mods\\WoG\\Data\\zvs\\Lib1.res\\txtres.txt";
    const bool ownTable = GetFileAttributesA(native) == (DWORD)-1;
    if (ownTable)
        check(Era::replaceFile(native, "\r\n\"A new \"\"name\"\"\"\r\nCastle\r\n"), "install the native dialog texts");
    const char* base = "Mods\\WoG\\Lang\\locale-check.json";
    const char* scripts = "Mods\\WoG Scripts\\Lang\\locale-check.json";
    check(Era::replaceFile(base, "{\"localeCheck.page\":\"WoG\",\"localeCheck.group\":\"base\",\"localeCheck.images\":false}") &&
          Era::replaceFile(scripts, "{\"localeCheck.page\":\"Scripts\",\"localeCheck.images\":true,\"wnd.fonts.med_font\":\"tiny.fnt\","
                                    "\"wnd.fonts.small_font\":\"noface.fnt\",\"wnd.fonts.big_font\":\"../tiny.fnt\","
                                    "\"wnd.dlg_wog_options.intro_font\":\"game.pal\"}"), "install overlapping mod texts");
    Era::reloadPlaceTexts();
    check(!strcmp(Era::modText("localeCheck.page"), "Scripts") && !strcmp(Era::modText("localeCheck.group"), "base"),
          "WoG Scripts replaces the option page name and keeps the remaining WoG texts");
    check(Era::modNumber("localeCheck.images", -1) == 1 &&
          Era::modNumber("localeCheck.images", -1, "wog scripts") == 0,
          "an inactive mod leaves a setting to the next mounted source");
    const char* caption = Era::dialogText(1, "Castle");
    if (ownTable) {
        check(!strcmp(caption, "A new \"name\"") && !strcmp(Era::dialogText(2, ""), "Castle") &&
              !strcmp(Era::dialogText(84, "OK"), "OK"), "native dialog table keeps its numbering and quoted text");
        DeleteFileA(native);
    }
    const char* chosen = Era::dialogFont(Era::MediumFont);
    check(!strcmp(chosen, "tiny.fnt") && !strcmp(Era::dialogFont(Era::SmallFont), "smalfont.fnt") &&
          !strcmp(Era::dialogFont(Era::BigFont), "bigfont2.fnt") &&
          !strcmp(Era::dialogFont(Era::OptionsIntroFont), "bigfont2.fnt"),
          "WoG windows use a translated font and ignore unavailable, nested and non-font files");
    DeleteFileA(scripts);
    DeleteFileA(base);
    Era::reloadPlaceTexts();
    if (ownTable)
        check(!strcmp(caption, "A new \"name\"") && !strcmp(Era::dialogText(1, "Castle"), "Castle"),
              "changing the native dialog table restores original labels and retains old pointers");
    check(!strcmp(Era::dialogFont(Era::MediumFont), "medfont2.fnt") && !strcmp(chosen, "tiny.fnt"),
          "a language change restores the default face without invalidating the open window");
    if (Era::keptNumber("CodePage", -1) == -1)
        check(Era::modCodePage() == GetACP(), "before choosing a language the system code page applies");
    {
        Maps::PlaceTexts pictures(
            "{\"RMG.text.missingObjectResources\":\"Custom intro\","
            "\"RMG.objectGeneration.17.1.properties\":["
            "\"wrongid.def 101111111111111111111111111111111111111111111111 "
            "010000000000000000000000000000000000000000000000 111111111 000000011 17 2 0 0\"],"
            "\"RMG.extra.properties\":["
            "\"CheckNew.def 101111111111111111111111111111111111111111111111 "
            "010000000000000000000000000000000000000000000000 111111111 000000011 17 1 0 0\","
            "\"CHECKNEW.DEF 101111111111111111111111111111111111111111111111 "
            "010000000000000000000000000000000000000000000000 111111111 000000011 17 2 0 0\"]}");
        const std::string missing = Era::missingObjectResources();
        check(missing.find("Custom intro") == 0 && missing.find("checknew.def\r\nchecknew.msk") != std::string::npos &&
              missing.find("checknew.def") == missing.rfind("checknew.def") && missing.find("wrongid") == std::string::npos,
              "check added pictures and masks once each, skipping properties under the wrong object key");
    }
    const std::string code = Era::modLanguage();
    const std::string folder = "Lang\\" + code;
    const std::string file = folder + "\\locale-check.json";
    Maps::PlaceTexts common("{\"localeCheck\":{\"common\":\"base\",\"title\":\"common\","
                      "\"rows\":[\"fallback\",null,\"null\"]},"
                      "\"era.locale.list\":{\"xx.name\":\"Unknown\",\"aa.name\":\"\","
                      "\"da.alternative\":\"test_locale\",\"test_locale.name\":\"Test\","
                      "\"test_locale.codepage\":-1,\"am.name\":\"Same page\"},"
                      "\"RMG.objectGeneration.89.7.name\":\"common name\","
                      "\"RMG.objectGeneration.89.enabled\":false}");
    int number = 0;
    check(Era::parseModNumber(" \t010 \r", number) && number == 10 &&
          Era::parseModNumber("-2147483648", number) && number == INT_MIN &&
          Era::parseModNumber("2147483647", number) && number == INT_MAX,
          "signed settings accept whitespace and use decimal for leading zeroes");
    check(!Era::parseModNumber("-2147483649", number) && !Era::parseModNumber("2147483648", number) &&
          !Era::parseModNumber("", number) && !Era::parseModNumber("2px", number) && number == INT_MAX,
          "out of range and incomplete settings preserve the fallback");
    const std::vector<Era::ModLanguage> choices = Era::modLanguages();
    bool alternate = false, current = false, invalidChoice = false;
    for (int i = 0; i < choices.size(); ++i) {
        if (choices[i].code == "test_locale")
            alternate = choices[i].page == 1252 && choices[i].name == "Test";
        if (choices[i].code == "am")
            current = choices[i].page == Era::modCodePage();
        if (choices[i].code == "xx" || choices[i].code == "aa" || choices[i].code == "da")
            invalidChoice = true;
    }
    check(alternate && current && !invalidChoice,
          "the menu keeps named ISO languages and derives code pages from the codes before folder substitution");
    int enabled = 1;
    check(Era::placeNumber(89, -1, "enabled", enabled) && !enabled, "a boolean setting for the whole type");
    CreateDirectoryA(folder.c_str(), NULL);
    check(Era::replaceFile(file.c_str(), "{\"localeCheck.title\":\"first\","
                           "\"wnd.level_up_dlg.skip_hint\":\"Let the computer choose\","
                           "\"wnd.combat.show_killed\":\", lost: %s\","
                           "\"wnd.dlg_town.hms_button.enabled\":false,"
                           "\"wnd.dlg_town.hms_button.hint\":\"Arrange a meeting\","
                           "\"choose_attack_type.hint.none\":\"Change the order\","
                           "\"choose_attack_type.rmc.none\":\"Choose another action\","
                           "\"localeCheck.rows\":[null,null,\"\\r\\n\\t\\b\\f\\'\"],"
                           "\"RMG.objectGeneration.89.7.name\":\"selected name\"}"), "install the selected texts");
    Era::reloadPlaceTexts();
    const std::string longName(850, 'X');
    check(Era::fillText("%s: %s %s %s %s", longName, "1", "2", "3", "4") == longName + ": 1 2 3 4",
          "a four-creature dwelling prompt keeps a long translated name and all four unit names");
    const char* old = Era::modText("localeCheck.title");
    check(Era::fillText(Era::modText("wnd.combat.show_killed"), "3-9") == ", lost: 3-9",
          "the combat translation supplies its own punctuation around the casualty range");
    const char* skip = Era::skipHint();
    check(!strcmp(skip, "Let the computer choose") &&
          !Era::modNumber("wnd.dlg_town.hms_button.enabled", 1) &&
          !strcmp(Era::modText("wnd.dlg_town.hms_button.hint"), "Arrange a meeting"),
          "the selected language supplies the shared level hint and the town exchange button settings");
    check(!strcmp(Era::attackChoiceText(false), "Change the order") &&
          !strcmp(Era::attackChoiceText(true), "Choose another action"),
          "the alternate action button uses both texts from the selected language");
    check(!strcmp(old, "first") && Era::translatedText("localeCheck.title") == old &&
          !strcmp(Era::modText("localeCheck.common"), "base") && !Era::translatedText("localeCheck.common") &&
          !strcmp(Era::placeName(89, 7), "selected name"),
          "places and windows prefer selected texts, the script callback only sees translations");
    check(!strcmp(Era::modText("localeCheck.rows.0"), "fallback") && !Era::hasModText("localeCheck.rows.1") &&
          !strcmp(Era::modText("localeCheck.rows.2"), "\r\n\t\b\f'"),
          "a null element leaves a hole and escaped characters remain in the next element");
    check(Era::replaceFile(file.c_str(), "{\"localeCheck.title\":\"second\","
                           "\"wnd.level_up_dlg.skip_hint\":\"Automatic level-ups\"}"), "replace a translation");
    Era::reloadPlaceTexts();
    check(!strcmp(skip, "Let the computer choose") && !strcmp(Era::skipHint(), "Automatic level-ups"),
          "a new Commander or hero level dialog reads the new hint and the open one keeps the first");
    check(!strcmp(old, "first") && !strcmp(Era::modText("localeCheck.title"), "second") &&
          !strcmp(Era::placeName(89, 7), "common name") && !strcmp(Era::modText("localeCheck.rows.2"), "null"),
          "reloading retains old pointers and detects both changed and removed keys");
    DeleteFileA(file.c_str());
    RemoveDirectoryA(folder.c_str());
    Era::reloadPlaceTexts();
    check(!strcmp(Era::modText("localeCheck.title"), "common") && !Era::translatedText("localeCheck.title"),
          "use common texts again when the language file is removed");
    Era::ModLanguage invalid;
    invalid.code = "..";
    invalid.page = 1251;
    check(!Era::setModLanguage(invalid) && Era::modLanguage() == code, "reject a language outside Lang");
    gbRemoteOn = 1;
    Era::ModLanguage other;
    other.code = code == "en" ? "ru" : "en";
    other.page = 1251;
    check(!Era::installed() && !Era::setModLanguage(other) && Era::modLanguage() == code &&
          !strcmp(Era::placeText(89, 7, "name", "regular"), "regular"),
          "the network game ignores ERA languages and map texts");
    gbRemoteOn = 0;
    check(!Era::startAgain(), "an ordinary exit does not restart the game");
    checkExports();
    checkObjectExport();
    checkDwellingSaves();
    checkTableOverrides();
    checkObjectSounds();
    checkEnhancementTexts();
    checkArtifactLabels();
    checkBuildingHints();
    checkTownUpgradeSwitch();
    checkEnhancementPictures();
}

static void checkExports()
{
    using namespace Era;
    Maps::PlaceTexts limits("{\"era.locale.dlg.maximumId.spells\":2,\"era.configExport.maximumId.spells\":1,"
                       "\"era.configExport.menu\":\"new caption\",\"era.locale.dlg.export.menu\":\"old caption\","
                       "\"localeCheck.unicode\":\"\\u0410\\u00e9\"}");
    ConfigurationExport table;
    ExportRecord& spell = table.record(ExportSpells, 1);
    spell.text("era.spells.1.name", "A \"B\"\\C\nD\x01");
    spell.text("era.spells.1.shortName", modText("localeCheck.unicode"));
    const char* descriptions[] = { "one", NULL, "two" };
    spell.descriptions("era.spells.1.description", descriptions, 3);
    spell.text("era.spells.1.soundName", "spell.wav", true);
    int costs[] = { 7, 4, 3, 0 };
    spell.numbers("era.spells.1.manaCost", costs, 4);
    ExportRecord& extra = table.record(ExportSpells, 2);
    extra.number("era.spells.2.level", 4);
    table.record(ExportObjects, 3, 88).number("RMG.objectGeneration.88.3.value", 1500, true);
    ExportOptions options(true);
    ExportCounts counts = table.counts(ExportSpells, options);
    check(!strcmp(exportCaption("menu"), "new caption") && counts.count[ExportOriginal] == 1 &&
          !counts.count[ExportMods] && counts.count[ExportText] == 1 && counts.count[ExportData] == 2,
          "translation export counts both data sources even when only text is selected");
    std::vector<ExportFile> files = table.files(options);
    check(files.size() == 1 && files[0].name == modLanguage() + "\\SpellText.json" &&
          files[0].json.find("\"1\": {") != std::string::npos &&
          files[0].json.find("\"description\": [\"one\", null, \"two\"]") != std::string::npos &&
          files[0].json.find("A \\\"B\\\"\\\\C\\nD\\u0001") != std::string::npos &&
          files[0].json.find("spell.wav") == std::string::npos &&
          (modCodePage() != 1251 || files[0].json.find("\xd0\x90") != std::string::npos) &&
          (modCodePage() != 1252 || files[0].json.find("\xc3\xa9") != std::string::npos),
          "write nested UTF-8 JSON with escaped text, numeric keys and arrays");
    options.selected[ExportSpells][ExportData] = true;
    options.selected[ExportSpells][ExportMods] = false;
    counts = table.counts(ExportSpells, options);
    check(counts.count[ExportOriginal] == 1 && counts.count[ExportMods] == 1 &&
          counts.count[ExportText] == 1 && counts.count[ExportData] == 1,
          "the content counts follow the ID range, a mixed record counts once");
    files = table.files(options);
    check(files.size() == 2 && files[1].name == "Data\\SpellData.json" &&
          files[1].json.find("spell.wav") != std::string::npos &&
          files[1].json.find("[7, 4, 3, 0]") != std::string::npos && files[1].json.find("level") == std::string::npos,
          "resource names are data, and a mod ID is outside the configured original range");
    options.selected[ExportObjects][ExportData] = true;
    check(table.files(options).size() == 2, "ignore default generation settings");
    options.ignoreDefaults = false;
    options.merge = true;
    files = table.files(options);
    check(files.size() == 2 && files[0].json.find("1500") != std::string::npos &&
          files[1].name == "Combined\\" + modLanguage() + "\\Spell.json" &&
          files[1].json.find("spell.wav") != std::string::npos && files[1].json.find("two") != std::string::npos,
          "the combined export keeps the selected fields together");
    std::string failed;
    gbRemoteOn = 1;
    check(!saveExports(files, failed), "the export cannot write in a network game");
    gbRemoteOn = 0;
    std::string saved;
    check(files.size() == 2 && saveExports(files, failed) && failed.empty() &&
          Era::readFile((exportDirectory() + "\\" + files[1].name).c_str(), saved) && saved == files[1].json,
          "save under Runtime\\Exports and read back the complete file");
    if (!saved.empty()) {
        Maps::PlaceTexts readBack(saved.c_str());
        check(!strcmp(modText("era.spells.1.name"), "A \"B\"\\C\nD\x01") &&
              !hasModText("era.spells.1.description.1") && !strcmp(modText("era.spells.1.description.2"), "two") &&
              modNumber("era.spells.1.manaCost.2", -1) == 3,
              "reloading the exported file preserves escaped text, sparse descriptions and mastery costs");
    }
    for (int i = 0; i < files.size(); ++i)
        DeleteFileA((exportDirectory() + "\\" + files[i].name).c_str());
    options.selected[ExportObjects][ExportData] = false;
    options.selected[ExportSpells][ExportOriginal] = false;
    check(table.files(options).empty(), "an empty selection makes no files");
}

static void checkBankPrizes()
{
    using namespace Era;
    NewmapCell bank;
    bank.type = CREATURE_BANK;
    bank.objectIndex = 0;
    bank.creature_bank_info.index = 4095;
    type_creature_bank record;
    rollBankPrizes(record, 0, 0, 4096);
    rollBankPrizes(record, 0, 4, 4095);
    rollBankPrizes(record, -1, 0, 4095);
    check(record.artifacts.empty() && !bankPicture(bank), "reject an invalid bank slot, kind or prize state");
    rollBankPrizes(record, 0, 0, 4095);
    const char* picture = bankPicture(bank);
    check(picture && !strcmp(picture, "AVXbnk20.def") && record.artifacts.size() == 2 &&
          record.artifacts[0] == 6 && record.artifacts[1] == 8,
          "the final bank slot keeps the picture and fixed artifacts of its rolled state");
    {
        TGzFile file("bank-prizes.gz", "wb6");
        check(saveState(&file), "save the selected creature bank prizes");
    }
    rollBankPrizes(record, 0, 1, 4095);
    check(!bankPicture(bank), "replenishment can choose a state with no additional prizes");
    {
        TGzFile file("bank-prizes.gz", "rb");
        check(loadState(&file) && bankPicture(bank), "recover the selected bank state after loading");
    }
    DeleteFileA("bank-prizes.gz");
    hero winner;
    winner.mana = 996;
    winner.moraleBonus = winner.luckBonus = 0;
    winner.clear_spellbook();
    winner.setPlace(eArtifactSlotSpellbook, type_artifact(eArtifactSpellbook));
    winner.SSLevel[eSecSkillWisdom] = eMasteryExpert;
    winner.SetPrimarySkill(0, 15);
    winner.SetPrimarySkill(1, 1);
    winner.SetPrimarySkill(2, 0);
    winner.SetPrimarySkill(3, 0);
    const type_point at(1, 1, 0);
    bank.creature_bank_info.empty = 1;
    BankPrizes empty(winner, bank, at);
    check(winner.mana == 996 && !winner.luckBonus && !winner.is_in_spellbook(eSpellMagicBolt),
          "the empty bank yields nothing");
    bank.creature_bank_info.empty = 0;
    BankPrizes loot(winner, bank, at);
    check(!loot.bars(), "a bank cannot award Mithril when the resource is disabled");
    check(winner.mana == 999 && winner.luckBonus == 3 && winner.moraleBonus == -3 &&
          winner.GetStoredPrimarySkill(0) == 17 && (winner.GetStoredPrimarySkill(1) & 255) == 252 &&
          winner.is_in_spellbook(eSpellMagicBolt) && winner.is_in_spellbook(eSpellIceRay),
          "victory limits the skill and spell-point gains and teaches the selected spells");
    gbRemoteOn = 1;
    type_creature_bank plain;
    rollBankPrizes(plain, 0, 0, 4095);
    BankPrizes disabled(winner, bank, at);
    check(!bankPicture(bank) && plain.artifacts.empty() && winner.luckBonus == 3,
          "network play ignores rolled prizes, bank pictures and fixed artifacts");
    gbRemoteOn = 0;
    bool disabledSpells[kNumSpells];
    memcpy(disabledSpells, gpGame->m_spellDisabledInfo, sizeof(disabledSpells));
    int i;
    for (i = 0; i < kNumSpells; ++i)
        gpGame->m_spellDisabledInfo[i] = i >= 4;
    g_generationRandom.seed(1);
    rollBankPrizes(record, 0, 2, 4095);
    winner.clear_spellbook();
    BankPrizes filtered(winner, bank, at);
    check(winner.is_in_spellbook(SpellID(0)) && !winner.is_in_spellbook(SpellID(1)) &&
          !winner.is_in_spellbook(SpellID(2)) && !winner.is_in_spellbook(SpellID(3)),
          "random prizes apply all three spell masks");
    gpGame->m_spellDisabledInfo[0] = true;
    rollBankPrizes(record, 0, 2, 4095);
    winner.clear_spellbook();
    BankPrizes none(winner, bank, at);
    check(!winner.is_in_spellbook(SpellID(0)), "a disabled spell stays out of the random draw");
    check(g_generationRandom.next() == 41, "bank spell draws leave the RMG plugin's random sequence alone");
    g_generationRandom.seed(1);
    memcpy(gpGame->m_spellDisabledInfo, disabledSpells, sizeof(disabledSpells));
    rollBankPrizes(record, 0, 1, 4095);
}

static void checkTableOverrides()
{
    using namespace Era;
    Era::endScenario();
    type_creature_bank_traits& bank = bankTraits(0);
    bank.m_name = "Original bank";
    bank.m_levels[0].m_guards.Initialize();
    bank.m_levels[0].m_resources[GOLD] = 100;
    bankTraits(const_dragon_bank).m_name = "Dragon Utopia";
    const int single = gCreatureGenerator1Types[4], four = gCreatureGenerator4Types[1][3];
    const int price = akArtifactTraits[0].m_cost;
    const int slot = akArtifactTraits[0].m_allowableSlotMask;
    const TCreatureType reward = bank.m_levels[1].m_rewardCreature;
    const THeroTraits other = akHeroTraits[1];
    const THeroTraits hero = akHeroTraits[0];
    const char* biography = gHeroBio[0];
    const TSpellTraits spell = akSpellTraits[0];
    const std::string folder = "Lang\\" + modLanguage();
    const std::string file = folder + "\\tables-check.json";
    CreateDirectoryA(folder.c_str(), NULL);
    check(replaceFile(file.c_str(),
          "{\"RMG.objectGeneration.16.0\":{\"name\":\"Checked bank\","
          "\"text\":{\"visit\":\"Only %s today?\",\"plundered\":\"Already gone.\","
          "\"victory\":\"Defeated %s with 100%% success. Found %s.\"},"
          "\"troopPlacement.defenders.0\":14,\"states.0\":{\"chance\":50,\"upgrade\":15,"
          "\"customDef\":\"AVXbnk20.def\",\"artifactIds\":[6,-1,8],"
          "\"luck\":8,\"morale\":-7,\"spellPoints\":25,\"skills.primary\":[2,255],"
          "\"spells\":[{\"id\":15},{\"id\":15},{\"id\":16},{\"id\":999}],"
          "\"guardians\":{\"type\":[2,3],\"count\":[6,7]},\"resources.7\":13,\"resources.6\":2400,"
          "\"artifactTypeCounts\":[1,2,3,4],\"creatureRewardType\":4,\"creatureRewardCount\":5}},"
          "\"RMG.objectGeneration.16.0.states.1.creatureRewardType\":149,"
          "\"RMG.objectGeneration.16.0.states.2.spells.0.bits\":{\"schools\":1,\"levels\":2,\"flags\":1},"
          "\"RMG.objectGeneration.25.0.text.visit\":\"Enter the Dragon Utopia?\","
          "\"RMG.objectGeneration.85.0.text.victory\":\"Won %s and found %s.\","
          "\"RMG.objectGeneration.25.0.name\":\"Dragon test\","
          "\"RMG.objectGeneration.17.4.creatures\":[3],\"RMG.objectGeneration.20.1.creatures\":[4,5,6,-1],"
          "\"RMG.objectGeneration.17.301\":{\"creatures\":[9],\"name\":\"New dwelling\"},"
          "\"RMG.objectGeneration.20.32767\":{\"creatures\":[2,4,8,-1],\"name\":\"High dwelling\"},"
          "\"RMG.objectGeneration.17.301.density\":22,\"RMG.objectGeneration.17.301.frame\":4,"
          "\"RMG.objectGeneration.20.32767.image\":\"sample.def\",\"RMG.objectGeneration.20.32767.imageFrame\":6,"
          "\"RMG.objectGeneration.16.303\":{\"name\":\"The Lookout\",\"density\":14,\"value\":1350,"
          "\"troopPlacement.defenders.0\":13,\"states.0\":{\"chance\":100,\"guardians.type\":[2],"
          "\"guardians.count\":[30],\"resources.6\":1450,\"luck\":2},\"properties\":["
          "\"avblktwr.def 101111111111111111111111111111111111111111111111 "
          "010000000000000000000000000000000000000000000000 111111111 000000011 16 303 0 0\"]},"
          "\"RMG.objectGeneration.16.304\":{\"name\":\"Missing guards\",\"states.0.chance\":100},"
          "\"RMG.objectGeneration.16.305.states.0.guardians\":{\"type\":[2,-1,3],\"count\":[1,0,2]},"
          "\"RMG.objectGeneration.16.306.states.0.guardians\":{\"type\":[2],\"count\":[1,2]},"
          "\"RMG.objectGeneration.16.307.states.0.guardians\":{\"type\":[2,3],\"count\":[1]},"
          "\"RMG.objectGeneration.17.301.properties\":["
          "\"avblktwr.def 101111111111111111111111111111111111111111111111 "
          "010000000000000000000000000000000000000000000000 111111111 000000011 17 301 0 0\"],"
          "\"RMG.objectGeneration.20.32767.properties\":["
          "\"avblktgr.def 101111111111111111111111111111111111111111111111 "
          "010000000000000000000000000000000000000000000000 111111111 000000011 20 32767 0 0\"],"
          "\"RMG.objectGeneration.17.32768.creatures\":[7],"
          "\"era\":{"
          "\"artifacts.0\":{\"name\":\"Checked artifact\",\"position\":999,\"cost\":1666},"
          "\"monsters.0.name.description\":\"Older spelling\","
          "\"objects.7\":\"Checked object\","
          "\"dwellings1.4\":\"Checked dwelling\","
          "\"towns.-1\":{\"name\":\"Generic\",\"buildings.17.name\":\"Generic special\"},"
          "\"towns.0\":{\"buildings.15.name\":\"Checked silo\",\"dwellings.2.description\":\"Training\","
          "\"buildings.16.description\":\"Checked smith\"},"
          "\"heroes.0\":{\"name\":\"Checked hero\",\"biography\":\"Checked story\","
          "\"heroClass\":-1,\"smallPortrait\":\"abc.pcx\","
          "\"hasSpellbook\":true,\"startingSpell\":3,\"armyType\":[2,3,4],"
          "\"creatureAmount.0\":{\"lowAmount\":12,\"highAmount\":33},"
          "\"sskills.1\":{\"type\":11,\"level\":2},\"specialty.short\":\"Subject\"},"
          "\"heroes.1.armyType\":[-1,146,149],\"heroes.2.armyType.1\":147,"
          "\"spells.0.flags\":1,\"spells.0.level\":1,\"spells.0.school\":1,"
          "\"spells.1\":{\"flags\":2,\"level\":1,\"school\":1},"
          "\"spells.2\":{\"flags\":1,\"level\":2,\"school\":1},"
          "\"spells.3\":{\"flags\":1,\"level\":1,\"school\":2},"
          "\"spells.0\":{\"name\":\"Checked spell\",\"animationIndex\":4294967295,\"manaCost\":[5,4,3,2],\"description.3\":\"Expert\"},"
          "\"secondarySkills.0.description.2\":\"Checked skill\"}}"),
          "install startup settings and names in the selected language");
    reloadPlaceTexts();
    Headless::allowReports = true;
    loadTableOverrides();
    Headless::allowReports = false;
    check(bankTraits(const_dragon_bank).m_name == "Dragon test" &&
          bankOf(DERELICT_SHIP, 0) == const_derelict_bank && bankObject(const_shipwreck_bank) == SHIPWRECK &&
          bankOf(SEPULCHER, 0) == const_sepulcher_bank,
          "the four special banks have distinct map types and a shared bank table");
    const type_creature_bank_traits* tower = addedBank(303);
    check(tower && tower->m_name == "The Lookout" && tower->m_levels[0].m_resources[GOLD] == 1450 &&
          tower->m_levels[0].m_guards.armies[0] == 2 && tower->m_levels[0].m_guards.numTroops[0] == 30 &&
          bankOf(CREATURE_BANK, 303) == 303 && bankFormation(303).defenders[0] == 13 &&
          bankOf(CREATURE_BANK, 302) == -1 && bankOf(CREATURE_BANK, 304) == -1,
          "extra banks need their own guards and retain the full subtype for positions and prizes");
    check(!addedBank(305) && !addedBank(306) && !addedBank(307),
          "the guard splitter needs consecutive stacks and matching creature and count slots");
    if (tower) {
        type_creature_bank lookout;
        initialize_creature_bank(lookout, 303, 4094);
        check(lookout.resources[GOLD] == 1450 && lookout.guards.get_creature_total() == 30,
              "an added bank initializes the rolled guards and ordinary prizes");
        rollBankPrizes(lookout, 303, 1, 4094);
    }
    checkBankPrizes();
    NewmapCell vault;
    vault.type = CREATURE_BANK;
    vault.objectIndex = 0;
    check(bankMessage(vault, BankChallenge, "Ask at %s") == "{Checked bank}\n\nOnly %s today?" &&
          bankMessage(vault, BankPlundered, "Empty %s") == "{Checked bank}\n\nAlready gone." &&
          bankMessage(vault, BankVictory, "Won", "guards", "gold") ==
              "{Checked bank}\n\nDefeated guards with 100% success. Found gold.",
          "only victory formats the two arguments in a custom creature bank message");
    vault.objectIndex = 1;
    const std::string otherBank = bankTraits(1).m_name;
    check(bankMessage(vault, BankPlundered, "Empty %s") == "Empty " + otherBank &&
          bankMessage(vault, BankChallenge, "Ask at %s") == "{" + otherBank + "}\n\nAsk at " + otherBank,
          "only the visit gets a heading when a creature bank uses the game's own messages");
    vault.objectIndex = 0;
    vault.type = DRAGON_CITY;
    check(bankMessage(vault, BankChallenge, "Visit") == "Enter the Dragon Utopia?",
          "a Dragon Utopia uses the map type in its key and supplies its own title");
    vault.type = SHIPWRECK;
    check(bankMessage(vault, BankVictory, "Won", "gold", "a sword") == "Won gold and found a sword.",
          "a special bank uses the victory format under its own map type");
    vault.type = CREATURE_BANK;
    check(gCreatureGenerator1Types[4] == 3 && gCreatureGenerator4Types[1][2] == 6 &&
          gCreatureGenerator4Types[1][3] == eCreatureNone,
          "a JSON override can clear a slot in an existing four-unit dwelling");
    const TCreatureType* high = dwellingCreatures(CREATURE_GENERATOR_4, SHRT_MAX);
    const TCreatureType* added = dwellingCreatures(CREATURE_GENERATOR_1, 301);
    check(high && high[2] == 8 && high[3] == eCreatureNone && added && added[0] == 9 &&
          dwellingLimit(CREATURE_GENERATOR_1) == 302 && dwellingLimit(CREATURE_GENERATOR_4) == 32768 &&
          !dwellingCreatures(CREATURE_GENERATOR_1, 300) && !dwellingCreatures(CREATURE_GENERATOR_1, 32768) &&
          !strcmp(dwellingName(CREATURE_GENERATOR_1, 301), "New dwelling") &&
          !strcmp(dwellingName(CREATURE_GENERATOR_4, SHRT_MAX), "High dwelling"),
          "sparse JSON dwellings use the full signed map subtype without filling the holes");
    const DwellingPortrait picture = dwellingPortrait(CREATURE_GENERATOR_4, SHRT_MAX);
    check(picture.image && !strcmp(picture.image, "sample.def") && picture.imageFrame == 6 &&
          dwellingPortrait(CREATURE_GENERATOR_1, 301).frame == 4,
          "an extra dwelling can use an existing frame or a named map overview picture");
    generator home;
    home.genClass = CREATURE_GENERATOR_4;
    home.genType = SHRT_MAX;
    home.Initialize(-1);
    check(home.type[0] == 2 && home.type[1] == 4 && home.type[2] == 8 && home.type[3] == eCreatureNone,
          "a map dwelling grows the creatures configured at its high subtype");
    if (modFile("WoG", "hmm35wog.pac")) {
        NewfullMap& map = gpGame->worldMap;
        std::vector<CObjectType>& singles = map.m_objectTypeTemplates[CREATURE_GENERATOR_1];
        std::vector<CObjectType>& groups = map.m_objectTypeTemplates[CREATURE_GENERATOR_4];
        std::vector<CObjectType>& forts = map.m_objectTypeTemplates[CREATURE_BANK];
        const size_t oldSingles = singles.size(), oldGroups = groups.size(), oldForts = forts.size();
        readExtraTemplates(map);
        check(singles.size() == oldSingles + 1 && singles.back().Extra == 301 &&
              groups.size() == oldGroups + 1 && groups.back().Extra == SHRT_MAX,
              "linked dwellings can select both extra object templates by full subtype");
        check(forts.size() == oldForts + 1 && forts.back().Extra == 303,
              "an authored map can place an added bank");
        forts.resize(oldForts);
        singles.resize(oldSingles);
        groups.resize(oldGroups);
        TRmgExtension mods;
        const TRmgKind singleKind(CREATURE_GENERATOR_1, 301), fourKind(CREATURE_GENERATOR_4, SHRT_MAX);
        const bool ready = readGeneration(mods, true);
        int fort = -1, one = -1, many = -1, pyramid = -1;
        for (int i = 0; i < mods.m_treasures.size(); ++i) {
            const TRmgKind& kind = mods.m_treasures[i];
            if (kind.m_type == CREATURE_BANK && kind.m_variant == 303)
                fort = i;
            if (kind.m_type == CREATURE_GENERATOR_1 && kind.m_variant == 301)
                one = i;
            if (kind.m_type == CREATURE_GENERATOR_4 && kind.m_variant == SHRT_MAX)
                many = i;
            if (kind.m_type == PYRAMID && pyramid < 0)
                pyramid = i;
        }
        check(ready && fort >= 0 && fort < one, "added banks precede dwellings in the treasure draw");
        check(ready && mods.m_extraDwellings[singleKind] == added && mods.m_extraDwellings[fourKind] == high &&
              one >= 0 && many > one && pyramid > many && mods.findRule(singleKind) &&
              mods.findRule(singleKind)->m_weight == 22,
              "add both dwelling types to the draw before the first pyramid subtype");
    }
    const type_creature_bank_level& level = bank.m_levels[0];
    check(bank.m_name == "Checked bank" && bankFormation(0).defenders[0] == 14 &&
          level.m_guards.armies[1] == 3 && level.m_guards.numTroops[0] == 6 &&
          level.m_resources[GOLD] == 2400 && level.m_chance == 50 && level.m_upgradeChance == 15 &&
          level.m_relicArtifacts == 4 && level.m_rewardCreature == 4 && level.m_rewardCreatures == 5,
          "creature bank settings place guards and supply each state with its own rewards");
    check(akArtifactTraits[0].m_cost == 1666 && akArtifactTraits[0].m_allowableSlotMask == slot &&
          !strcmp(akArtifactTraits[0].m_name, "Checked artifact") &&
          !strcmp(akCreatureTypeTraits[0].special_ability, "Older spelling") &&
          !strcmp(gQuickViewText[7], "Checked object") && !strcmp(gCreatureGenerator1Names[4], "Checked dwelling"),
          "apply text and cost overrides and ignore an invalid artifact slot");
    check(gTownTypeNames[0] && !strcmp(gTownTypeNames[0], "Generic") &&
          gSpecialBuildingNames[kNumTownTypes][0] && !strcmp(gSpecialBuildingNames[kNumTownTypes][0], "Generic special") &&
          gSpecialBuildingNames[0][SILO_TEXT_ROW] &&
          !strcmp(gSpecialBuildingNames[0][SILO_TEXT_ROW], "Checked silo") &&
          gDwellingInfo[0][2] && !strcmp(gDwellingInfo[0][2], "Training") &&
          cBuildingInfoNeutral[NEUTRAL_BUILDING_NAME_COUNT] &&
          !strcmp(cBuildingInfoNeutral[NEUTRAL_BUILDING_NAME_COUNT], "Checked smith"),
          "use the generic group, faction silo, smith and legacy dwelling keys");
    const THeroTraits& changed = akHeroTraits[0];
    check(changed.m_class == hero.m_class && !strcmp(changed.m_name, "Checked hero") &&
          gHeroBio[0] && !strcmp(gHeroBio[0], "Checked story") &&
          changed.m_startsWithSpellbook && changed.m_startingSpell == 3 &&
          changed.m_1stStack == 2 && changed.m_2ndStack == 3 && changed.m_3rdStack == 4 &&
          changed.m_1stStackLow == 12 && changed.m_1stStackHigh == 33 &&
          changed.m_2ndSkill == 11 && changed.m_2ndSkillLevel == 2 &&
          !strcmp(changed.m_small_portrait_name, "abc.pcx"),
          "hero startup settings include both arrays and indexed records");
    check(akHeroTraits[1].m_1stStack == other.m_1stStack &&
          akHeroTraits[1].m_2ndStack == eCreatureBallista &&
          akHeroTraits[1].m_3rdStack == other.m_3rdStack &&
          akHeroTraits[2].m_2ndStack == eCreatureFirstAidTent &&
          bank.m_levels[1].m_rewardCreature == reward,
          "keep the required first stack and reject arrow towers while allowing starting equipment");
    check(akSpellTraits[0].m_effect == eSpellEffectNone && akSpellTraits[0].m_manaCost[3] == 2 && !strcmp(akSpellTraits[0].m_description[3], "Expert") &&
          !strcmp(akSSkillTraits[0].m_levelDescriptions[2], "Checked skill"),
          "spell and skill descriptions use zero-based mastery indexes");
    {
        ConfigurationExport supplied;
        exportTables(supplied);
        ExportRecord& row = supplied.record(ExportBanks, 0, CREATURE_BANK);
        const std::string bankKey = "RMG.objectGeneration.16.0.";
        const std::string state = bankKey + "states.0.";
        check(row.words[bankKey + "text.visit"] == "\"Only %s today?\"" &&
              row.words[bankKey + "text.plundered"] == "\"Already gone.\"" &&
              row.data[state + "customDef"] == "\"AVXbnk20.def\"" &&
              row.data[state + "luck"] == "8" && row.data[state + "artifactIds.1"] == "-1" &&
              row.data[state + "skills.primary.1"] == "255" && row.data[state + "spells.3.id"] == "999" &&
              row.data[bankKey + "states.2.spells.0.bits.levels"] == "2" &&
              row.data[state + "resources"].find(", 2400, 13]") != std::string::npos &&
              !row.data.count(state + "experience") && !row.data.count(state + "resources.7"),
              "export custom bank texts and the supplied prize settings before applying gameplay limits");
    }
    const char* saved = gQuickViewText[7];
    gQuickViewText[7] = "Script object";
    DeleteFileA(file.c_str());
    RemoveDirectoryA(folder.c_str());
    reloadPlaceTexts();
    translateNames();
    vault.type = CREATURE_BANK;
    vault.objectIndex = 0;
    check(akArtifactTraits[0].m_cost == 1666 && !strcmp(gQuickViewText[7], "Script object") &&
          strcmp(changed.m_name, "Checked hero") && gHeroBio[0] == biography &&
          !strcmp(changed.m_small_portrait_name, "abc.pcx"),
          "language changes preserve a script's name and structural data until restart");
    check(dwellingPortrait(CREATURE_GENERATOR_4, SHRT_MAX).image == picture.image &&
          dwellingPortrait(CREATURE_GENERATOR_1, 301).frame == 4,
          "language changes preserve the loaded portraits of map dwellings");
    ConfigurationExport current;
    const std::string last = bankTraits(31).m_name;
    bankTraits(31).m_name = "Last";
    exportTables(current);
    bankTraits(31).m_name = last;
    check(current.record(ExportSpells, 0).data["era.spells.0.animationIndex"] == "4294967295" &&
          current.record(ExportHeroes, eHeroClova).data["era.heroes.25.sskills.0.level"] == "1" &&
          current.record(ExportHeroes, eHeroDeemer).data["era.heroes.93.sskills.1.level"] == "1" &&
          current.record(ExportArtifacts, 144).data["era.artifacts.144.disabled"] == "0",
          "menu export includes the spell sentinel, plugin skill fixes and reserved artifact flags");
    check(current.record(ExportBanks, const_dragon_bank, CREATURE_BANK).words.count("RMG.objectGeneration.25.0.name") &&
          current.record(ExportBanks, 22, CREATURE_BANK).data["RMG.objectGeneration.16.22.states.0.chance"] == "100" &&
          current.record(ExportBanks, 23, CREATURE_BANK).data["RMG.objectGeneration.16.23.states.0.creatureRewardType"] == "-1",
          "special and unused banks retain the keys and empty outcomes from the original export");
    check(current.record(ExportBanks, 303, CREATURE_BANK).data["RMG.objectGeneration.16.303.states.0.chance"] == "100",
          "configuration export preserves the additional bank subtype");
    const ExportCounts banks = current.counts(ExportBanks, ExportOptions(true));
    check(!strcmp(exportCategory(0), "creatureBanks") && !strcmp(exportCategory(1), "dwellings") &&
          banks.count[ExportOriginal] == 21 && banks.count[ExportMods] == 12 &&
          banks.count[ExportText] == 33 && banks.count[ExportData] == 33,
          "the first two providers retain their order and the full bank table includes its reserved records");
    check(current.record(ExportDwellings, 301, CREATURE_GENERATOR_1).data["RMG.objectGeneration.17.301.creatures"] == "[9]" &&
          current.record(ExportDwellings, SHRT_MAX, CREATURE_GENERATOR_4).data["RMG.objectGeneration.20.32767.creatures"] == "[2, 4, 8, -1]",
          "export both kinds of extra dwelling with the full map subtype");
    check(current.record(ExportDwellings, 4, CREATURE_GENERATOR_1).data["RMG.objectGeneration.17.4.creatures"] == "[3]" &&
          current.record(ExportDwellings, 1, CREATURE_GENERATOR_4).data["RMG.objectGeneration.20.1.creatures"] == "[4, 5, 6, -1]",
          "export dwelling populations as arrays at their object keys");
    check(current.record(ExportObjects, 7).words["era.objects.7"] == "\"Script object\"" &&
          current.record(ExportArtifacts, 0).data["era.artifacts.0.cost"] == "1666" &&
          current.record(ExportHeroes, 0).data["era.heroes.0.smallPortrait"] == "\"abc.pcx\"" &&
          current.record(ExportSpells, 0).data["era.spells.0.manaCost"] == "[5, 4, 3, 2]",
          "export reads the current game tables and places filenames in data");
    gQuickViewText[7] = saved;
    gbRemoteOn = 1;
    translateNames();
    check(!extraBanksLoaded() && !addedBank(303) && bankOf(CREATURE_BANK, 303) == -1,
          "network play drops extra banks and their state records");
    check(!dwellingCreatures(CREATURE_GENERATOR_1, 301) && !dwellingCreatures(CREATURE_GENERATOR_4, SHRT_MAX),
          "remove extra dwelling rows while network play uses the original tables");
    check(gCreatureGenerator1Types[4] == single && gCreatureGenerator4Types[1][3] == four,
          "restore stock dwelling populations for network play");
    check(bankMessage(vault, BankChallenge, "Ask at %s") == "Ask at Original bank" &&
          bankMessage(vault, BankVictory, "%s and %s", "guards", "gold") == "guards and gold",
          "a network game keeps its own bank messages without titles or custom formats");
    check(bank.m_name == "Original bank" && bankFormation(0).defenders[0] == 15 &&
          level.m_resources[GOLD] == 100, "restore stock bank placement and rewards for network play");
    check(akArtifactTraits[0].m_cost == price && changed.m_1stStackLow == hero.m_1stStackLow &&
          changed.m_small_portrait_name == hero.m_small_portrait_name &&
          akSpellTraits[0].m_manaCost[3] == spell.m_manaCost[3],
          "restore loaded tables before entering a network game");
    gbRemoteOn = 0;
    translateNames();
    check(dwellingCreatures(CREATURE_GENERATOR_1, 301) == added && added && *added == 9 &&
          dwellingCreatures(CREATURE_GENERATOR_4, SHRT_MAX) == high && high && high[2] == 8,
          "return to the same extra dwelling rows and populations after network play");
    check(akArtifactTraits[0].m_cost == 1666 && changed.m_1stStackLow == 12 &&
          akSpellTraits[0].m_manaCost[3] == 2, "resume the startup overrides when returning from network play");

    check(beginScenario(true, "wog_mithril 0\n") && hasMithril() && !mithrilEnhancements(),
          "enable the Kingdom balance without Mithril purchases");
    type_creature_bank record;
    rollBankPrizes(record, 0, 0, 4095);
    vault.creature_bank_info.index = 4095;
    vault.creature_bank_info.empty = 0;
    ::hero winner;
    winner.mana = winner.moraleBonus = winner.luckBonus = 0;
    for (int skill = 0; skill < kNumPrimarySkills; ++skill)
        winner.SetPrimarySkill(skill, 0);
    BankPrizes prize(winner, vault, type_point(1, 1, 0));
    prize.giveBars(0);
    check(prize.bars() == 13 && Era::read(Era::Mithril, 0) == 13,
          "the creature bank still awards its configured Mithril with option 149 alone");
    endScenario();
}


// Startup registered the additional bank, but sound lookups require
// a live map. The dwelling save checks have already ended the first game.
static void checkObjectSounds()
{
    using namespace Era;
    check(beginScenario(true, "#option 5 0\n") && running() && bankOf(CREATURE_BANK, 303) == 303,
          "open a scenario with the additional bank registered");
    NewmapCell vault;
    vault.type = CREATURE_BANK;
    vault.objectIndex = 0;
    int loop = invalid_sound, another = invalid_sound;
    {
        Maps::PlaceTexts sounds(
            "{\"RMG.objectGeneration.16.0.sound\":{\"enter\":\"Bell.wav\",\"loop\":\"NewWind.wav\"},"
            "\"RMG.objectGeneration.16.sound.loop\":\"loopcamp.WAV\","
            "\"RMG.objectGeneration.16.303.sound.loop\":\"NEWWIND.WAV\","
            "\"RMG.objectGeneration.16.2.sound.loop\":\"\","
            "\"RMG.objectGeneration.16.2.sound.enter\":\"\","
            "\"RMG.objectGeneration.16.3.sound\":{\"enter\":\"../bad.wav\",\"loop\":\"fake.def\"}}");
        loadObjectLoops();
        check(loopSound(&vault, loop) && loop >= max_environment_sounds && loop < loopSoundCount() &&
              !stricmp(loopSoundName(loop), "NewWind.wav") && visitSound(&vault) && !strcmp(visitSound(&vault), "Bell.wav"),
              "a bank can add an ambient loop and a separate sound on entry");
        vault.objectIndex = 303;
        check(loopSound(&vault, another) && another == loop,
              "reuse the same loop for a high bank subtype regardless of filename case");
        vault.objectIndex = 1;
        check(loopSound(&vault, another) && another == campfire_sound,
              "a type default can reuse an existing ambient sound");
        vault.objectIndex = 2;
        check(loopSound(&vault, another) && another == invalid_sound, "an empty subtype loop asks for silence");
        const char* entry = visitSound(&vault);
        check(entry && !*entry, "an empty visit sound silences the bank's usual Rogue.wav");
        vault.objectIndex = 3;
        check(loopSound(&vault, another) && another == campfire_sound && !visitSound(&vault) &&
              !loopSoundName(-1) && !loopSoundName(loopSoundCount()),
              "invalid resource paths, file types and IDs stay out of the sound cache");
        vault.objectIndex = 0;
        gbRemoteOn = 1;
        check(!loopSound(&vault, another) && !visitSound(&vault) &&
              loopSoundCount() == max_environment_sounds && !loopSoundName(loop),
              "network play retains the original adventure sound choices");
        gbRemoteOn = 0;
    }
    check(loopSound(&vault, another) && another == loop && !visitSound(&vault),
          "changing language refreshes visit sounds and keeps the loaded loop table");
    endScenario();
    check(!loopSound(&vault, another) && loopSoundCount() == max_environment_sounds && !loopSoundName(loop),
          "leaving the map restores the original adventure sound choices");
    loadObjectLoops();
}

static void checkObjectExport()
{
    using namespace Era;
    Maps::PlaceTexts settings("{\"era.configExport.maximumId.objectSubtypes.104\":1,"
                              "\"RMG.objectGeneration.99.zone\":1,"
                              "\"RMG.objectGeneration.104.3\":{\"sound.loop\":\"loop.wav\","
                              "\"name\":\"Academy\",\"text.hint\":\"Enter\","
                              "\"density\":21,\"skills.allowed\":[7,14]}}");
    std::vector<std::string> pictures;
    pictures.push_back("first.def");
    pictures.push_back("second.def");
    ConfigurationExport table;
    table.mapObject(UNIVERSITY, 3, 10, pictures, NULL);
    ExportOptions options(false);
    const ExportCounts counts = table.counts(ExportObjects, options);
    check(counts.count[ExportOriginal] == 0 && counts.count[ExportMods] == 1 &&
          counts.count[ExportText] == 1 && counts.count[ExportData] == 1,
          "a mod subtype with multiple pictures counts once");
    const std::vector<ExportFile> files = table.files(options);
    check(files.size() == 2 && files[0].json.find("Academy") != std::string::npos &&
          files[0].json.find("Enter") != std::string::npos && files[0].json.find("loop.wav") == std::string::npos &&
          files[1].json.find("[\"first.def\", \"second.def\"]") != std::string::npos &&
          files[1].json.find("\"density\": 21") != std::string::npos &&
          files[1].json.find("\"1\": 14") != std::string::npos && files[1].json.find("loop.wav") != std::string::npos,
          "export map texts separately from pictures, sounds and generation rules");

    if (modFile("WoG", "hmm35wog.pac")) {
        ConfigurationExport loaded;
        exportMapObjects(loaded);
        ExportRecord& dwelling = loaded.record(ExportDwellings, 0, CREATURE_GENERATOR_1);
        ExportRecord& reserve = loaded.record(ExportObjects, 146, ARTIFACT);
        ExportRecord& school = loaded.record(ExportObjects, 0, SEER);
        check(school.original && !loaded.record(ExportObjects, 3, SEER).original &&
              !loaded.record(ExportObjects, 4, SEER).original,
              "only the map object sheet sets the original subtype boundary for seer huts");
        check(!reserve.data.count("RMG.objectGeneration.5.146.properties") &&
              reserve.defaults["RMG.objectGeneration.5.146.map"] == "32000" &&
              reserve.defaults["RMG.objectGeneration.5.146.value"] == "-1" &&
              !school.defaults.count("RMG.objectGeneration.83.0.enabled"),
              "full export includes map-only object limits and leaves seer hut settings out");
        check(dwelling.data["RMG.settings.dwellings.frames.17"] == "101" &&
              dwelling.data["RMG.objectGeneration.17.0.frame"] == "0",
              "even a compact export includes dwelling portrait counts and frames");
        check(loaded.record(ExportObjects, 0, BOAT).defaults["RMG.objectGeneration.8.0.zone"] == "64" &&
              loaded.record(ExportObjects, 0, PRISON).defaults["RMG.objectGeneration.62.0.value"] == "-1" &&
              !loaded.record(ExportObjects, 0, TRADING_POST).data.count("RMG.objectGeneration.99.zone"),
              "zones cannot exceed the map limit, prison contents and redundant type settings stay out");
        check(loaded.counts(ExportObjects, options).count[ExportData] > 0 &&
              dwelling.data.count("RMG.objectGeneration.17.0.properties") &&
              dwelling.defaults["RMG.objectGeneration.17.0.value"] == "-1",
              "the loaded object table includes DEF properties and keeps automatic dwelling values");
    }
}
