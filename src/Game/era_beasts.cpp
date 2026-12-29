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
#include "advmgr.h"
#include "spelldefs.h"
#include "townmgr.h"
#include "misc.h"
#include "era.h"
#include "era_language.h"
#include "era_wog_text.h"
#include "era_beasts.h"
#include "era_changes.h"
#include "era_ranks.h"
#include "era_mixed.h"
#include "era_dialog.h"
#include "era_repairs.h"
#include "era_frame.h"
#include "era_window.h"
#include "inputmgr.h"
#include "textwdgt.h"
#include "era_career.h"
#include "era_creatures.h"
#include "era_commanders.h"
#include "era_gear.h"
#include "era_officers.h"
#include "era_options.h"
#include "era_rules.h"
#include "era_store.h"
#include "era_world_impl.h"
#include "era_sites.h"
#include "era_calendar.h"
#include "army.h"
#include "cmbtmgr.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <stdlib.h>
#include <string>

namespace Era {

static bool s_blocked;

// The Gold Tower Arrow of the besieger silences the towers. The player who
// commands them hears of it once in a battle, in the engine's own words.
void towersBlocked(const combatManager& battle)
{
    if (s_blocked || battle.IsQuickCombat())
        return;
    s_blocked = true;
    NormalDialog("##### blockedes Towers.", NORMAL_DIALOG_DEFAULT);
}

void towersFree() { s_blocked = false; }

// CalcHideArea (0x7544BF). A hero with mana to spare pays for the darkness at
// the start of the turn.
static int shroud(hero* who, bool pay)
{
    // GEM's prima.dll replaces the raw Knowledge read at 0x7544E8.
    // Bytes 250 to 255 count as one before WoG applies its minimum of two.
    const int knowledge = max(2, archRepairs() ? who->GetPrimarySkill(ePriSkillKnowledge) :
                                                who->GetStoredPrimarySkill(ePriSkillKnowledge));
    const int mana = max(0, int(who->mana));
    const bool spare = mana > knowledge*10;
    int radius = 0;
    for (int n = spare ? knowledge : mana/10; n > 1; n /= 2)
        ++radius;
    if (pay && spare)
        who->mana = short(mana - radius);
    return max(1, radius);
}

// A hero with Darkness Dragons covers the land behind and around them. Allies
// keep their sight (MakeDarkness and HeroCheck, 0x7546BC and 0x754584).
static void cover(hero* who, int x, int y, bool pay)
{
    gpGame->ResetVisibility(x, y, who->mapZ, who->playerOwner, shroud(who, pay));
    gpGame->ResetAllPlayerVisibility();
}

// Darkness Dragons or Nagash's specialty.
static bool dark(const hero* who)
{
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    return who->heroArmy.IsMember(eCreatureDarknessDragon) ||
        (a.m_type == eHeroAbilityWoG && a.m_subject == eWoGDarkness);
}

void darken(hero* who, int x, int y)
{
    if (plugins() && who && who->playerOwner >= 0 && dark(who))
        cover(who, x, y, false);
}

// CorrectDwellings (0x7058ED): the day decides which Messengers a visitor meets.
// Only an unclaimed dwelling posts its own guard on a visit. Leave a
// player's garrison and the normal weekly growth alone after capture.
void changeMessengers(const NewmapCell& cell, const type_point& point)
{
    if (cell.type != CREATURE_GENERATOR_1 || cell.objectIndex != 93 || !plugins())
        return;
    const int id = gpGame->GetGeneratorId(point.x, point.y, point.z);
    if (id < 0)
        return;
    generator& home = gpGame->generatorPool[id];
    // GetCurDate (0x7103D2) uses the full day count even past day 32767.
    const int today = (gpGame->month - 1) * DAYS_PER_MONTH + (gpGame->week - 1) * DAYS_PER_WEEK + gpGame->day;
    const TCreatureType type = TCreatureType(eCreatureFireMessenger + today % 4);
    home.type[0] = type;
    if (home.get_owner() == NO_PLAYER) {
        home.guards.armies[0] = type;
        home.guards.numTroops[0] = 10;
    }
}

static void removeTroops(const type_point& point, const type_point* movedTo)
{
    if (!plugins())
        return;
    const int key = tile(point);
    if (const int loot = read(MonsterLoot,key)) {
        if (movedTo)
            store(MonsterLoot,tile(*movedTo),loot);
        store(MonsterLoot,key,0);
    }
    Store::follow(World::squareOf(point.x,point.y,point.z),
                  movedTo ? World::squareOf(movedTo->x,movedTo->y,movedTo->z) : -1);
    removeMix(point,movedTo);
}

void forgetTroops(const type_point& point)
{
    removeTroops(point,NULL);
}

void moveTroops(const type_point& from, const type_point& to)
{
    if (from == to)
        return;
    forgetTroops(to);
    removeTroops(from,&to);
}

// The start of a player's turn (0x705457).
void beastMorning(int player)
{
    if (!plugins() || player < 0 || player >= kNumPlayers)
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->playerOwner == player && dark(who))
            cover(who, who->mapX, who->mapY, true);
    }
}

}
