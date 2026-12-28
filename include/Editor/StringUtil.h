// The dialogs' blank-text test and a CString buffer lent to a control.
#ifndef HOMM3_EDITOR_STRINGUTIL_H
#define HOMM3_EDITOR_STRINGUTIL_H

#include "fixed_ints.h"

// True when text is empty or holds only white space.
bool _isspace(const CString& text);

// The artifacts list and the file name prompt lend a CString buffer
// to a Windows control and release it when the operation finishes.
class TStringBuffer {
public:
    TStringBuffer(CString& string, i32 minLength) : _m_string(string), _m_pBuffer(string.GetBuffer(minLength)) {}
    ~TStringBuffer() { _m_string.ReleaseBuffer(); }

    operator LPTSTR() const { return _m_pBuffer; }

private:
    CString& _m_string;
    LPTSTR _m_pBuffer;
};

#endif
