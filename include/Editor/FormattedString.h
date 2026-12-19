// A CString built from a resource ID or a printf format, for the dialogs'
// per-player and per-slot controls.
//
// Evidence: The class name is not recorded. The variadic constructor is a
// __cdecl member taking its object on the stack; it never inlines, so its
// body is a COMDAT emitted with its first user (h3maped 0x402ee7, in the
// ArmyDlg.cpp span).
#ifndef HOMM3_EDITOR_FORMATTEDSTRING_H
#define HOMM3_EDITOR_FORMATTEDSTRING_H

#include <stdarg.h>

#include "va.h"

class TFormattedString : public CString {
public:
    // Evidence: The editors unwind resource strings through the folded
    // derived-class destructor, while adjacent CString temporaries call
    // ~CString directly. The fold leaves the choice of this class for the
    // overload inferred.
    explicit TFormattedString(UINT id) : CString(MAKEINTRESOURCE(id)) {}

    VA(0x00402ee7, 0x36)
    TFormattedString(LPCTSTR lpszFormat, ...)
    {
        va_list argList;
        va_start(argList, lpszFormat);
        FormatV(lpszFormat, argList);
        va_end(argList);
    }
};

#endif  /* HOMM3_EDITOR_FORMATTEDSTRING_H */
