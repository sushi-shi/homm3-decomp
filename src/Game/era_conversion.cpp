#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "mapcell.h"
#include "hero.h"
#include "town.h"
#include "era.h"
#include "era_choices.h"
#include "era_conversion.h"

namespace Era {

// FixAllDblHeroes (crexpo.cpp 4300, 0x7258DF) runs before the experience
// options are checked. The records of mobile heroes, taverns and town
// occupants can disagree after a change of owner.
static void repairMobileHero(hero& who, THeroID id)
{
    for (int p = 0; p < kNumPlayers; ++p) {
        playerData& player = gpGame->player[p];
        if (gpGame->playerDead[p] || unsigned(player.numHeroes) > playerData::HERO_SLOT_COUNT)
            continue;
        const bool owned = who.playerOwner != NO_PLAYER;
        const bool ours = owned && player.color == who.playerOwner;
        if (owned) {
            for (int offer = 0; offer < playerData::TAVERN_RECRUIT_COUNT; ++offer)
                if (player.recruits[offer] == id)
                    player.recruits[offer] = eHeroNone;
        }
        bool found = false;
        for (int slot = 0; slot < player.numHeroes; ++slot) {
            if (player.heroes[slot] != id)
                continue;
            if (ours && !found) {
                found = true;
                continue;
            }
            for (int i = slot + 1; i < player.numHeroes; ++i)
                player.heroes[i - 1] = player.heroes[i];
            player.heroes[--player.numHeroes] = eHeroNone;
            --slot;
            if (!owned || ours)
                who.restore_cell();
        }
        if (!ours || found)
            continue;
        // A garrison hero belongs to a town. Keep checking later seats
        // for stale mobile entries and tavern offers for this hero.
        for (int cityIndex = 0; cityIndex < gpGame->townPool.size(); ++cityIndex) {
            const town& city = gpGame->townPool[cityIndex];
            if (city.playerOwner == who.playerOwner && city.garrisonHero == id) {
                found = true;
                break;
            }
        }
        if (found)
            continue;
        if (player.numHeroes < playerData::HERO_SLOT_COUNT) {
            player.heroes[player.numHeroes++] = id;
        } else {
            who.playerOwner = NO_PLAYER;
            who.restore_cell();
            p = -1; // Check the lists again as an unowned hero.
        }
    }
}

static int rosterTeam(int player)
{
    return unsigned(player) < kNumPlayers ? gpGame->GetTeam(player) : CatalogTeamNone;
}

void repairHeroLists()
{
    if (!plugins())
        return;
    int i, j;
    for (i = 0; i < kNumHeroes; ++i) {
        const THeroID id = THeroID(i);
        hero& who = gpGame->heroPool[i];
        repairMobileHero(who, id);
        for (j = 0; j < gpGame->townPool.size(); ++j) {
            town& city = gpGame->townPool[j];
            if (city.garrisonHero != id && city.occupyingHero != id)
                continue;
            if (who.playerOwner != NO_PLAYER && city.playerOwner != who.playerOwner &&
                    rosterTeam(city.playerOwner) == rosterTeam(who.playerOwner))
                continue;
            if (who.playerOwner != NO_PLAYER && city.playerOwner == who.playerOwner &&
                    city.get_location() == who.get_location()) {
                if (city.garrisonHero == city.occupyingHero) {
                    city.occupyingHero = eHeroNone;
                    who.restore_cell();
                }
                continue;
            }
            if (city.garrisonHero == id)
                city.garrisonHero = eHeroNone;
            if (city.occupyingHero == id) {
                city.occupyingHero = eHeroNone;
                who.restore_cell();
            }
        }
    }
    for (i = 0; i < kNumPlayers; ++i) {
        playerData& player = gpGame->player[i];
        if (!gpGame->playerDead[i] && player.numHeroes >= 0)
            for (j = player.numHeroes; j < playerData::HERO_SLOT_COUNT; ++j)
                player.heroes[j] = eHeroNone;
    }
    for (i = 0; i < gpGame->townPool.size(); ++i) {
        town& city = gpGame->townPool[i];
        if (city.mapX >= MAP_WIDTH || city.mapY >= MAP_HEIGHT || city.mapZ >= gpGame->GetNumMapLevels())
            continue;
        NewmapCell& tile = *gpGame->get_cell(city.get_location());
        if (tile.type != HERO || unsigned(tile.GetHeroId()) >= kNumHeroes ||
                gpGame->heroPool[tile.GetHeroId()].get_location() == city.get_location())
            continue;
        tile.type = TOWN;
        tile.extraInfo = i;
        tile.is_trigger = true;
        city.occupyingHero = eHeroNone;
    }
}
} // namespace Era
