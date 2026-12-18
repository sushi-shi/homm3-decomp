// sskilltraits.h - canonical secondary-skill trait table ABI.
#ifndef HOMM3_SSKILLTRAITS_H
#define HOMM3_SSKILLTRAITS_H

#include "va.h"

#include "secondaryskill.h"

// The 28 secondary-skill rows loaded by herodefs.obj. Rollover text
// independently proves the 16-byte stride and name at +0; retail's loader
// fills the three mastery descriptions (SSTRAITS' Basic, Advanced and
// Expert texts, kept in aDescAutoStrs) at +4/+8/+c; every reader shows one
// as a dialog body.
struct TSSkillTraits {
    const char* m_name;
    const char* m_levelDescriptions[3];
};
SIZE(TSSkillTraits, 0x10);

bool InitializeSSkillTraitsTable();

// The loader in herodefs.cpp owns the writable array. Readers share
// the original reference to its const rows.
extern const TSSkillTraits (&akSSkillTraits)[kNumSecSkills];

#endif  /* HOMM3_SSKILLTRAITS_H */
