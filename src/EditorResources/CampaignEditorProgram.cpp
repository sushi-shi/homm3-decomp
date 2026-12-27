#include "CampaignEditor/resource.h"
#include "EditorResources/EditorPictures.h"

namespace editorresources {

const EditorProgram& campaignEditorProgram()
{
    static const EditorProgram program = {
        "h3ccmped.exe",
        1212416,
        "93e98214c1d21d320281f3ef6b8db5bb2ab5a1056b84bf0cf34815d01f7533c1",
        { { IDR_MAINFRAME, "Toolbar.bmp", 4 } },
        { { IDB_SPLASH, "Splash.bmp" } },
        {},
        {},
        { { IDR_MAINFRAME, "CampaignEditor.ico" } },
    };
    return program;
}

}
