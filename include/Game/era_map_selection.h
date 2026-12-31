#ifndef HOMM3_ERA_MAP_SELECTION_H
#define HOMM3_ERA_MAP_SELECTION_H

#include "heroid.h"
#include "playercount.h"
#include <vector>

class CNetPlayerHandler;
class CNetPlayerHandlerPlayer;
class TSingleSelectionWindow;

namespace Era {
// The scenario window can offer more than the sixteen heroes that fit in a
// player record. Keep the complete list per seat, including computer seats.
class MapSelection {
    CNetPlayerHandler& m_players;
    std::vector<THeroID> m_candidates[kNumPlayers];
    bool m_firstRandomMap;

public:
    explicit MapSelection(CNetPlayerHandler& players) : m_players(players), m_firstRandomMap(true) {}
    CNetPlayerHandlerPlayer& seat(int pos);
    THeroID selected(int pos);
    void clear(int pos);
    void add(int pos, THeroID id);
    void rebuild(TSingleSelectionWindow& window, const THeroID* remembered);
    bool taken(int pos, THeroID id);
    bool select(int pos, THeroID id);
    void advance(int pos, int step);
    enum { PageSize = 20 };
    int page(int pos, int requested, THeroID (&shown)[PageSize]);
    void choose(TSingleSelectionWindow& window, int pos, bool heroes);

    // The checkbox is shared by the scenarios. Only generating a random
    // map reads or writes the town, hero and bonus for each seat.
    enum { Remember = 7900 };
    static bool remember();
    static bool setRemember(bool on);
    bool restore(bool conflux, THeroID (&heroes)[kNumPlayers]);
    bool save();
};

// Only while a local scenario is being started from the selection window.
bool startingWithComputers();
}
#endif
