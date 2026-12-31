#ifndef HOMM3_ERA_UNDRESSED_H
#define HOMM3_ERA_UNDRESSED_H
#include "artifact.h"
#include "hero.h"

namespace Era {

// GetHeroPrimarySkillsWithoutArts takes every item off and puts it back, so
// the bonuses of the item scripts are left out as well.
struct Undressed {
    hero* who;
    type_artifact worn[kNumArtifactSlots];

    explicit Undressed(hero* h): who(h)
    {
        for (int i=0;i<kNumArtifactSlots;++i) {
            worn[i]=h->get_artifact(TArtifactSlot(i));
            if (worn[i].type!=eArtifactNone) h->remove_artifact(TArtifactSlot(i));
        }
    }

    ~Undressed()
    {
        for (int i=0;i<kNumArtifactSlots;++i)
            if (worn[i].type!=eArtifactNone) who->equip_artifact(worn[i],TArtifactSlot(i));
    }
};

}
#endif
