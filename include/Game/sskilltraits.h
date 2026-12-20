#ifndef HOMM3_SSKILLTRAITS_H
#define HOMM3_SSKILLTRAITS_H

#include "va.h"

#include "secondaryskill.h"

// SSTRAITS lists the Basic, Advanced and Expert descriptions in that order.
struct TSSkillTraits {
    const char* m_name;
    const char* m_levelDescriptions[kNumMasteries];
};
SIZE(TSSkillTraits, 0x10);

bool InitializeSSkillTraitsTable();

// The loader in herodefs.cpp owns the writable array. Readers share
// the original reference to its const rows.
extern const TSSkillTraits (&akSSkillTraits)[kNumSecSkills];

#endif  /* HOMM3_SSKILLTRAITS_H */
