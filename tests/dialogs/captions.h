// Which text of the installed game goes where in the editors' dialogs and
// menus, for the gallery. The dialog classes will say so themselves.
#ifndef HOMM3_TESTS_CAPTIONS_H
#define HOMM3_TESTS_CAPTIONS_H

#include "fixed_ints.h"

#include <vector>

struct CaptionRow {
    i32 dialog;
    i32 control; // 0 for the title
    i32 row;     // of editor.txt or CmpEditr.txt
    i32 number = 1; // what a "%d" in the text stands for
};

extern const std::vector<CaptionRow> kMapCaptions;
extern const std::vector<CaptionRow> kCampaignCaptions;
extern const std::vector<std::vector<i32>> kMapMenus;
extern const std::vector<std::vector<i32>> kCampaignMenus;

#endif
