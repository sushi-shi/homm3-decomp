// What the campaign editor's dialogs and its document share.
#ifndef HOMM3_CAMPAIGN_EDITOR_DIALOGUTIL_H
#define HOMM3_CAMPAIGN_EDITOR_DIALOGUTIL_H

#include "Platform/Utf8.h"

#include "Dialogs/Dialog.h"

// A message box under the editor's name. It has the sign of a warning
// unless the caller wants another.
i32 showMessage(const utf8::Text& text, dialogs::Buttons buttons = dialogs::Buttons::OK,
                dialogs::Sign sign = dialogs::Sign::Warning);

// A campaign's texts have line ends of one character, the edits of the
// dialogs of two.
utf8::Text toEditText(utf8::Text text);
utf8::Text fromEditText(utf8::Text text);

#endif
