#include "Canvas.h"

#include "Dialogs/Desktop.h"
#include "Dialogs/Layout.h"
#include "Dialogs/Unicode.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace dialogs::paint {

float g_scale = 1;

namespace {

float fontHeight()
{
    return scaled(kFontHeight);
}

void drawAt(ImVec2 at, const std::string& utf8, const TextStyle& style, float right)
{
    const ImVec4 clip(at.x - fontHeight(), at.y - fontHeight(), right, at.y + 2 * fontHeight());
    ImDrawList* list = ImGui::GetWindowDrawList();
    const auto draw = [&](float x) {
        list->AddText(ImGui::GetFont(), fontHeight(), { x, at.y }, style.color, utf8.data(), utf8.data() + utf8.size(),
                      0, &clip);
    };
    draw(at.x);
    if (style.bold)
        draw(at.x + std::max(1.0f, 0.6f * g_scale));
}

}

Area placed(const Rect& rect, ImVec2 origin)
{
    return { { origin.x + scaled(rect.x), origin.y + scaled(rect.y) },
             { origin.x + scaled(rect.right()), origin.y + scaled(rect.bottom()) } };
}

std::string toUtf8(const std::string& bytes)
{
    std::string text = bytes;
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return dialogs::toUtf8(text, Desktop::current().codePage());
}

std::string fromUtf8(const std::string& text)
{
    std::string bytes;
    for (char byte : dialogs::fromUtf8(text, Desktop::current().codePage())) {
        if (byte == '\n')
            bytes += '\r';
        bytes += byte;
    }
    return bytes;
}

float widthOf(const std::string& utf8)
{
    return ImGui::GetFont()->CalcTextSizeA(fontHeight(), FLT_MAX, 0, utf8.data(), utf8.data() + utf8.size()).x;
}

void drawLine(const Area& area, const std::string& bytes, const TextStyle& style, i32 underlined)
{
    const std::string text = toUtf8(bytes);
    const float x = area.from.x + std::max(0.0f, (area.width() - widthOf(text)) * style.align);
    const float y = area.from.y + (area.height() - fontHeight()) / 2;
    drawAt({ std::floor(x), std::floor(y) }, text, style, area.to.x);
    if (underlined == -1)
        return;
    const size_t place = static_cast<size_t>(underlined);
    const float left = x + widthOf(toUtf8(bytes.substr(0, place)));
    const float right = left + widthOf(toUtf8(bytes.substr(place, 1)));
    const float bottom = std::floor(y + fontHeight() * 0.86f);
    ImGui::GetWindowDrawList()->AddLine({ left, bottom }, { right, bottom }, style.color, g_scale);
}

void drawCaption(const Area& area, const std::string& bytes, const TextStyle& style)
{
    const Caption caption = captionOf(bytes);
    drawLine(area, caption.text, style, caption.underlined);
}

void drawLines(const Area& area, const std::string& bytes, const TextStyle& style)
{
    const Caption caption = captionOf(bytes);
    const std::vector<std::string> lines = breakLines(caption.text, static_cast<i32>(area.width() / g_scale));
    i32 underlined = caption.underlined;
    Area line = area;
    for (const std::string& text : lines) {
        line.to.y = line.from.y + scaled(kLineHeight);
        const i32 length = static_cast<i32>(text.size());
        drawLine(line, text, style, underlined < length ? underlined : -1);
        underlined = underlined < length ? -1 : underlined - length - 1;
        line.from.y = line.to.y;
    }
}

u32 modifiersNow()
{
    const ImGuiIO& io = ImGui::GetIO();
    return (io.KeyShift ? u32{ kShift } : 0) | (io.KeyCtrl ? u32{ kControl } : 0) | (io.KeyAlt ? u32{ kAlt } : 0);
}

void fill(const Area& area, ImU32 color, float rounding)
{
    ImGui::GetWindowDrawList()->AddRectFilled(area.from, area.to, color, rounding);
}

void frame(const Area& area, ImU32 color, float rounding)
{
    ImGui::GetWindowDrawList()->AddRect(area.from, area.to, color, rounding, g_scale);
}

void arrow(const Area& area, ImGuiDir side, ImU32 color)
{
    const float half = scaled(4);
    const float deep = scaled(2);
    const ImVec2 at(std::floor((area.from.x + area.to.x) / 2), std::floor((area.from.y + area.to.y) / 2));
    ImDrawList* list = ImGui::GetWindowDrawList();
    if (side == ImGuiDir_Down)
        list->AddTriangleFilled({ at.x - half, at.y - deep }, { at.x + half, at.y - deep }, { at.x, at.y + deep }, color);
    else if (side == ImGuiDir_Up)
        list->AddTriangleFilled({ at.x - half, at.y + deep }, { at.x, at.y - deep }, { at.x + half, at.y + deep }, color);
    else
        list->AddTriangleFilled({ at.x - deep, at.y - half }, { at.x + deep, at.y }, { at.x - deep, at.y + half }, color);
}

}
