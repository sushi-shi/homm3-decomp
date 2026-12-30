#ifndef HOMM3_PREFS_H
#define HOMM3_PREFS_H

#include "fixed_ints.h"
#include "playercount.h"

// ReadPrefs clears the whole configuration before loading the registry
// values. The options dialog and the registry reader share this record.
struct windowConfig {
    i32 bShowMenu;
    i32 winX;
    i32 winY;
    i32 bFullScreen;
};

enum ECombatSpeed {
    COMBAT_SPEED_SLOW = 0,
    COMBAT_SPEED_NORMAL,
    COMBAT_SPEED_FAST,
    COMBAT_SPEED_COUNT
};

enum EScrollSpeed {
    SCROLL_SPEED_SLOW = 0,
    SCROLL_SPEED_NORMAL,
    SCROLL_SPEED_FAST,
    SCROLL_SPEED_COUNT
};

// The two speeds of configStruct::walkSpeed.
enum EWalkSpeedOwner {
    WALK_SPEED_COMPUTER = 0,
    WALK_SPEED_HUMAN = 1
};

// configStruct::iCombatGridLevel: whether the hexes a stack can reach are
// shaded.
enum ECombatShadeLevel {
    COMBAT_SHADE_NONE = 0,
    COMBAT_SHADE_MOVEMENT = 1
};

// Both the network preferences and the edit control use this byte count.
const i32 kNetworkNameBytes = kMaxPlayerNameLength + 1;
const i32 kNetworkNameReadBytes = 31;

struct configStruct {
    // Animation indexes this pair by whether the moving hero is human.
    i32 walkSpeed[2];               // "Computer Walk Speed", "Walk Speed"
    i32 musicOn;                    // "Music Volume"
    i32 soundOn;                    // "Sound Volume"
    i32 lastMusicVolume;            // "Last Music Volume"
    i32 lastSoundVolume;            // "Last Sound Volume"
    i32 AutoSave;                   // "Autosave"
    i32 ShowRoute;                  // "Show Route"
    i32 MoveReminder;               // "Move Reminder"
    i32 QuickCombat;                // "Quick Combat"
    i32 VideoSubtitles;             // "Video Subtitles"
    i32 TownOutlines;               // "Town Outlines"
    i32 AnimateSpellBook;           // "Animate SpellBook"
    i32 WindowScrollSpeed;          // "Window Scroll Speed"
    i32 BlackoutComputer;           // "Blackout Computer"
    i32 AutoCreatures;              // "Combat Auto Creatures"
    i32 AutoSpells;                 // "Combat Auto Spells"
    i32 AutoCatapult;               // "Combat Catapult"
    i32 AutoBallista;               // "Combat Ballista"
    i32 AutoFirstAidTent;           // "Combat First Aid Tent"
    i32 PreferBink;                 // "Bink Video"
    windowConfig wc;
    i32 bCombatShowEntireGrid;      // "Show Combat Grid"
    i32 bCombatShowMouseHex;        // "Show Combat Mouse Hex"
    i32 iCombatGridLevel;           // "Combat Shade Level"
    i32 iCombatViewArmy;            // "Combat Army Info Level"
    char cDOSDigitalDriver[13];
    char cDOSMIDIDriver[13];
    char bDontTryRedbook;
    char bFirstInstall;

    // A three-character machine ID forms the middle of the three names
    // below. RC receives a save, SC sends a save and RD receives a diff.
    char cUniqueSystemID[4];
    i32 iCombatSpeed;
    char cCurRemoteReceive[13];     // RMT%sRC.BIN
    char cRemoteReceiveDiff[13];     // RMT%sRD.BIN
    char cCurRemoteSend[13];        // RMT%sSC.BIN
    // Only the in-memory copy needs room for a full registry read.
    // The edit control and registry write still take 21 bytes.
    char cNetName[kNetworkNameReadBytes + 1];
};

extern configStruct gConfig;

// The first-run benchmark settings are stored separately.
extern i32 gbFirstTimeThrough;
extern i32 giTestDecomp;
extern i32 giTestRead;
extern i32 giTestBlit;

#endif
