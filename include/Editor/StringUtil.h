// The dialogs' blank-text test and a CString buffer lent to a control.
//
// Evidence: The header's name is not recorded. Loki's port declares
// _isspace(string) in its GTK bridge; the dialogs pass their DDX CStrings
// by reference (h3maped 0x455d02, the first function of the
// HeroPrototypePropsGeneralPage.cpp span).
#ifndef HOMM3_EDITOR_STRINGUTIL_H
#define HOMM3_EDITOR_STRINGUTIL_H

#include "va.h"

// True when text is empty or holds only white space.
bool _isspace(const CString& text);

// The artifacts list and the file name prompt lend a CString buffer
// to a Windows control and release it when the operation finishes.
class TStringBuffer {
public:
    TStringBuffer(CString& string, int minLength) : _m_string(string), _m_pBuffer(string.GetBuffer(minLength)) {}
    VA(0x00405101, 0xa)
    ~TStringBuffer() { _m_string.ReleaseBuffer(); }

    operator LPTSTR() const { return _m_pBuffer; }

private:
    CString& _m_string;
    LPTSTR _m_pBuffer;
};

#endif  /* HOMM3_EDITOR_STRINGUTIL_H */
