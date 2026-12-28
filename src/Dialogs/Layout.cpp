#include "Dialogs/Layout.h"

#include "Platform/CodePages.h"

#include <algorithm>

namespace dialogs {
namespace {

// The capital of a letter of the languages of the code pages 1250 to 1252.
u32 capital(u32 letter)
{
    if ((letter >= 'a' && letter <= 'z') || (letter >= 0xE0 && letter <= 0xFE && letter != 0xF7)
        || (letter >= 0x430 && letter <= 0x44F))
        return letter - 0x20;
    if (letter >= 0x450 && letter <= 0x45F)
        return letter - 0x50;
    if (letter == 0xFF)
        return 0x178;
    if (letter == 0x491)
        return 0x490;
    // In this block a capital stands before its small letter, mostly at an
    // even place.
    if (letter >= 0x100 && letter <= 0x17E) {
        const bool capitalsOdd = (letter >= 0x139 && letter <= 0x148) || letter >= 0x179;
        return (letter % 2 == 0) == capitalsOdd ? letter - 1 : letter;
    }
    return letter;
}

// The text's letters for the order of a list, as Windows sorts words:
// without the hyphens and apostrophes inside them.
std::vector<u32> sortKey(const std::string& text, i32 codePage)
{
    std::vector<u32> key;
    for (char byte : text)
        if (byte != '-' && byte != '\'')
            key.push_back(capital(platform::characterOfByte(codePage, static_cast<u8>(byte))));
    return key;
}

i32 widthOf(const std::string& text)
{
    return Desktop::current().painter().textWidth(text);
}

void checkCaption(const Control& control, const std::string& text, i32 room, i32 height, std::vector<Misfit>& found)
{
    const std::string caption = captionOf(text).text;
    if (caption.empty())
        return;
    const i32 lines = std::max(1, height / kLineHeight);
    if (lines == 1) {
        if (widthOf(caption) > room)
            found.push_back({ &control, caption, widthOf(caption), room });
        return;
    }
    const i32 needed = static_cast<i32>(breakLines(caption, room).size());
    if (needed > lines)
        found.push_back({ &control, caption, needed * kLineHeight, lines * kLineHeight });
}

void check(const Dialog& dialog, std::vector<Misfit>& found)
{
    for (const Control* control : dialog.children()) {
        const Rect& rect = control->rect();
        switch (control->kind()) {
        case Kind::Text:
            checkCaption(*control, control->text(), rect.width - (control->has(kFrame) ? 2 * kPadding : 0),
                         rect.height, found);
            break;
        case Kind::PushButton:
            checkCaption(*control, control->text(), rect.width - 2 * kPadding, kLineHeight, found);
            break;
        case Kind::CheckBox:
        case Kind::RadioButton:
            checkCaption(*control, control->text(), rect.width - kBoxSize - kBoxGap,
                         control->has(kLines) ? rect.height : static_cast<i32>(kLineHeight), found);
            break;
        case Kind::Group:
            checkCaption(*control, control->text(), rect.width - 6 * kPadding, kLineHeight, found);
            break;
        case Kind::Table:
            for (const Table::Column& column : static_cast<const Table*>(control)->columns())
                checkCaption(*control, column.title, column.width - 2 * kPadding, kLineHeight, found);
            break;
        case Kind::Panel:
            check(static_cast<const Dialog&>(*control), found);
            break;
        default:
            break;
        }
    }
}

}

Caption captionOf(const std::string& text)
{
    Caption caption;
    for (size_t place = 0; place < text.size(); ++place) {
        if (text[place] == '&' && place + 1 < text.size()) {
            ++place;
            if (text[place] != '&')
                caption.underlined = static_cast<i32>(caption.text.size());
        }
        caption.text += text[place];
    }
    return caption;
}

std::string captionShowing(const std::string& text)
{
    std::string caption;
    for (char letter : text)
        caption.append(letter == '&' ? 2 : 1, letter);
    return caption;
}

i32 mnemonicOf(const std::string& text)
{
    const Caption caption = captionOf(text);
    return caption.underlined == -1 ? 0
                                    : upperCase(static_cast<u8>(caption.text[static_cast<size_t>(caption.underlined)]),
                                                Desktop::current().codePage());
}

std::vector<std::string> breakLines(const std::string& text, i32 width)
{
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t end = std::min(text.find('\n', start), text.size());
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        start = end + 1;
        // As many words as fit, and a word alone even if it does not.
        while (widthOf(line) > width) {
            size_t fits = std::string::npos;
            for (size_t space = line.find(' '); space != std::string::npos; space = line.find(' ', space + 1)) {
                if (fits != std::string::npos && widthOf(line.substr(0, space)) > width)
                    break;
                fits = space;
            }
            if (fits == std::string::npos)
                break;
            lines.push_back(line.substr(0, fits));
            line.erase(0, fits + 1);
        }
        lines.push_back(line);
    }
    return lines;
}

std::vector<Misfit> misfits(const Dialog& dialog)
{
    std::vector<Misfit> found;
    // The close box takes its share of the title.
    if (!dialog.parent())
        checkCaption(dialog, dialog.text(), dialog.rect().width - kTabHeight - 2 * kPadding, kLineHeight, found);
    check(dialog, found);
    return found;
}

i32 upperCase(i32 character, i32 codePage)
{
    const u32 unicode = platform::characterOfByte(codePage, static_cast<u8>(character));
    const i32 byte = platform::byteOfCharacter(codePage, capital(unicode));
    return byte ? byte : character;
}

bool comesBefore(const std::string& left, const std::string& right, i32 codePage)
{
    const std::vector<u32> leftKey = sortKey(left, codePage);
    const std::vector<u32> rightKey = sortKey(right, codePage);
    return leftKey == rightKey ? left < right : leftKey < rightKey;
}

}
