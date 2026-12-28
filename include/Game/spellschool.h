#ifndef HOMM3_SPELLSCHOOL_H
#define HOMM3_SPELLSCHOOL_H

// A spell can belong to several schools. The four flags form a mask.
enum TSpellSchool {
    const_invalid_school = 0,
    eSchoolAir = 1,
    eSchoolFire = 2,
    eSchoolWater = 4,
    eSchoolEarth = 8,
    eSchoolAll = eSchoolAir | eSchoolFire | eSchoolWater | eSchoolEarth,
    kNumSpellSchools = 4
};

#endif
