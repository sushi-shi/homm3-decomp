#ifndef HOMM3_SPELLSCHOOL_H
#define HOMM3_SPELLSCHOOL_H

// A spell can belong to several schools. The four flags form a mask.
//
// Dreamcast TSpellSchool assigns 4 to both eSchoolWater and the count.
// hero::GetHighestSchool at 0x4e51c0 tests Air, Fire, Earth and Water
// against the hero's secondary skills 15, 14, 17 and 16.
enum TSpellSchool {
    const_invalid_school = 0,
    eSchoolAir = 1,
    eSchoolFire = 2,
    eSchoolWater = 4,
    eSchoolEarth = 8,
    eSchoolAll = eSchoolAir | eSchoolFire | eSchoolWater | eSchoolEarth,
    kNumSpellSchools = 4
};

#endif  /* HOMM3_SPELLSCHOOL_H */
