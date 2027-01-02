#include "CampaignEditor/DialogUtil.h"

#include "Editor/StringUtil.h"
#include "CampaignEditor/CampaignEditorText.h"

i32 showMessage(const utf8::Text& text, dialogs::Buttons buttons, dialogs::Sign sign)
{
    return dialogs::messageBox(text, kAppTitleStr, buttons, sign);
}

utf8::Text toEditText(utf8::Text text)
{
    replaceAll(text, "\n", "\r\n");
    return text;
}

utf8::Text fromEditText(utf8::Text text)
{
    replaceAll(text, "\r\n", "\n");
    return text;
}
