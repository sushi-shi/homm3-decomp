// videogamestate.h - the values the code tests on g_installedGameContext, the
// installed-game context (gamecontext.h).
#ifndef HOMM3_VIDEOGAMESTATE_H
#define HOMM3_VIDEOGAMESTATE_H

// The installed product g_installedGameContext selects: the row of
// g_gameContextFeatures (which map formats, indexed by EGameVersion, the
// install can play) and of g_resourceArchiveProfiles (which archives it
// opens), and the value a player announces in CNetPlayerInfo::m_version.
// The feature masks name the four rows: 1 plays Restoration of Erathia maps
// only, 3 adds Armageddon's Blade, 5 is Shadow of Death without Armageddon's
// Blade maps, 15 is Complete, the value the retail binding starts at. The
// readers agree: AB and COMPLETE open the h3ab_ahd expansion archives
// (LoadAnimHeaders / LoadSoundHeaders), SOD and COMPLETE lift the Smacker
// pin on VIDEO_ID_CREDITS (VideoPlay / VideoOpen; a dead test, since the
// Credits row never asks for Bink), the lobby
// maps SOD and COMPLETE to a Shadow of Death random map and AB to an
// Armageddon's Blade one, and the map editor offers the Conflux alignment
// only under COMPLETE (h3maped 0x473db5). Not EGameVersion: a context is
// converted to a version, and the feature bits are indexed by one. Names
// are descriptive; no native spelling survives.
enum EGameContext {
    GAME_CONTEXT_ROE = 0,
    GAME_CONTEXT_AB = 1,
    GAME_CONTEXT_SOD = 2,
    GAME_CONTEXT_COMPLETE = 3
};

// The installed-game context cell (.bss 0x69923c), bound to the Complete
// default at startup; gamecontext.cpp owns the definition.
extern int& g_installedGameContext;

#endif  // HOMM3_VIDEOGAMESTATE_H
