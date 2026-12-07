#ifndef HOMM3_SPELLEFFECT_TRAITS_H
#define HOMM3_SPELLEFFECT_TRAITS_H

#include "va.h"
#include "spelleffect_type.h"

// The spell-effect table's row and the table itself, in a header of their
// own: spelldefs.cpp defines the table and the combat headers read it, but
// the units that only reach armygrp.h (TSpellEffectID) do not see it. The
// campaign editor's bytes show this: its units reach armygrp.h through the
// Editor headers, and with the row declared there TCampaignMapWnd::
// initialUpdate's handle state moves off retail (100 -> 98.78); before the
// table moved to spelldefs.cpp the row lived in cmbtmgr.h, which no editor
// unit includes.
//
// One spell-effect row, at .rdata 0x641e08 with a TWELVE-byte stride.
// Two retail bodies fix the layout between them and neither needs the
// other: LoadSpellEffect (0x5a92f0) forms `[12*effect + 0x641e08]` and
// hands +0 to ResourceManager::GetSprite, so +0 is a .def sprite name;
// PowEffect (0x468990) forms the same row and hands +4 to the
// Immersion helper at 0x4b69f0, so +4 is a force-feedback effect name.
// The remaining dword is unread by anything decoded here and stays a
// pad. The Dreamcast record is EIGHT bytes (m_name at 0), so the +4 Immersion slot is a
// retail insertion and its name is a bootstrap invention.
struct TSpellEffectTraits {
public:
    const char* m_name;  // +0x0, the .def sprite
    const char* m_immName;  // +0x4, the Immersion effect
    // +0x8: army::DrawToBuffer (0x43e140)
    // reads it as the pow overlay's placement word - bits 0..3 select
    // a TSpellEffectPlacement anchor mode over the stack and bit 8 is
    // the draw-alpha flag it hands to DrawSpellEffect.
    unsigned int m_flags;  // +0x8
};
SIZE(TSpellEffectTraits, 0xc);
extern const TSpellEffectTraits akSpellEffectTraits[kNumSpellEffects];

#endif  /* HOMM3_SPELLEFFECT_TRAITS_H */
