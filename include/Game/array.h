// The network layer keeps records in a table of 32-bit pointer values.
// Delete removes a slot. Destroy(true) also deletes the remaining objects.
#ifndef HOMM3_ARRAY_H
#define HOMM3_ARRAY_H

#include <string.h>

#include "fixed_ints.h"

template<class T>
class CAutoArray {
public:

    CAutoArray()
    {
        step = 25;
        size = 0;
        allocSize = 0;
        pArray = NULL;
    }

    virtual ~CAutoArray()
    {
        Destroy(true);
    }

    void Destroy(bool deleteData = true)
    {
        for (u32 i = 0; i < size; ++i) {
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

    void SetStep(u32 newStep);

    // Grow the table in fixed steps. Put checks the current size, so
    // count the new slot before filling it.
    virtual bool Add(T* element)
    {
        if (allocSize <= size) {
            allocSize += step;
            u32* pTemp = new u32[allocSize];
            if (pArray) {
                memcpy(pTemp, pArray, size * sizeof(u32));
                delete [] pArray;
            }
            pArray = pTemp;
        }
        ++size;
        return Put(size - 1, element);
    }

    virtual T* Get(u32 elementNbr)
    {
        if (elementNbr >= size)
            return NULL;
        return reinterpret_cast<T*>(pArray[elementNbr]);
    }

    virtual bool Put(u32 elementNbr, T* element)
    {
        if (elementNbr >= size)
            return false;
        pArray[elementNbr] = reinterpret_cast<u32>(element);
        return true;
    }

    // The caller keeps responsibility for the removed object.
    virtual bool Delete(u32 elementNbr)
    {
        if (elementNbr >= size)
            return false;
        for (u32 index = elementNbr; index < size - 1; ++index)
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
    virtual bool Insert(u32 nextElementNbr, T* element)
    {
        if (nextElementNbr >= size)
            return false;
        T* save = Get(size - 1);
        for (u32 index = size - 1; index > nextElementNbr; --index)
            pArray[index] = pArray[index - 1];
        Put(nextElementNbr, element);
        Add(save);
        return true;
    }

    virtual u32 GetCount() { return size; }

protected:
    u32 step;
    u32* pArray;
    u32 allocSize;
    u32 size;
};

#endif
