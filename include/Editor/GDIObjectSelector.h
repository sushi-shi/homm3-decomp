// The constructor throws its TError when the selection fails; the
// destructor selects the previous object back. The header and member
// names are not recorded.
#ifndef HOMM3_EDITOR_GDIOBJECTSELECTOR_H
#define HOMM3_EDITOR_GDIOBJECTSELECTOR_H

#include "exceptions.h"

class TGDIObjectSelectorError : public TRuntimeError {
public:
    TGDIObjectSelectorError();
};

template <class T>
class TGDIObjectSelector {
public:
    class TError : public TGDIObjectSelectorError {
    public:
        TError() {}
    };

    TGDIObjectSelector(CDC* pDC, T* pObject)
        : _m_pDC(pDC)
    {
        _m_pOldObject = _m_pDC->SelectObject(pObject);
        if (_m_pOldObject == NULL)
            throw TError();
    }

    ~TGDIObjectSelector() { _m_pDC->SelectObject(_m_pOldObject); }

private:
    CDC* _m_pDC;
    T* _m_pOldObject;
};

#endif
