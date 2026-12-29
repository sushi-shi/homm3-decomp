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
#include "era_skills.h"
#include "era_sites.h"
#include "era_shop.h"
#include "era_visits.h"
#include "era_dialog.h"
#include "era_window.h"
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
    int targets[7];
    const int percent = quote(who,human,targets);
    if (percent < 0)
        return false;
    if (human) {
        THillFortWindow window(this);
        window.CenterWindow(-1, -1);
        window.DoModal();
        return true;
    }
    if (percent)
        return false;
    for (int i = 0; i < 7; ++i)
        if (targets[i] != eCreatureNone)
            who->heroArmy.armies[i] = TCreatureType(targets[i]);
    return true;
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
    return -1;
}

// A seeded site asks for a particular class and can exclude items that
// would trivialize travel. Never reserve a rejected artifact or substitute
// a more valuable class when the whole requested class is banned.
int siteArtifact(int category, const int* excluded)
{
    int eligible[kNumArtifacts], available[kNumArtifacts];
    int total = 0, left = 0;
    for (int id=eArtifactCentaursAxe; id<kNumArtifacts; ++id) {
        const TArtifactTraits& t = akArtifactTraits[id];
        if (t.m_disabled || !(t.m_class & category) || gpGame->reservedArtifactInfo[id] ||
            (excluded && excluded[id]))
            continue;
        eligible[total++] = id;
        if (!gpGame->artifactAllocInfo[id])
            available[left++] = id;
    }
    if (!total)
        return eArtifactNone;
    if (!left)
        for (int i=0; i<total; ++i) {
            gpGame->artifactAllocInfo[eligible[i]] = false;
            available[left++] = eligible[i];
        }
    const int chosen = available[left == 1 ? 0 : Random(0,left-1)];
    gpGame->artifactAllocInfo[chosen] = true;
    return chosen;
}

// MO:R?/1 reads five unsigned bits. A compliant map stack carries -4
// in the game's signed field and appears to scripts as zero.
int monsterMood(const NewmapCell& cell)
{
    int mood = cell.monster_info.disposition & 31;
    return mood == 28 ? 0 : mood;
}

int monsterGiftAt(const type_point& point)
{
    int item = read(MonsterLoot, tile(point)) - 1;
    return item >= 0 && item < kNumArtifacts && akArtifactTraits[item].m_name ? item : -1;
}

void announceMonster(NewmapCell* cell, const type_point& point)
{
    if (!handles(onAdventureQuery))
        return;
    int id = monsterGiftAt(point);
    if (id < 0 || !unitAvailable(cell->objectIndex))
        return;
    AdventureQuery e = {{{0}}};
    e.purpose = QueryPurposeNotice;
    e.band.count = cell->monster_info.qty;
    strncpy(e.band.name, GetArmyName(TCreatureType(cell->objectIndex), e.band.count), sizeof(e.band.name) - 1);
    strncpy(e.band.item, akArtifactTraits[id].m_name, sizeof(e.band.item) - 1);
    AdventureQueryResult r = {0};
    if (queryAdventure(e,r,NULL,*cell,point,giCurPlayer) && r.hint[0])
        NormalDialog(r.hint, NORMAL_DIALOG_DEFAULT, -1, -1, RES_MONSTER,
                     cell->objectIndex, RES_ARTIFACT, id, -1, 0, -1, 0);
}

// LootChoice: 0 asks and 1 collects without asking, 2 asks and -1 leaves the
// resources without asking. 0 and 1 remember a yes, 2 and -1 a no, and that is
// the row marked at first the next time.
bool lootReminder(int owner)
{
    if (!handles(onLootReminder) || owner < 0 || owner >= kNumPlayers)
        return false;
    const int decision = read(LootChoice, owner);
    if (decision != 1 && decision != -1)
        return false;
    LootReminder e = {owner};
    LootReminderResult r = {{0}};
    if (!emit(e, r) || !r.prompt[0])
        return false;
    const char* labels[2] = { r.enable, r.leave };
    if (askRadio(r.prompt, labels, 2, 0) == 0)
        store(LootChoice, owner, decision == 1 ? 0 : 2);
    return true;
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
