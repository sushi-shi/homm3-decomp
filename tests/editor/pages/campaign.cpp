// Plays pages/campaign.steps in the campaign editor:
//
//     homm3_editor_page_campaign campaign.steps PICTURES CAMPAIGN COPY
//
// CAMPAIGN is one of the installed game's archives, H3bitmap.lod/Good1.h3c. The
// steps find it in the player's folder, and COPY is for the browser's test.
// HOMM3_DATA names the installed game and HOMM3_USER_DATA the player's folder.
#include "steps.h"

#include "../../../src/Platform/Host.h"
#include "../shipped_campaigns.h"

#include "CampaignEditor/CampaignEditor.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/Resources.h"
#include "text_compare.h"

namespace {

// Puts the campaign where the steps look for it.
void takeOut(const std::string& name, const std::string& copy)
{
    const TResourceManagerSession resourceManager;
    for (const TShippedCampaign& shipped :
         readShippedCampaigns(platform::gamePathOf(utf8::Text::fromBytes(platform::host::dataRoot())).bytes() + "/Data/")) {
        if (compareIgnoringCase(shipped.m_name.c_str(), name.c_str()) != 0)
            continue;
        writeBytes(platform::playersFolder("Maps") + utf8::Text::fromBytes(name.substr(name.find('/'))), shipped.m_data);
        writeBytes(utf8::Text::fromBytes(copy), shipped.m_data);
        return;
    }
    throw std::runtime_error("the installed game has no " + name);
}

}

i32 main(i32 argc, char** argv)
{
    if (argc != 5)
        return 2;
    if (platform::host::environment("HOMM3_DATA").empty()) {
        std::printf("skipped: name an installed game (HOMM3_DATA)\n");
        return 77;
    }
    std::filesystem::remove_all(platform::host::environment("HOMM3_USER_DATA"));
    if (!platform::host::startup(platform::host::Program::Editor))
        return 1;
    return steps::play(argv[1], argv[2], kCampaignEditorResources, [argv] {
        takeOut(argv[3], argv[4]);
        const TResourceManagerSession resourceManager;
        dialogs::Desktop::Words words;
        words.ok = kOKStr;
        words.cancel = kCancelStr;
        dialogs::Desktop::current().setWords(words);
        const TEditorPictures pictures;
        InitializeTraitsTables();
        TCampaignEditorApp app(pictures);
        app.Run();
    });
}
