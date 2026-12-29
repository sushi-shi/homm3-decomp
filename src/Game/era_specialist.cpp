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

static bool specialtyDetail(const hero& h, DetailNote& note)
{
    if (!handles(onHeroSheet) || unsigned(h.id)>=kNumHeroes)
        return false;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[h.id];
    HeroDetail e = {TopicSpecialty};
    adventurer(&h,e.leader);
    strncpy(e.name,h.name,sizeof(e.name)-1);
    e.female = !h.IsMale();
    e.ability = a.m_type;
    e.subject = a.m_subject;
    e.tier = e.upgrade = -1;
    if ((a.m_type==eHeroAbilityCreature || a.m_type==eHeroAbilityCreatureUniversal) && unitAvailable(a.m_subject)) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[a.m_subject];
        e.tier = t.level;
        e.attack = t.attackSkill;
        e.defense = t.defenseSkill;
        e.upgrade = hillFort(a.m_subject);
    }
    const char* text = a.m_longText ? a.m_longText : "";
    if (strlen(text)>=sizeof(e.base)) {
        report("The description of a hero's specialty is too long and stays unchanged");
        return false;
    }
    strcpy(e.base,text);
    return heroDetail(h,e,note);
}

const char* specialtyNote(const hero* h)
{
    static char s_text[sizeof(((DetailNote*)0)->text)];
    if (!h || unsigned(h->id)>=kNumHeroes)
        return "";
    DetailNote note;
    if (!specialtyDetail(*h,note))
        return akHeroSpecificAbilities[h->id].m_longText;
    strcpy(s_text,note.text);
    return s_text;
}

// A right click on a hero in battle.
bool showSpecialty(const combatManager& b, int side)
{
    DetailNote note;
    if (unsigned(side)>=2 || !b.Heroes[side] || !specialtyDetail(*b.Heroes[side],note))
        return false;
    NormalDialog(note.text,NORMAL_DIALOG_POPUP,-1,-1,note.picture,note.item);
    return true;
}

static int s_free = eSpellNone;

FreeSpell::FreeSpell(int spell) : m_outer(s_free) { s_free = spell; }
FreeSpell::~FreeSpell() { s_free = m_outer; }
bool freeSpell(int spell) { return spell==s_free; }
}
