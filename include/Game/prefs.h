#ifndef HOMM3_PREFS_H
#define HOMM3_PREFS_H

#include "playercount.h"

// ReadPrefs clears the whole configuration before loading the registry
// values. The options dialog and the registry reader share this record.
struct windowConfig {
    int bShowMenu;
    int winX;
    int winY;
    int bFullScreen;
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

// Both the network preferences and the edit control use this byte count.
const int kNetworkNameBytes = kMaxPlayerNameLength + 1;
const int kNetworkNameReadBytes = 31;

struct configStruct {
    // Animation indexes this pair by whether the moving hero is human.
    int walkSpeed[2];               // "Computer Walk Speed", "Walk Speed"
    int musicOn;                    // "Music Volume"
    int soundOn;                    // "Sound Volume"
    int lastMusicVolume;            // "Last Music Volume"
    int lastSoundVolume;            // "Last Sound Volume"
    int AutoSave;                   // "Autosave"
    int ShowRoute;                  // "Show Route"
    int MoveReminder;               // "Move Reminder"
    int QuickCombat;                // "Quick Combat"
    int VideoSubtitles;             // "Video Subtitles"
    int TownOutlines;               // "Town Outlines"
    int AnimateSpellBook;           // "Animate SpellBook"
    int WindowScrollSpeed;          // "Window Scroll Speed"
    int BlackoutComputer;           // "Blackout Computer"
    int AutoCreatures;              // "Combat Auto Creatures"
    int AutoSpells;                 // "Combat Auto Spells"
    int AutoCatapult;               // "Combat Catapult"
    int AutoBallista;               // "Combat Ballista"
    int AutoFirstAidTent;           // "Combat First Aid Tent"
    int PreferBink;                 // "Bink Video"
    windowConfig wc;
    int bCombatShowEntireGrid;      // "Show Combat Grid"
    int bCombatShowMouseHex;        // "Show Combat Mouse Hex"
    int iCombatGridLevel;           // "Combat Shade Level"
    int iCombatViewArmy;            // "Combat Army Info Level"
    char cDOSDigitalDriver[13];
    char cDOSMIDIDriver[13];
    char bDontTryRedbook;
    char bFirstInstall;

    // A three-character machine ID forms the middle of the three names
    // below. RC receives a save, SC sends a save and RD receives a diff.
    char cUniqueSystemID[4];
    int iCombatSpeed;
    char cCurRemoteReceive[13];     // RMT%sRC.BIN
    char cRemoteReceiveDiff[13];     // RMT%sRD.BIN
    char cCurRemoteSend[13];        // RMT%sSC.BIN
    // Only the in-memory copy needs room for a full registry read.
    // The edit control and registry write still take 21 bytes.
    char cNetName[kNetworkNameReadBytes + 1];
};

extern configStruct gConfig;

// The first-run benchmark settings are stored separately.
extern int gbFirstTimeThrough;
extern int giTestDecomp;
extern int giTestRead;
extern int giTestBlit;

#endif
