// Where and how the painter draws: lengths, colours and texts. All lengths
// are the dialogs' pixels, which a display of a higher density shows larger.
#ifndef HOMM3_DIALOGS_IMGUI_CANVAS_H
#define HOMM3_DIALOGS_IMGUI_CANVAS_H

#include "Dialogs/Resources.h"

#include <imgui.h>

#include <string>

namespace dialogs::paint {

namespace color {
enum : ImU32 {
    // Opacity, blue, green, red.
    Window = 0xFFF4F2F1,
    Field = 0xFFFFFFFF,
    Off = 0xFFECEAE8,
    Button = 0xFFFBFAFA,
    ButtonHovered = 0xFFFCF1E6,
    ButtonHeld = 0xFFF8DFC6,
    Border = 0xFFB9B0A8,
    BorderOff = 0xFFD6D1CC,
    Line = 0xFFCBC4BD,
    Text = 0xFF2A221C,
    TextOff = 0xFFA1978E,
    Accent = 0xFFC46A1F,
    AccentText = 0xFFFFFFFF,
    Row = 0xFFF8E6D3,
    RowHovered = 0xFFFDF5ED,
    Title = 0xFFE2DBD4,
    TitleFront = 0xFFC9A98B,
    Warning = 0xFF1E8FE0,
    Error = 0xFF3535C8,
};
}

enum { kFontHeight = 18 };

extern float g_scale;
extern i32 g_codePage;

inline float scaled(i32 length)
{
    return static_cast<float>(length) * g_scale;
}

inline ImVec2 scaled(i32 x, i32 y)
{
    return { scaled(x), scaled(y) };
}

// A rectangle on the window.
struct Area {
    ImVec2 from;
    ImVec2 to;

    float width() const { return to.x - from.x; }
    float height() const { return to.y - from.y; }
};

Area placed(const Rect& rect, ImVec2 origin);

// Bytes of the texts' code page and what Dear ImGui takes, with line ends of
// one or of two characters.
std::string toUtf8(const std::string& bytes);
std::string fromUtf8(const std::string& text);
// A box for a byte that the code page does not have.
u32 characterOf(char byte);

struct TextStyle {
    ImU32 color = color::Text;
    // 0 at the left, 0.5 in the middle and 1 at the right end of the area.
    float align = 0;
    bool bold = false;
};

// One line in the middle of the height, cut off at the area's right end.
void drawLine(const Area& area, const std::string& bytes, const TextStyle& style, i32 underlined = -1);
// The same with a "&" for the underlined letter.
void drawCaption(const Area& area, const std::string& bytes, const TextStyle& style);
// Several lines from the top, broken at the area's width.
void drawLines(const Area& area, const std::string& bytes, const TextStyle& style);

void fill(const Area& area, ImU32 color, float rounding = 0);
void frame(const Area& area, ImU32 color, float rounding = 0);
// A small triangle in the middle of an area, pointing to a side.
void arrow(const Area& area, ImGuiDir side, ImU32 color);

float widthOf(const std::string& utf8);

// Shift, Ctrl and Alt as of now, as Modifier has them.
u32 modifiersNow();

}

#endif
