#include "CampaignEditor/resource.h"
#include "EditorResources/EditorPictures.h"

namespace editorresources {

const EditorProgram& campaignEditorProgram()
{
    static const EditorProgram program = {
        "h3ccmped.exe",
        { { IDR_MAINFRAME, "Toolbar.bmp", 4 } },
        { { IDB_SPLASH, "Splash.bmp" } },
        {},
        {},
        { { IDR_MAINFRAME, "CampaignEditor.ico" } },
    };
    return program;
}

}
