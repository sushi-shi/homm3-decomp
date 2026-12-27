#include "CampaignEditor/DialogUtil.h"

#include "Editor/StringUtil.h"
#include "CampaignEditor/CampaignEditorText.h"

i32 showMessage(const std::string& text, dialogs::Buttons buttons, dialogs::Sign sign)
{
    return dialogs::messageBox(text, kAppTitleStr, buttons, sign);
}

i32 getChosen(const dialogs::ItemControl& items, i32 value)
{
    return items.selected() == -1 ? value : static_cast<i32>(items.itemData(items.selected()));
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
