#include "Dialogs/Desktop.h"
#include "Dialogs/Layout.h"

#include <algorithm>

namespace dialogs {
namespace {

enum { kMargin = 16, kSignSize = 32, kWidest = 440, kButtonWidth = 100, kButtonHeight = 28, kButtonGap = 8 };
// The title stands in the middle between the cross and as much room before it.
enum { kCross = 32 };

const DialogTemplate kBox = { 0, "messageBox", 0, 0, 0, "", {} };
const DialogTemplate kBoxWithoutCancel = { 0, "messageBox", 0, 0, kNoClose, "", {} };

const char* signOf(Sign sign)
{
    switch (sign) {
    case Sign::Information:
        return "i";
    case Sign::Question:
        return "?";
    case Sign::Warning:
        return "!";
    case Sign::Error:
        return "x";
    case Sign::None:
        break;
    }
    return "";
}

//     +----------------------------------+
//     | (?)  the text, over as many      |
//     |      lines as it needs           |
//     |                    [Yes]  [No]   |
//     +----------------------------------+
class MessageBox : public Dialog {
public:
    MessageBox(const std::string& text, const std::string& title, Buttons buttons, Sign sign)
        : Dialog(buttons == Buttons::YesNo ? kBoxWithoutCancel : kBox)
    {
        setText(title);
        const std::vector<std::string> lines = breakLines(text, kWidest);
        i32 textWidth = 0;
        for (const std::string& line : lines)
            textWidth = std::max(textWidth, Desktop::current().painter().textWidth(line));
        const i32 textHeight = static_cast<i32>(lines.size()) * kLineHeight;
        const i32 signHeight = sign == Sign::None ? 0 : static_cast<i32>(kSignSize);
        const i32 left = sign == Sign::None ? static_cast<i32>(kMargin) : 2 * kMargin + kSignSize;
        const std::vector<i32> ids = idsOf(buttons);
        const i32 row = static_cast<i32>(ids.size()) * (kButtonWidth + kButtonGap) - kButtonGap;
        const i32 titleWidth = Desktop::current().painter().textWidth(title);
        const i32 width = std::max({ left + textWidth + kMargin, kMargin + row + kMargin, titleWidth + 2 * kCross });
        const i32 buttonTop = kMargin + std::max(textHeight, signHeight) + kMargin;
        if (sign != Sign::None)
            adopt(makeControl({ Kind::Symbol, IDC_STATIC, {}, 0, signOf(sign) }))
                .setRect({ kMargin, kMargin, kSignSize, kSignSize });
        // A line beside the sign stands in the middle of it.
        adopt(makeControl({ Kind::Text, IDC_STATIC, {}, 0, "" }))
            .setRect({ left, kMargin + std::max(0, signHeight - textHeight) / 2, textWidth, textHeight });
        // "&" is no mark for a key in a message.
        children().back()->setText(captionShowing(text));
        i32 x = width - kMargin - row;
        for (i32 id : ids) {
            Control& button = adopt(makeControl({ Kind::PushButton, id, {}, id == ids.front() ? u32{ kDefault } : 0, "" }));
            button.setRect({ x, buttonTop, kButtonWidth, kButtonHeight });
            button.setText(wordOf(id));
            on(Event::Click, id, [this, id](i32, i32) {
                close(id);
                return true;
            });
            x += kButtonWidth + kButtonGap;
        }
        setRect({ 0, 0, width, buttonTop + kButtonHeight + kMargin });
    }

    void onCancel() override
    {
        if (find(IDCANCEL))
            close(IDCANCEL);
        else if (find(IDOK))
            close(IDOK);
    }

private:
    static std::vector<i32> idsOf(Buttons buttons)
    {
        switch (buttons) {
        case Buttons::OK:
            return { IDOK };
        case Buttons::OKCancel:
            return { IDOK, IDCANCEL };
        case Buttons::YesNo:
            return { IDYES, IDNO };
        case Buttons::YesNoCancel:
            break;
        }
        return { IDYES, IDNO, IDCANCEL };
    }

    static std::string wordOf(i32 id)
    {
        const Desktop::Words& words = Desktop::current().words();
        return id == IDOK ? words.ok : id == IDCANCEL ? words.cancel : id == IDYES ? words.yes : words.no;
    }
};

}

i32 messageBox(const std::string& text, const std::string& title, Buttons buttons, Sign sign)
{
    return MessageBox(text, title, buttons, sign).run();
}

}
