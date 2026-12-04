// prefs.h - the preferences block misc.obj reads from and writes to the
// registry (retail .bss 0x698758).

// Original DC names: configStruct and gConfig (ReadPrefs, misc.cpp:526).
// Consumers include this header to access the one preferences object;
// its volume, display and multiplayer fields must not have separate storage.
#ifndef HOMM3_PREFS_H
#define HOMM3_PREFS_H

#include "va.h"

// Extent is byte-proven by ReadPrefs' own `mov ecx,0x35 / xor eax,eax /
// rep stosd` at 0x698758: 53 dwords = 212 bytes, so
// 0x698758..0x69882b inclusive is ONE object, and every interior
// address misc.obj touches lands inside it - which is what makes them
// MEMBERS and not neighbours.

// Original DC windowConfig (type 0x3ee5), embedded as configStruct::wc.
// Its four int fields own the main-game window's menu, position and mode.
struct windowConfig {
    int bShowMenu;
    int winX;
    int winY;
    int bFullScreen;
};
SIZE(windowConfig, 16);

struct configStruct {
    // Original DC member: int walkSpeed[2]. Index 0 is "Computer Walk
    // Speed" and 1 is "Walk Speed"; animate_move indexes it with the local
    // human flag (`[eax*4+0x698758]`).
    int walkSpeed[2];             // +0x00
    int musicOn;              // +0x08  "Music Volume"
    int soundOn;              // +0x0c  "Sound Volume"
    int lastMusicVolume;          // +0x10  "Last Music Volume"
    int lastSoundVolume;          // +0x14  "Last Sound Volume"
    int AutoSave;                 // +0x18  "Autosave"
    int ShowRoute;                // +0x1c  "Show Route"
    int MoveReminder;             // +0x20  "Move Reminder"
    int QuickCombat;              // +0x24  "Quick Combat"
    int VideoSubtitles;           // +0x28  "Video Subtitles"
    int TownOutlines;             // +0x2c  "Town Outlines"
    int AnimateSpellBook;         // +0x30  "Animate SpellBook"
    int WindowScrollSpeed;        // +0x34  "Window Scroll Speed"
    int BlackoutComputer;         // +0x38  "Blackout Computer"
    int AutoCreatures;      // +0x3c  "Combat Auto Creatures"
    int AutoSpells;         // +0x40  "Combat Auto Spells"
    int AutoCatapult;           // +0x44  "Combat Catapult"
    int AutoBallista;           // +0x48  "Combat Ballista"
    int AutoFirstAidTent;       // +0x4c  "Combat First Aid Tent"
    int PreferBink;                // +0x50  "Bink Video"
    windowConfig wc;    // +0x54  original wc; four ints through +0x60
    int bCombatShowEntireGrid;           // +0x64  "Show Combat Grid"
    int bCombatShowMouseHex;       // +0x68  "Show Combat Mouse Hex"
    int iCombatGridLevel;         // +0x6c  "Combat Shade Level"
    int iCombatViewArmy;      // +0x70  "Combat Army Info Level"
    char cDOSDigitalDriver[13];    // +0x74
    char cDOSMIDIDriver[13];       // +0x81
    char bDontTryRedbook;          // +0x8e
    // DC configStruct::bFirstInstall (+0x8f) is primitive 0x70, plain char.
    char bFirstInstall;            // +0x8f  masked to one bit by CheckConfigFile
    // Three-character id GenerateUniqueSystemID draws when the stored one
    // is shorter; it names this machine's RMT%sRC/RD/SC.BIN files below.
    // Original Dreamcast cUniqueSystemID.
    char cUniqueSystemID[4];        // +0x90  "Unique System ID"
    int iCombatSpeed;              // +0x94  "Combat Speed"
    char cCurRemoteReceive[13];              // +0x98  "RMT%sRC.BIN" destination
    char cRemoteReceiveDiff[13];              // +0xa5  "RMT%sRD.BIN" destination
    char cCurRemoteSend[13];              // +0xb2  "RMT%sSC.BIN" destination
    char cNetName[21];  // +0xbf  "Network Default Name"
};
SIZE(configStruct, 212);

// Definition + DATA claim in src/Game/misc.cpp.
extern configStruct gConfig;

// Four dwords at 0x699524..0x699530, OUTSIDE the prefs block (it ends
// at 0x69882b), so they are separate globals and not members. Their names are
// published by Dreamcast CodeView and their roles/addresses are independently
// confirmed by the retail preference I/O and oldmain benchmark block.
// Definitions + DATA claims in src/Game/misc.cpp.
extern int gbFirstTimeThrough;  // 0x699524, "First Time"
extern int giTestDecomp;        // 0x699528, "Test Decomp"
extern int giTestRead;          // 0x69952c, "Test Read"
extern int giTestBlit;          // 0x699530, "Test Blit"

#endif  /* HOMM3_PREFS_H */
