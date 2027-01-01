#ifndef HOMM3_GAME_SETTINGS_H
#define HOMM3_GAME_SETTINGS_H

#include "Game/combatoptionswindow.h"
#include "Game/prefs.h"
#include "Game/systemoptionswindow.h"
#include "Platform/Settings.h"
#include "ResourceManager/codepage.h"
#include "ResourceManager/messages.h"

// The same declaration supplies the type, TOML key and default to the
// game, the options dialogs and --write-default-settings.
struct GameSettings final : platform::Settings {
    explicit GameSettings(const char* fileName = nullptr) : Settings(fileName) { checkUnknown(); }
    using System = TSystemOptionsWindow;
    using Combat = TCombatOptionsWindow;

    Number musicVolume = range<0, 9, 5>("audio", "music_volume");
    Number soundVolume = range<0, 9, 5>("audio", "sound_volume");

    Number heroSpeed = range<System::HERO_SPEED_WALK, System::HERO_SPEED_JUMP, System::HERO_SPEED_CANTER>(
        "adventure", "hero_speed");
    Number enemySpeed = range<System::HERO_SPEED_CANTER, System::AI_SPEED_BLACKOUT_VALUE, System::HERO_SPEED_GALLOP>(
        "adventure", "enemy_speed");
    Number scrollSpeed = range<SCROLL_SPEED_SLOW, SCROLL_SPEED_FAST, SCROLL_SPEED_NORMAL>(
        "adventure", "scroll_speed");
    Flag showRoute = field("adventure", "show_route", true);
    Flag moveReminder = field("adventure", "move_reminder", true);
    Flag quickCombat = field("adventure", "quick_combat", false);
    Flag blackoutComputer = field("adventure", "blackout_computer", false);

    Number armyInfo = range<Combat::CREATURE_INFO_LEVEL_NONE, Combat::CREATURE_INFO_LEVEL_COUNT - 1,
                            Combat::CREATURE_INFO_LEVEL_NONE>(
        "combat", "army_info");
    Number combatSpeed = range<COMBAT_SPEED_SLOW, COMBAT_SPEED_FAST, COMBAT_SPEED_SLOW>(
        "combat", "speed");
    Flag showGrid = field("combat", "show_grid", false);
    Flag showMouseHex = field("combat", "show_mouse_hex", false);
    Flag shadeGrid = field("combat", "shade_grid", false);
    Flag autoCreatures = field("combat", "auto_creatures", true);
    Flag autoSpells = field("combat", "auto_spells", true);
    Flag autoCatapult = field("combat", "auto_catapult", true);
    Flag autoBallista = field("combat", "auto_ballista", true);
    Flag autoFirstAidTent = field("combat", "auto_first_aid_tent", true);

    Flag fullscreen = field("display", "fullscreen", true);
    Flag videoSubtitles = field("display", "video_subtitles", true);
    Flag preferBink = field("display", "prefer_bink", false);
    Flag animateSpellbook = field("display", "animate_spellbook", true);
    Flag townOutlines = field("display", "town_outlines", true);

    Flag autosave = field("game", "autosave", true);
    Flag firstRun = field("game", "first_run", true, "Measure video performance at startup.");
    Flag showIntro = field("game", "show_intro", true);
    Text language = field("game", "language", std::string{}, "Leave empty for English.");

    Number decompress = field("benchmark", "decompress", 0);
    Number readTime = field("benchmark", "read", 0);
    Number blit = field("benchmark", "blit", 0);

    Text playerName = field("network", "player_name", std::string(::language::English("player.default_name")));
    Text systemId = field("network", "system_id", std::string{}, "Leave empty to generate a new ID.");

    // Zero restores automatic detection when cycling through map encodings.
    NumberTable mapCodePages = numberTable("map_code_pages", "arrogance.h3m", 1251,
                                          [](i32 page) { return !page || codepage::isKnown(page); });
};

inline GameSettings& gameSettings()
{
    static GameSettings settings("settings.toml");
    return settings;
}

#endif
