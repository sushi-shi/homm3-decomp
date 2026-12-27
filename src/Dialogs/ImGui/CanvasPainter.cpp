// The areas that the program draws itself, and their scroll bars.
#include "ControlPainter.h"

#include "Dialogs/Layout.h"

#include <algorithm>
#include <cmath>

namespace dialogs::paint {

class CanvasDrawing final : public Drawing {
public:
    CanvasDrawing(ControlPainter& painter, const Canvas& canvas, ImVec2 origin)
        : m_painter(painter), m_canvas(canvas), m_origin(origin)
    {
    }

    void fill(const Rect& rect, u32 color) override
    {
        const Area area = placed(rect, m_origin);
        Fill fill{ m_painter.m_renderer, color, { area.from.x, area.from.y, area.width(), area.height() } };
        ImGui::GetWindowDrawList()->AddCallback(fillArea, &fill, sizeof(fill));
    }

    void picture(Point at, const u16* pixels, i32 width, i32 height, i32 pitch, u32 version) override
    {
        const Area area = placed({ at.x, at.y, width, height }, m_origin);
        SDL_Texture* texture = m_painter.texture(m_canvas, pixels, width, height, pitch, version);
        // Pixels that are enlarged a whole number of times keep their edges.
        SDL_SetTextureScaleMode(texture, g_scale == std::floor(g_scale) ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
        Copy copy{ m_painter.m_renderer, texture, { area.from.x, area.from.y, area.width(), area.height() } };
        ImGui::GetWindowDrawList()->AddCallback(copyTexture, &copy, sizeof(copy));
    }

    //                        +---+
    //     +---------+        | 3 |
    //     |  123    |   ->   | 2 |   turned up around the area's middle
    //     +---------+        | 1 |
    //                        +---+
    void text(const Rect& rect, const std::string& text, u32 color, Turn turn) override
    {
        const Area area = placed(rect, m_origin);
        ImDrawList* list = ImGui::GetWindowDrawList();
        ImGui::PushClipRect(area.from, area.to, true);
        // A text that is too long is cut off at both ends.
        const ImVec2 middle((area.from.x + area.to.x) / 2, (area.from.y + area.to.y) / 2);
        const float width = widthOf(toUtf8(text)) / 2 + 1;
        const float height = scaled(kFontHeight) / 2;
        if (turn == Turn::None) {
            drawLine({ { middle.x - width, middle.y - height }, { middle.x + width, middle.y + height } }, text, { color, 0.5f });
        } else {
            // The font leaves out the letters beyond a clip rectangle, and it
            // draws them where they are before the turn.
            const ImVec4 everywhere(-FLT_MAX, -FLT_MAX, FLT_MAX, FLT_MAX);
            const std::string letters = toUtf8(text);
            const i32 first = list->VtxBuffer.Size;
            ImGui::GetFont()->RenderText(list, ImGui::GetFontSize(), { middle.x - width + 1, middle.y - height }, color,
                                         everywhere, letters.data(), letters.data() + letters.size());
            for (i32 vertex = first; vertex < list->VtxBuffer.Size; ++vertex) {
                ImVec2& place = list->VtxBuffer[vertex].pos;
                place = { middle.x + (place.y - middle.y), middle.y - (place.x - middle.x) };
            }
        }
        ImGui::PopClipRect();
    }

private:
    // A picture and an area of one color go to the screen as they are. Dear
    // ImGui would draw them as two triangles with a texture. Without a graphics
    // card SDL needs longer for those than for all the rest, and it leaves out
    // those of a picture as large as the map's.
    struct Copy {
        SDL_Renderer* renderer;
        SDL_Texture* texture;
        SDL_FRect place;
    };

    struct Fill {
        SDL_Renderer* renderer;
        u32 color;
        SDL_FRect place;
    };

    static void clipTo(SDL_Renderer* renderer, const ImVec4& clip)
    {
        const SDL_Rect part{ static_cast<int>(clip.x), static_cast<int>(clip.y), static_cast<int>(clip.z - clip.x),
                             static_cast<int>(clip.w - clip.y) };
        SDL_SetRenderClipRect(renderer, &part);
    }

    static void copyTexture(const ImDrawList*, const ImDrawCmd* command)
    {
        const Copy& copy = *static_cast<const Copy*>(command->UserCallbackData);
        clipTo(copy.renderer, command->ClipRect);
        SDL_RenderTexture(copy.renderer, copy.texture, nullptr, &copy.place);
    }

    static void fillArea(const ImDrawList*, const ImDrawCmd* command)
    {
        const Fill& fill = *static_cast<const Fill*>(command->UserCallbackData);
        clipTo(fill.renderer, command->ClipRect);
        SDL_SetRenderDrawBlendMode(fill.renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(fill.renderer, static_cast<Uint8>(fill.color), static_cast<Uint8>(fill.color >> 8),
                               static_cast<Uint8>(fill.color >> 16), static_cast<Uint8>(fill.color >> 24));
        SDL_RenderFillRect(fill.renderer, &fill.place);
    }

    ControlPainter& m_painter;
    const Canvas& m_canvas;
    ImVec2 m_origin;
};

SDL_Texture* ControlPainter::texture(const Control& control, const u16* pixels, i32 width, i32 height, i32 pitch,
                                     u32 version)
{
    Memory& memory = remember(control);
    float hasWidth = 0;
    float hasHeight = 0;
    if (memory.texture)
        SDL_GetTextureSize(memory.texture, &hasWidth, &hasHeight);
    if (hasWidth != static_cast<float>(width) || hasHeight != static_cast<float>(height)) {
        if (memory.texture)
            SDL_DestroyTexture(memory.texture);
        memory.texture = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_XRGB1555, SDL_TEXTUREACCESS_STATIC, width, height);
        memory.version = version - 1;
    }
    if (memory.version != version) {
        SDL_UpdateTexture(memory.texture, nullptr, pixels, pitch * 2);
        memory.version = version;
    }
    return memory.texture;
}

void ControlPainter::paintCanvas(Canvas& canvas, const Area& area)
{
    const Rect inside = canvas.client();
    if (inside.width <= 0 || inside.height <= 0)
        return;
    const Area client = placed(inside, area.from);
    watchPointer(canvas, client);
    ImGui::PushClipRect(client.from, client.to, true);
    CanvasDrawing drawing(*this, canvas, client.from);
    canvas.onPaint(drawing);
    ImGui::PopClipRect();
    const float bar = scaled(kScrollBar);
    if (canvas.has(kScrollsAcross))
        paintScrollBar(canvas, Axis::Across, { { client.from.x, client.to.y }, { client.to.x, client.to.y + bar } });
    if (canvas.has(kScrollsDown))
        paintScrollBar(canvas, Axis::Down, { { client.to.x, client.from.y }, { client.to.x + bar, client.to.y } });
    if (canvas.has(kFrame))
        frame(area, color::Border);
}

// Every canvas learns where the pointer is, since any of them can capture it.
// The buttons and the wheel are for the one that has captured it, or else for
// the one it is on.
void ControlPainter::watchPointer(Canvas& canvas, const Area& client)
{
    const ImGuiIO& io = ImGui::GetIO();
    const Desktop& desktop = Desktop::current();
    const bool captured = desktop.captured() == &canvas;
    ImGui::SetCursorScreenPos(client.from);
    ImGui::InvisibleButton("##canvas", { client.width(), client.height() },
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight
                               | ImGuiButtonFlags_MouseButtonMiddle);
    // The pointer that a canvas has captured may have gone down elsewhere.
    const bool over = ImGui::IsItemHovered(captured ? ImGuiHoveredFlags_AllowWhenBlockedByActiveItem : ImGuiHoveredFlags_None);
    if (over && !canvas.tip().empty())
        ImGui::SetItemTooltip("%s", toUtf8(canvas.tip()).c_str());
    if (captured || (over && !desktop.captured()))
        m_cursor = &canvas.cursor();

    Memory& memory = remember(canvas);
    Point at = memory.pointer;
    if (ImGui::IsMousePosValid())
        at = { static_cast<i32>(std::floor((io.MousePos.x - client.from.x) / g_scale)),
               static_cast<i32>(std::floor((io.MousePos.y - client.from.y) / g_scale)) };
    if (at != memory.pointer || over != memory.isOver) {
        memory.pointer = at;
        memory.isOver = over;
        act(m_window, [&canvas, at, over] { canvas.movePointer(at, over); });
    }

    if (desktop.captured() ? !captured : !over && !ImGui::IsItemDeactivated())
        return;
    const u32 modifiers = modifiersNow();
    const struct {
        ImGuiMouseButton from;
        MouseButton to;
    } buttons[] = { { ImGuiMouseButton_Left, MouseButton::Left },
                    { ImGuiMouseButton_Right, MouseButton::Right },
                    { ImGuiMouseButton_Middle, MouseButton::Middle } };
    for (const auto& button : buttons) {
        if (ImGui::IsMouseDoubleClicked(button.from) && button.to == MouseButton::Left)
            act(m_window, [&canvas] { canvas.doubleClick(); });
        else if (ImGui::IsMouseClicked(button.from))
            act(m_window, [&canvas, to = button.to, modifiers] { canvas.pressButton(to, modifiers); });
        if (ImGui::IsMouseReleased(button.from))
            act(m_window, [&canvas, to = button.to] { canvas.releaseButton(to); });
    }
    const i32 notches = static_cast<i32>(io.MouseWheel > 0 ? std::ceil(io.MouseWheel) : std::floor(io.MouseWheel));
    if (notches != 0)
        act(m_window, [&canvas, notches, modifiers] { canvas.turnWheel(notches, modifiers); });
}

//     +---+-----------------------+---+
//     | < |     [#######]         | > |
//     +---+-----------------------+---+
//         |<--->|<----->|
//      back,      length * page / range, at least as long as the bar is
//      a page     high
void ControlPainter::paintScrollBar(Canvas& canvas, Axis axis, const Area& bar)
{
    const bool across = axis == Axis::Across;
    const Canvas::ScrollBar& state = canvas.scrollBar(axis);
    const bool usable = canvas.isUsable() && state.canScroll();
    const float start = across ? bar.from.x : bar.from.y;
    const float end = across ? bar.to.x : bar.to.y;
    const float side = scaled(kScrollBar);
    // A part of the bar from one place to another.
    const auto part = [&](float from, float to) {
        return across ? Area{ { from, bar.from.y }, { to, bar.to.y } } : Area{ { bar.from.x, from }, { bar.to.x, to } };
    };
    ImGui::PushID(static_cast<int>(axis));
    fill(bar, color::Off);
    const auto arrowButton = [&](const char* name, const Area& area, ScrollStep step, ImGuiDir side_) {
        const Touch touch = this->touch(name, area, usable);
        if (touch.clicked)
            act(m_window, [&canvas, axis, step] { canvas.scroll(axis, step); });
        fill(area, touch.held ? ImU32{ color::ButtonHeld } : touch.hovered ? ImU32{ color::ButtonHovered } : ImU32{ color::Off });
        if (side_ == ImGuiDir_Left) {
            // The helper knows only the other three.
            const ImVec2 at(std::floor((area.from.x + area.to.x) / 2), std::floor((area.from.y + area.to.y) / 2));
            ImGui::GetWindowDrawList()->AddTriangleFilled({ at.x + scaled(2), at.y - scaled(4) }, { at.x - scaled(2), at.y },
                                                          { at.x + scaled(2), at.y + scaled(4) },
                                                          usable ? ImU32{ color::Text } : ImU32{ color::TextOff });
        } else {
            arrow(area, side_, usable ? ImU32{ color::Text } : ImU32{ color::TextOff });
        }
    };
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
    arrowButton("##back", part(start, start + side), ScrollStep::LineBack, across ? ImGuiDir_Left : ImGuiDir_Up);
    arrowButton("##on", part(end - side, end), ScrollStep::LineOn, across ? ImGuiDir_Right : ImGuiDir_Down);
    ImGui::PopItemFlag();

    const float track = end - start - 2 * side;
    if (usable && track > side) {
        const float length = std::max(side, std::floor(track * static_cast<float>(state.page) / static_cast<float>(state.range)));
        const float steps = static_cast<float>(state.range - state.page);
        const float from = start + side + std::floor((track - length) * static_cast<float>(state.position) / steps);
        ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
        if (touch("##pageBack", part(start + side, from), true).clicked)
            act(m_window, [&canvas, axis] { canvas.scroll(axis, ScrollStep::PageBack); });
        if (touch("##pageOn", part(from + length, end - side), true).clicked)
            act(m_window, [&canvas, axis] { canvas.scroll(axis, ScrollStep::PageOn); });
        ImGui::PopItemFlag();
        const Area thumb = part(from, from + length);
        const Touch touch = this->touch("##thumb", thumb, true);
        Memory& memory = remember(canvas);
        const float pointer = across ? ImGui::GetIO().MousePos.x : ImGui::GetIO().MousePos.y;
        if (touch.pressed) {
            memory.grip = pointer - from;
        } else if (touch.held) {
            const float share = std::clamp((pointer - memory.grip - start - side) / (track - length), 0.0f, 1.0f);
            const i32 position = static_cast<i32>(std::lround(share * steps));
            if (position != state.position)
                act(m_window, [&canvas, axis, position] { canvas.scroll(axis, ScrollStep::To, position); });
        }
        const float edge = scaled(2);
        fill({ { thumb.from.x + edge, thumb.from.y + edge }, { thumb.to.x - edge, thumb.to.y - edge } },
             touch.held || touch.hovered ? ImU32{ color::TextOff } : ImU32{ color::Border }, scaled(4));
    }
    ImGui::PopID();
}

}
