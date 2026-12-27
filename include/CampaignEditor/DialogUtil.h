// What the campaign editor's dialogs and its document share.
#ifndef HOMM3_CAMPAIGN_EDITOR_DIALOGUTIL_H
#define HOMM3_CAMPAIGN_EDITOR_DIALOGUTIL_H

#include <string>

#include "Dialogs/Dialog.h"
#include "Dialogs/FileDialog.h"

// A message box under the editor's name. It has the sign of a warning
// unless the caller wants another.
i32 showMessage(const std::string& text, dialogs::Buttons buttons = dialogs::Buttons::OK,
                dialogs::Sign sign = dialogs::Sign::Warning);

// The number of the selected item. Without one it is value, what the dialog
// was opened with: a file of another program can have a movie, a hero or an
// artifact that the list does not offer, and it stays as it is until the
// player chooses another. The original never stopped looking for its item.
i32 getChosen(const dialogs::ItemControl& items, i32 value);

// A row of the text file for a kind of file, its description and behind a
// line break its extension: "Text Files (*.txt)\n.txt".
dialogs::FileFilter filterOf(const std::string& text);

// A campaign's texts have line ends of one character, the edits of the
// dialogs of two.
std::string toEditText(const std::string& text);
std::string fromEditText(const std::string& text);

#endif
