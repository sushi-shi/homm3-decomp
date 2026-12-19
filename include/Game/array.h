// The network layer keeps records in a table of 32-bit pointer values.
// Delete removes a slot. Destroy(true) also deletes the remaining objects.
//
// Evidence: Dreamcast 0x2967 gives the field order and the unsigned long
// slots. The four Windows vtables agree on the seven virtual methods.
// The address and session versions share Add, Delete and Insert.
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

    // Evidence: The Mac calls Destroy both directly from
    // UpdateCurrentPlayers and through the player-array destructor.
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
        allocSize = 0;
        size = 0;
    }

    // Dreamcast declares SetStep after Destroy in every instantiation and
    // never calls it; no native image has a body.
    void SetStep(unsigned long newStep);

    // Grow the table in fixed steps. Put checks the current size, so
    // count the new slot before filling it.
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

    // The caller keeps responsibility for the removed object.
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

    // Insert before an existing slot. Save the last pointer until Add
    // can make room for it, since this table may already be full.
    //
    //     Insert(1, X)     A B C D      save D
    //                      A B B C      shift from the right
    //                      A X B C      Put(1, X)
    //                      A X B C D    Add(D)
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
