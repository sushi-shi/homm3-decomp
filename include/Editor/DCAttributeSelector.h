// Sets one of a DC's attributes for a scope and restores the previous
// value when it goes out of scope. The attribute is a template argument:
// the CDC member that sets it. The rulers keep the text and background
// colours with it.
#ifndef HOMM3_EDITOR_DCATTRIBUTESELECTOR_H
#define HOMM3_EDITOR_DCATTRIBUTESELECTOR_H

#include "va.h"

template <class T, T (CDC::*pfnSet)(T)>
class TDCAttributeSelector {
public:
    TDCAttributeSelector(CDC* pDC, T value) : _m_pDC(pDC), _m_oldValue((pDC->*pfnSet)(value)) {}

    ~TDCAttributeSelector() { (_m_pDC->*pfnSet)(_m_oldValue); }

private:
    CDC* _m_pDC;
    T _m_oldValue;
};

typedef TDCAttributeSelector<COLORREF, &CDC::SetTextColor> TTextColorSelector;
typedef TDCAttributeSelector<COLORREF, &CDC::SetBkColor> TBkColorSelector;

#endif
