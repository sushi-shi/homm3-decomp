// Consumers include this header to access the one preferences object; its
// volume, display and multiplayer fields must not have separate storage.
#ifndef HOMM3_PREFS_H
#define HOMM3_PREFS_H

// Its four int fields own the main-game window's menu, position and mode.
struct windowConfig {
    int bShowMenu;
    int winX;
    int winY;
    int bFullScreen;
};

struct configStruct {
    // Index 0 is "Computer Walk Speed" and 1 is "Walk Speed"; animate_move
    // indexes it with the local human flag.
    int walkSpeed[2];
    int musicOn;              // "Music Volume"
    int soundOn;              // "Sound Volume"
    int lastMusicVolume;          // "Last Music Volume"
    int lastSoundVolume;          // "Last Sound Volume"
    int AutoSave;                 // "Autosave"
    int ShowRoute;                // "Show Route"
    int MoveReminder;             // "Move Reminder"
    int QuickCombat;              // "Quick Combat"
    int VideoSubtitles;           // "Video Subtitles"
    int TownOutlines;             // "Town Outlines"
    int AnimateSpellBook;         // "Animate SpellBook"
    int WindowScrollSpeed;        // "Window Scroll Speed"
    int BlackoutComputer;         // "Blackout Computer"
    int AutoCreatures;      // "Combat Auto Creatures"
    int AutoSpells;         // "Combat Auto Spells"
    int AutoCatapult;           // "Combat Catapult"
    int AutoBallista;           // "Combat Ballista"
    int AutoFirstAidTent;       // "Combat First Aid Tent"
    int PreferBink;                // "Bink Video"
    windowConfig wc;
    int bCombatShowEntireGrid;           // "Show Combat Grid"
    int bCombatShowMouseHex;       // "Show Combat Mouse Hex"
    int iCombatGridLevel;         // "Combat Shade Level"
    int iCombatViewArmy;      // "Combat Army Info Level"
    char cDOSDigitalDriver[13];
    char cDOSMIDIDriver[13];
    char bDontTryRedbook;
    char bFirstInstall;            // masked to one bit by CheckConfigFile
    // Three-character id GenerateUniqueSystemID draws when the stored one
    // is shorter; it names this machine's RMT%sRC/RD/SC.BIN files below.
    char cUniqueSystemID[4];        // "Unique System ID"
    int iCombatSpeed;              // "Combat Speed"
    char cCurRemoteReceive[13];              // "RMT%sRC.BIN" destination
    char cRemoteReceiveDiff[13];              // "RMT%sRD.BIN" destination
    char cCurRemoteSend[13];              // "RMT%sSC.BIN" destination
    char cNetName[21];  // "Network Default Name"
};

extern configStruct gConfig;

// Four dwords, OUTSIDE the prefs block (it ends), so they are separate
// globals and not members.
extern int gbFirstTimeThrough;
extern int giTestDecomp;
extern int giTestRead;
extern int giTestBlit;

#endif
