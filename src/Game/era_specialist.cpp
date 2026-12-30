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
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_specialist.h"
#include "era_hero_view.h"
#include "era_career.h"
#include "era_arcana.h"
#include "era_hooks.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

int commandAbility(const hero& h) { return heroNumber(HeroNumberOfficerGifts,&h,0) & 32767; }

const char* specialtyNote(const hero* h)
{
    static char s_text[1400];
    if (!h || unsigned(h->id)>=kNumHeroes)
        return "";
    const char* text = akHeroSpecificAbilities[h->id].m_longText;
    strncpy(s_text,text ? text : "",sizeof(s_text)-1);
    specialtyNote(*h,s_text,sizeof(s_text));
    return s_text;
}

// A right click on a hero in battle, unless the game's own box says enough.
bool showSpecialty(const combatManager& b, int side)
{
    if (unsigned(side)>=2 || !b.Heroes[side])
        return false;
    const char* usual = akHeroSpecificAbilities[b.Heroes[side]->id].m_longText;
    const char* text = specialtyNote(b.Heroes[side]);
    if (!usual || !strcmp(text,usual))
        return false;
    NormalDialog(text,NORMAL_DIALOG_POPUP);
    return true;
}

static int s_free = eSpellNone;

FreeSpell::FreeSpell(int spell) : m_outer(s_free) { s_free = spell; }
FreeSpell::~FreeSpell() { s_free = m_outer; }
bool freeSpell(int spell) { return spell==s_free; }
}
