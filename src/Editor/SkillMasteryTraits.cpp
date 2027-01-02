// SkillMasteryTraits.cpp - the secondary skill mastery names, basic
// mastery first, filled from skilllev.txt.
#include "Editor/common.h"

#include <string.h>

#include "Editor/TraitNames.h"
#include "herospec.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/Hero.h"

namespace {
THero::TSkillMasteryTraits aHeroSkillMasteryTraitsImp[kNumMasteries];
}

THero::TSkillMasteryTraits* akHeroSkillMasteryTraits = aHeroSkillMasteryTraitsImp;

void InitializeSkillMasteryTraitsTable()
{
    loadTraitNames("skilllev.txt", aHeroSkillMasteryTraitsImp);
}
