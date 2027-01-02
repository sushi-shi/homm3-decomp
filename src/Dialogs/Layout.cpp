#include "Dialogs/Layout.h"

#include "Platform/Utf8.h"

#include <algorithm>

namespace dialogs {
namespace {

// The Latin and Cyrillic letters used for list navigation and mnemonics.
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
std::vector<u32> sortKey(const utf8::Text& text)
{
    std::vector<u32> key;
    size_t at = 0;
    while (at < text.size()) {
        const u32 letter = utf8::View(text).nextCharacter(at);
        if (letter != '-' && letter != '\'')
            key.push_back(capital(letter));
    }
    return key;
}

i32 widthOf(const utf8::Text& text)
{
    return Desktop::current().painter().textWidth(text);
}

void checkCaption(const Control& control, const utf8::Text& text, i32 room, i32 height, std::vector<Misfit>& found)
{
    const utf8::Text caption = captionOf(text).text;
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

Caption captionOf(const utf8::Text& text)
{
    Caption caption;
    size_t place = 0;
    utf8::View input = text;
    while (place < text.size()) {
        u32 letter = input.nextCharacter(place);
        if (letter == '&' && place < text.size()) {
            letter = input.nextCharacter(place);
            if (letter != '&')
                caption.underlined = static_cast<i32>(caption.text.size());
        }
        caption.text.append(letter);
    }
    return caption;
}

utf8::Text captionShowing(const utf8::Text& text)
{
    utf8::Text caption;
    size_t at = 0;
    while (at < text.size()) {
        auto letter = utf8::View(text).nextCharacter(at);
        if (letter == '&')
            caption += "&";
        caption.append(letter);
    }
    return caption;
}

i32 mnemonicOf(const utf8::Text& text)
{
    const Caption caption = captionOf(text);
    if (caption.underlined < 0)
        return 0;
    size_t at = caption.underlined;
    return upperCase(utf8::View(caption.text).nextCharacter(at));
}

std::vector<utf8::Text> breakLines(const utf8::Text& text, i32 width)
{
    std::vector<utf8::Text> lines;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t end = std::min(text.find('\n', start), text.size());
        utf8::Text line = text.substr(start, end - start);
        if (!line.empty() && line.bytes().back() == '\r')
            line.popBack();
        start = end + 1;
        // As many words as fit, and a word alone even if it does not.
        while (widthOf(line) > width) {
            size_t fits = utf8::Text::npos;
            for (size_t space = line.find(' '); space != utf8::Text::npos; space = line.find(' ', space + 1)) {
                if (fits != utf8::Text::npos && widthOf(line.substr(0, space)) > width)
                    break;
                fits = space;
            }
            if (fits == utf8::Text::npos)
                break;
            lines.push_back(line.substr(0, fits));
            line = line.substr(fits + 1);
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

i32 upperCase(i32 character)
{
    return capital(character);
}

bool comesBefore(const utf8::Text& left, const utf8::Text& right)
{
    const std::vector<u32> leftKey = sortKey(left);
    const std::vector<u32> rightKey = sortKey(right);
    return leftKey == rightKey ? left < right : leftKey < rightKey;
}

}
