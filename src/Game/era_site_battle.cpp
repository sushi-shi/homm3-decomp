#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "misc.h"
#include "creaturetype.h"
#include "era_creatures.h"
#include "era_events.h"
#include "era_site_battle.h"
#include "army.h"
#include "cmbtmgr.h"
#include "encounter.h"

namespace Era {

LandmarkBattle* LandmarkBattle::s_frame;

LandmarkBattle* LandmarkBattle::enter()
{
    LandmarkBattle* outer = s_frame;
    if (outer) {
        if (outer->m_claimed)
            s_frame = NULL;
        else
            outer->m_claimed = true;
    }
    return outer;
}

void LandmarkBattle::leave(LandmarkBattle* frame)
{
    s_frame = frame;
}

RescueTroops* LandmarkBattle::rescue()
{
    return s_frame ? s_frame->m_rescue : NULL;
}

void LandmarkBattle::retry()
{
    RescueTroops* plan = rescue();
    if (plan) {
        plan->left = plan->generation = 0;
        plan->slot = -1;
    }
}

LandmarkBattle::LandmarkBattle(RescueTroops* plan) : previous(s_frame), m_rescue(plan), m_claimed(false)
{
    s_frame = this;
}

LandmarkBattle::~LandmarkBattle()
{
    s_frame = previous;
}

} // namespace Era
