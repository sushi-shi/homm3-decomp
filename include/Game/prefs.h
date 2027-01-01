#ifndef HOMM3_PREFS_H
#define HOMM3_PREFS_H

#include "fixed_ints.h"
#include "playercount.h"

// ReadPrefs initializes the configuration before applying settings.toml.
// The options dialogs and the preference reader share this record.
struct windowConfig {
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

// Both the network preferences and the edit control use this byte count.
const i32 kNetworkNameBytes = kMaxPlayerNameLength + 1;
const i32 kNetworkNameReadBytes = 31;

struct configStruct {
    // Animation indexes this pair by whether the moving hero is human.
    i32 walkSpeed[2];
    i32 musicOn;
    i32 soundOn;
    i32 lastMusicVolume;
    i32 lastSoundVolume;
    i32 AutoSave;
    i32 ShowRoute;
    i32 MoveReminder;
    i32 QuickCombat;
    i32 VideoSubtitles;
    i32 TownOutlines;
    i32 AnimateSpellBook;
    i32 WindowScrollSpeed;
    i32 BlackoutComputer;
    i32 AutoCreatures;
    i32 AutoSpells;
    i32 AutoCatapult;
    i32 AutoBallista;
    i32 AutoFirstAidTent;
    i32 PreferBink;
    windowConfig wc;
    i32 bCombatShowEntireGrid;
    i32 bCombatShowMouseHex;
    i32 iCombatGridLevel;
    i32 iCombatViewArmy;
    char bFirstInstall;

    // A three-character machine ID forms the middle of the three names
    // below. RC receives a save, SC sends a save and RD receives a diff.
    char cUniqueSystemID[4];
    i32 iCombatSpeed;
    char cCurRemoteReceive[13];     // RMT%sRC.BIN
    char cRemoteReceiveDiff[13];     // RMT%sRD.BIN
    char cCurRemoteSend[13];        // RMT%sSC.BIN
    // The original accepts a longer saved name than the edit control
    // can enter. HOMM3_FIX_BUGS limits both to kMaxPlayerNameLength.
    char cNetName[kNetworkNameReadBytes + 1];
};

extern configStruct gConfig;

// The first-run benchmark settings are stored separately.
extern i32 gbFirstTimeThrough;
extern i32 giTestDecomp;
extern i32 giTestRead;
extern i32 giTestBlit;

#endif
