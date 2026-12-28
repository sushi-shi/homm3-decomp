#include "CampaignEditor/DialogUtil.h"

#include "Editor/StringUtil.h"
#include "CampaignEditor/CampaignEditorText.h"

i32 showMessage(const std::string& text, dialogs::Buttons buttons, dialogs::Sign sign)
{
    return dialogs::messageBox(text, kAppTitleStr, buttons, sign);
}

std::string toEditText(std::string text)
{
    replaceAll(text, "\n", "\r\n");
    return text;
}

std::string fromEditText(std::string text)
{
    replaceAll(text, "\r\n", "\n");
    return text;
}
