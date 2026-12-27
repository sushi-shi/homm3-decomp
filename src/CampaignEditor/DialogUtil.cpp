#include "CampaignEditor/DialogUtil.h"

#include "CampaignEditor/CampaignEditorText.h"

namespace {

std::string replaceAll(std::string text, const std::string& oldText, const std::string& newText)
{
    for (size_t at = 0; (at = text.find(oldText, at)) != std::string::npos; at += newText.size())
        text.replace(at, oldText.size(), newText);
    return text;
}

}

i32 showMessage(const std::string& text, dialogs::Buttons buttons, dialogs::Sign sign)
{
    return dialogs::messageBox(text, kAppTitleStr, buttons, sign);
}

i32 getChosen(const dialogs::ItemControl& items, i32 value)
{
    return items.selected() == -1 ? value : static_cast<i32>(items.itemData(items.selected()));
}

dialogs::FileFilter filterOf(const std::string& text)
{
    const size_t separator = text.rfind('\n');
    return { text.substr(0, separator), text.substr(separator + 2) };
}

std::string toEditText(const std::string& text)
{
    return replaceAll(text, "\n", "\r\n");
}

std::string fromEditText(const std::string& text)
{
    return replaceAll(text, "\r\n", "\n");
}
