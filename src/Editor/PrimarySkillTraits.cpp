// The primary skill names, filled from priskill.txt.
#include "Editor/common.h"

#include <string.h>

#include "Editor/TraitNames.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/Hero.h"

namespace {
THero::TPrimarySkillTraits aHeroPrimarySkillTraitsImp[kNumPrimarySkills];
}

THero::TPrimarySkillTraits* akHeroPrimarySkillTraits = aHeroPrimarySkillTraitsImp;

void InitializePrimarySkillTraitsTable()
{
    loadTraitNames("priskill.txt", aHeroPrimarySkillTraitsImp);
}
