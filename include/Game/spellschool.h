// spellschool.h - the magic-school selector domain. HAND-OWNED. The
// artifact.h / herospec.h / prefs.h precedent - a domain type that two
// owners need gets its own header rather than a second definition.
#ifndef HOMM3_SPELLSCHOOL_H
#define HOMM3_SPELLSCHOOL_H

// Magic school selector; get_protection_value takes it, and so does the
// hero-side pair hero::GetSpellSchoolLevel / hero::GetHighestSchool.
enum TSpellSchool {
    const_invalid_school = 0,
    eSchoolAir = 1,
    eSchoolFire = 2,
    eSchoolWater = 4,
    eSchoolEarth = 8,
    eSchoolAll = 15,
    kNumSpellSchools = 4
};

#endif
