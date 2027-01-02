#ifndef HOMM3_SSKILLTRAITS_H
#define HOMM3_SSKILLTRAITS_H

#include "Platform/Utf8.h"
#include "secondaryskill.h"

// SSTRAITS lists the Basic, Advanced and Expert descriptions in that order.
struct TSSkillTraits {
    utf8::View m_name;
    utf8::View m_levelDescriptions[kNumMasteries];
};

bool InitializeSSkillTraitsTable();

// The loader in herodefs.cpp owns the writable array. Readers share
// the original reference to its const rows.
extern const TSSkillTraits (&akSSkillTraits)[kNumSecSkills];

#endif
