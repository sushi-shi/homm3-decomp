// What the campaign editor's dialogs and its document share.
#ifndef HOMM3_CAMPAIGN_EDITOR_DIALOGUTIL_H
#define HOMM3_CAMPAIGN_EDITOR_DIALOGUTIL_H

#include <string>

#include "Dialogs/Dialog.h"

// A message box under the editor's name. It has the sign of a warning
// unless the caller wants another.
i32 showMessage(const std::string& text, dialogs::Buttons buttons = dialogs::Buttons::OK,
                dialogs::Sign sign = dialogs::Sign::Warning);

// A campaign's texts have line ends of one character, the edits of the
// dialogs of two.
std::string toEditText(std::string text);
std::string fromEditText(std::string text);

#endif
