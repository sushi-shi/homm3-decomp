#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_classes.h"
#include "era_career.h"
#include "era_engineering.h"
#include "era_actor.h"
#include "era_dialog.h"
#include "era_machines.h"
#include "bridge.h"
#include "state.h"

namespace Era {

enum { kUpgrades=24 };

int upgradeRank(const hero* h,int id)
{
    if (!h || unsigned(h->id)>=kNumHeroes || unsigned(id)>=kUpgrades)
        return 0;
    return min(3,max(0,careerValue(h->id,MachineUpgrades+id)));
}

void engineering(const hero* h,Engineering& plan)
{
    for (int i=0; i<kUpgrades; ++i)
        plan.levels[i]=upgradeRank(h,i);
    plan.maintained=min(1000,max(0,careerValue(h->id,ServiceBonus)));
    plan.resisted=min(1000,max(0,careerValue(h->id,ResistanceBonus)));
}

// 13609 nobody has healed anybody yet.
void clearCare()
{
    for (int i=0; i<4; ++i)
        store(TentHealed,i,0);
}
}
