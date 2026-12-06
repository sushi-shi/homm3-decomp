#ifndef HOMM3_SSKILLTRAITS_H
#define HOMM3_SSKILLTRAITS_H

#include "secondaryskill.h"

struct TSSkillTraits {
    const char* m_name;
    const char* m_levelNames[3];
};

extern TSSkillTraits g_sSkillTraitsStorage[kNumSecSkills];
extern const TSSkillTraits (&akSSkillTraits)[kNumSecSkills];

#endif
