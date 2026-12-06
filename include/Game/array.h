// HAND-OWNED; ~/scalar-deleting, Add, Get, Put, Delete, Insert, GetCount -
// in four admitted vtables.

#ifndef HOMM3_ARRAY_H
#define HOMM3_ARRAY_H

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

    // Delegating to Destroy keeps Get(i) a virtual call (a destructor would
    // devirtualize it).
    virtual ~CAutoArray()
    {
        Destroy(1);
    }

    void Destroy(unsigned char deleteData = 1)
    {
        for (unsigned long i = 0; i < size; ++i) {
            T* element = Get(i);
            if (deleteData)
                delete element;
        }

        if (pArray)
            delete [] pArray;
        pArray = NULL;
        size = allocSize = 0;
    }

    void SetStep(unsigned long newStep);

    // The capacity test compares allocSize against size, allocSize grows
    // BEFORE the allocation so `new` takes the new capacity, the copy is a
    // `memcpy` of size*4 BYTES sharing the `if (pArray)` guard with the
    // delete, and the tail stores through the VIRTUAL Put after the count has
    // already been bumped.
    virtual bool Add(T* element)
    {
        if (allocSize <= size) {
            allocSize += step;
            T** grown = new T*[allocSize];
            if (pArray) {
                memcpy(grown, pArray, size * sizeof(T*));
                delete [] pArray;
            }
            pArray = grown;
        }
        ++size;
        return Put(size - 1, element);
    }

    virtual T* Get(unsigned long elementNbr)
    {
        if (elementNbr >= size)
            return NULL;
        return pArray[elementNbr];
    }

    virtual bool Put(unsigned long elementNbr, T* element)
    {
        if (elementNbr >= size)
            return false;
        pArray[elementNbr] = element;
        return true;
    }

    virtual bool Delete(unsigned long elementNbr)
    {
        if (elementNbr >= size)
            return false;
        for (unsigned long index = elementNbr; index < size - 1; ++index)
            pArray[index] = pArray[index + 1];
        --size;
        return true;
    }

    virtual bool Insert(unsigned long nextElementNbr, T* element)
    {
        if (nextElementNbr >= size)
            return false;
        T* lastElement = Get(size - 1);
        for (unsigned long i = size - 1; i > nextElementNbr; --i)
            pArray[i] = pArray[i - 1];
        Put(nextElementNbr, element);
        Add(lastElement);
        return true;
    }

    virtual unsigned long GetCount() { return size; }

protected:
    unsigned long step;
    T** pArray;
    unsigned long allocSize;
    unsigned long size;
};

#endif
