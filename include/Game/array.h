// The network layer keeps records in a table of 32-bit pointer values.
// Delete removes a slot. Destroy(true) also deletes the remaining objects.
#ifndef HOMM3_ARRAY_H
#define HOMM3_ARRAY_H

#include "va.h"

#include <string.h>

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

    void SetStep(unsigned long newStep);

    // Grow the table in fixed steps. Put checks the current size, so
    // count the new slot before filling it.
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

    virtual T* Get(unsigned long elementNbr)
    {
        if (elementNbr >= size)
            return NULL;
        return reinterpret_cast<T*>(pArray[elementNbr]);
    }

    virtual bool Put(unsigned long elementNbr, T* element)
    {
        if (elementNbr >= size)
            return false;
        pArray[elementNbr] = reinterpret_cast<unsigned long>(element);
        return true;
    }

    // The caller keeps responsibility for the removed object.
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

    virtual unsigned long GetCount() { return size; }

protected:
    unsigned long step;
    unsigned long* pArray;
    unsigned long allocSize;
    unsigned long size;
};

#endif
