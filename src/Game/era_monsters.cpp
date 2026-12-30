#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_none.h"
#include "era_skills.h"
#include "era_sites.h"
#include "era_shop.h"
#include "era_hooks.h"
#include "hillfortwindow.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
bool UpgradeVisit::offer(hero* who, bool human) const
{
    int targets[armyGroup::ARMY_GROUP_SLOT_COUNT];
    const int percent = quote(who,targets);
    if (percent < 0)
        return false;
    if (human) {
        THillFortWindow window(this);
        window.CenterWindow(DIALOG_CENTER, DIALOG_CENTER);
        window.DoModal();
        return true;
    }
    if (percent)
        return false;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (targets[i] != eCreatureNone)
            who->heroArmy.armies[i] = TCreatureType(targets[i]);
    return true;
}

// What the visitor's troops become here. The price covers every slot, as a
// share of the ordinary one. Only the local price sheet changes, never the
// upgrade table shared by the Hill Fort and other dwellings.
int UpgradeVisit::quote(const hero* who, int (&targets)[armyGroup::ARMY_GROUP_SLOT_COUNT]) const
{
    bool any = false;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        targets[i] = eCreatureNone;
        const int unit = who ? who->heroArmy.armies[i] : eCreatureNone;
        if (!unitAvailable(unit) || who->heroArmy.numTroops[i] < 1)
            continue;
        const int better = gpGame->get_upgraded_creature_type(TCreatureType(unit));
        for (int slot = 0; slot < 4 && targets[i] == eCreatureNone; ++slot)
            if (unitAvailable(better) && better != unit && better == creatures[slot])
                targets[i] = better;
        any |= targets[i] != eCreatureNone;
    }
    const int percent = any ? heroNumber(HeroNumberOutsideTraining, who, NotSet, NotSet) : NotSet;
    return percent > 300 ? NotSet : percent;
}

float hillRate(const hero* who, int level)
{
    int reduction = discount(who);
    float rate = hill_fort_discount[level >= 0 && level < kNumCreatureLevels ? level : kNumCreatureLevels];
    return reduction ? rate * ((100 - reduction) / 100.0f) : rate;
}


// The scripts ask for the game's own draw (UN:J6): an artifact comes once until
// its class is used up, and a class that the map bans gives one of any class.
// The original never returns when everything is banned; here nothing is found.
int randomArtifact(int category)
{
    const int all = ArtifactClassTreasure | ArtifactClassMinor | ArtifactClassMajor | ArtifactClassRelic;
    for (int id = 0; id < kNumArtifacts; ++id)
        if (!akArtifactTraits[id].m_disabled && (akArtifactTraits[id].m_class & all)
            && !gpGame->reservedArtifactInfo[id])
            return gpGame->GetRandomArtifactId(category);
    return eArtifactNone;
}

// MO:R?/1 reads five unsigned bits. A compliant map stack carries -4
// in the game's signed field and appears to scripts as zero.
enum { MoodMask = 31, CompliantMood = 28 };
int monsterMood(const NewmapCell& cell)
{
    int mood = cell.monster_info.disposition & MoodMask;
    return mood == CompliantMood ? CatalogMoodJoins : mood;
}

static int g_hiringDiscount;

Recruitment::Recruitment(const hero* who) : m_previous(g_hiringDiscount)
{
    g_hiringDiscount = discount(who);
}

Recruitment::~Recruitment() { g_hiringDiscount = m_previous; }

int Recruitment::gold(int price)
{
    return price > 0 ? int((__int64(price) * (100 - g_hiringDiscount)) / 100) : price;
}

}
