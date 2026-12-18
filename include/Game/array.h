// array.h - E:\gamedcs\array.h, the hand-rolled auto-growing pointer array
// the DirectPlay layer and the multiplayer window both store their records
// in. The template surface and layout come from Dreamcast
// CodeView (field list 0x2967: vfptr@0, step@4, pArray@8, allocSize@0xc,
// size@0x10, total 0x14) and retail confirms the seven-slot virtual order -
// ~/scalar-deleting, Add, Get, Put, Delete, Insert, GetCount - in four
// admitted vtables. The slots hold pointer values as unsigned longs on
// these 32-bit platforms. The DirectPlay field lists give pArray
// CodeView type 0x422, also the type of pTemp in CAutoArray<int>::Add.

// One template serves both instantiations that carry claimed rows, and
// retail arbitrates member by member because they are complementary:
//   dxplay.obj      CAutoArray<CDPlayAddressElement>  ~ 0x499f00, Destroy
//                   0x499f60, Get 0x499fc0, Put 0x499fe0, GetCount 0x49a010
//   multiplayer     CAutoArray<CDPlaySession>         Destroy 0x512570,
//                   Delete 0x5125d0, Insert 0x512610
// The two units' Add/Delete/Insert instantiations ICF-fold onto each other
// in the retail link, so one body has to satisfy both.
#ifndef HOMM3_ARRAY_H
#define HOMM3_ARRAY_H

#include "va.h"

#include <string.h>

template<class T>
class CAutoArray {
public:

    DC_ADDRESS(0x08c118, 0x30)
    DC_ADDRESS(0x103054, 0x30)
    DC_ADDRESS(0x11ff34, 0x30)
    DC_ADDRESS(0x149674, 0x54)
    DC_LOC(37, 7)
    CAutoArray()
    {
        step = 25;
        size = 0;
        allocSize = 0;
        pArray = NULL;
    }

    // Mac retains this CDPlayPlayer instantiation of destroy;
    // UpdateCurrentPlayers calls it explicitly, and the single-selection
    // setup modes reach it through their CAutoArray destructor. Delegating to
    // Destroy keeps Get(i) a virtual call (a destructor would devirtualize
    // it).
    DC_ADDRESS(0x08c148, 0x38)
    DC_ADDRESS(0x103084, 0x38)
    DC_ADDRESS(0x11ff64, 0x38)
    DC_ADDRESS(0x1496c8, 0x50)
    DC_LOC(46, 3)
    virtual ~CAutoArray()
    {
        Destroy(true);
    }

    DC_ADDRESS(0x08bfac, 0x64)
    DC_ADDRESS(0x08c010, 0x58)
    DC_ADDRESS(0x08c068, 0x58)
    DC_ADDRESS(0x08c0c0, 0x58)
    DC_ADDRESS(0x08c180, 0x64)
    DC_ADDRESS(0x149718, 0x88)
    DC_LOC(51, 15)
    void Destroy(bool deleteData = true)
    {
        for (unsigned long i = 0; i < size; ++i) {
            T* pElement = Get(i);
            if (deleteData)
                delete pElement;
        }

        if (pArray)
            delete [] pArray;
        pArray = NULL;
        // FLAGGED FOR CLEANUP (accepted for 100%): `allocSize = 0; size = 0;`
        // (Dreamcast array.h:63/64) measured HandleMPlayerLaunch 84.49%.
        size = allocSize = 0;
    }

    // Dreamcast declares SetStep after Destroy in every instantiation and
    // never calls it; no native image has a body.
    void SetStep(unsigned long newStep);

    // The capacity test compares allocSize against size, allocSize grows
    // BEFORE the allocation so `new` takes the new capacity, the copy is a
    // `memcpy` of size*4 BYTES sharing the `if (pArray)` guard with the
    // delete, and the tail stores through the VIRTUAL Put after the count has
    // already been bumped.
    DC_ADDRESS(0x08c1e4, 0x68)
    DC_ADDRESS(0x1030bc, 0x68)
    DC_ADDRESS(0x11ff9c, 0x68)
    DC_ADDRESS(0x1497a0, 0xb0)
    DC_LOC(73, 19)
    DC_LOC(73, 20)
    virtual bool Add(T* element)
    {
        if (allocSize <= size) {
            allocSize += step;
            unsigned long* pTemp = new unsigned long[allocSize];
            if (pArray) {
                memcpy(pTemp, pArray, size * sizeof(unsigned long));
                delete [] pArray;
            }
            pArray = pTemp;
        }
        ++size;
        return Put(size - 1, element);
    }

    DC_ADDRESS(0x08c24c, 0x14)
    DC_ADDRESS(0x103124, 0x14)
    DC_ADDRESS(0x120004, 0x14)
    DC_ADDRESS(0x149850, 0x26)
    DC_LOC(95, 3)
    DC_LOC(95, 6)
    virtual T* Get(unsigned long elementNbr)
    {
        if (elementNbr >= size)
            return NULL;
        return reinterpret_cast<T*>(pArray[elementNbr]);
    }

    DC_ADDRESS(0x08c260, 0x16)
    DC_ADDRESS(0x103138, 0x16)
    DC_ADDRESS(0x120018, 0x16)
    DC_ADDRESS(0x149878, 0x2a)
    DC_LOC(103, 7)
    DC_LOC(103, 8)
    virtual bool Put(unsigned long elementNbr, T* element)
    {
        if (elementNbr >= size)
            return false;
        pArray[elementNbr] = reinterpret_cast<unsigned long>(element);
        return true;
    }

    // The semantic suffix avoids the C++ keyword delete after case normalization.
    DC_ADDRESS(0x08c278, 0x3a)
    DC_ADDRESS(0x103150, 0x3a)
    DC_ADDRESS(0x120030, 0x3a)
    DC_ADDRESS(0x1498a4, 0x64)
    DC_LOC(113, 11)
    DC_LOC(113, 12)
    virtual bool Delete(unsigned long elementNbr)
    {
        if (elementNbr >= size)
            return false;
        for (unsigned long index = elementNbr; index < size - 1; ++index)
            pArray[index] = pArray[index + 1];
        --size;
        return true;
    }

    DC_ADDRESS(0x08c2b4, 0x6e)
    DC_ADDRESS(0x10318c, 0x6e)
    DC_ADDRESS(0x12006c, 0x6e)
    DC_ADDRESS(0x149908, 0xa2)
    DC_LOC(127, 15)
    DC_LOC(127, 16)
    virtual bool Insert(unsigned long nextElementNbr, T* element)
    {
        if (nextElementNbr >= size)
            return false;
        T* save = Get(size - 1);
        for (unsigned long index = size - 1; index > nextElementNbr; --index)
            pArray[index] = pArray[index - 1];
        Put(nextElementNbr, element);
        Add(save);
        return true;
    }

    DC_ADDRESS(0x08c324, 0x4)
    DC_ADDRESS(0x1031fc, 0x4)
    DC_ADDRESS(0x1200dc, 0x4)
    DC_ADDRESS(0x1499ac, 0xc)
    DC_LOC(144, 1)  // DC stub
    DC_LOC(144, 1)
    virtual unsigned long GetCount() { return size; }

protected:
    unsigned long step;       // +0x04
    unsigned long* pArray;    // +0x08
    unsigned long allocSize;  // +0x0c
    unsigned long size;       // +0x10
};

#endif  /* HOMM3_ARRAY_H */
