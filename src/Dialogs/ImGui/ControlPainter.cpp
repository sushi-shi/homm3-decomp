#include "ControlPainter.h"

#include "Dialogs/Layout.h"
#include "Platform/CodePages.h"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>

namespace dialogs::paint {
namespace {

Area shrunk(const Area& area, i32 by)
{
    return { { area.from.x + scaled(by), area.from.y + scaled(by) }, { area.to.x - scaled(by), area.to.y - scaled(by) } };
}

Area padded(const Area& area, i32 left, i32 right)
{
    return { { area.from.x + scaled(left), area.from.y }, { area.to.x - scaled(right), area.to.y } };
}

ImU32 textColor(bool usable)
{
    return usable ? ImU32{ color::Text } : ImU32{ color::TextOff };
}

ImU32 borderColor(bool usable)
{
    return usable ? ImU32{ color::Border } : ImU32{ color::BorderOff };
}

// A row of a list with parts at the tab stops, which are in dialog units:
//
//     "Gem\tDruid"     Gem      Druid
//                      ^ 0      ^ stops[0]
void drawRowText(const Area& area, const std::string& bytes, const std::vector<i32>& stops, const TextStyle& style)
{
    size_t start = 0;
    for (size_t part = 0;; ++part) {
        const size_t end = std::min(bytes.find('\t', start), bytes.size());
        const i32 left = part == 0 ? 0 : part <= stops.size() ? toPixels({ stops[part - 1], 0, 0, 0 }).x : static_cast<i32>(part) * 64;
        drawLine(padded(area, left, 0), bytes.substr(start, end - start), style);
        if (end == bytes.size())
            return;
        start = end + 1;
    }
}

// --- Typing ----------------------------------------------------------------

struct Typing {
    std::string* text;
    i32 limit;
    bool digits;
};

int onTyping(ImGuiInputTextCallbackData* data)
{
    Typing& typing = *static_cast<Typing*>(data->UserData);
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        typing.text->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = typing.text->data();
        return 0;
    }
    if (data->EventFlag == ImGuiInputTextFlags_CallbackCharFilter) {
        const u32 character = data->EventChar;
        const bool allowed = typing.digits ? character >= '0' && character <= '9'
                                           : character == '\n' || platform::byteOfCharacter(g_codePage, character) != 0;
        return allowed ? 0 : 1;
    }
    // What was typed or pasted beyond the limit goes again, before the
    // cursor, as if it had been refused.
    i32 length = static_cast<i32>(fromUtf8({ data->Buf, static_cast<size_t>(data->BufTextLen) }).size());
    while (length > typing.limit && data->CursorPos > 0) {
        i32 start = data->CursorPos - 1;
        while (start > 0 && (static_cast<u8>(data->Buf[start]) & 0xC0) == 0x80)
            --start;
        length -= data->Buf[start] == '\n' ? 2 : 1;
        data->DeleteChars(start, data->CursorPos - start);
    }
    return 0;
}

}

ControlPainter::~ControlPainter()
{
    for (const auto& [serial, memory] : m_memory)
        if (memory.texture)
            SDL_DestroyTexture(memory.texture);
}

void ControlPainter::beginFrame()
{
    m_window = nullptr;
    m_listOpen = false;
    m_pointed = 0;
    for (auto entry = m_memory.begin(); entry != m_memory.end();) {
        if (entry->second.isUsed) {
            entry->second.isUsed = false;
            ++entry;
            continue;
        }
        if (entry->second.texture)
            SDL_DestroyTexture(entry->second.texture);
        entry = m_memory.erase(entry);
    }
}

ControlPainter::Memory& ControlPainter::remember(const Control& control)
{
    Memory& memory = m_memory[control.serial()];
    memory.isUsed = true;
    return memory;
}

std::vector<Action> ControlPainter::takeActions()
{
    std::vector<Action> actions;
    actions.swap(m_actions);
    return actions;
}

void ControlPainter::paint(Dialog& window, ImVec2 origin, bool front)
{
    m_window = &window;
    m_front = front;
    // The Tab key and the arrows are the library's.
    ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, true);
    paintPanel(window, origin);
    ImGui::PopItemFlag();
}

void ControlPainter::paintPanel(Dialog& panel, ImVec2 origin)
{
    // A handler never runs while this goes on, so the list stays as it is.
    for (Control* control : panel.children()) {
        if (!control->isVisible())
            continue;
        ImGui::PushID(static_cast<int>(control->serial()));
        if (control->kind() == Kind::Panel)
            paintPanel(static_cast<Dialog&>(*control), placed(control->rect(), origin).from);
        else
            paintControl(*control, origin);
        ImGui::PopID();
    }
}

void ControlPainter::paintControl(Control& control, ImVec2 origin)
{
    const Area area = placed(control.rect(), origin);
    switch (control.kind()) {
    case Kind::Text:
        paintText(static_cast<Text&>(control), area);
        break;
    case Kind::Line:
        fill(area, color::Line);
        break;
    case Kind::Picture:
        paintPicture(static_cast<Picture&>(control), area);
        break;
    case Kind::Group:
        paintGroup(control, area);
        break;
    case Kind::PushButton:
    case Kind::CheckBox:
    case Kind::RadioButton:
        paintButton(static_cast<Button&>(control), area);
        break;
    case Kind::Edit:
        paintEdit(static_cast<Edit&>(control), area);
        break;
    case Kind::Combo:
        paintCombo(static_cast<Combo&>(control), area);
        break;
    case Kind::List:
    case Kind::CheckList:
        paintList(static_cast<List&>(control), area);
        break;
    case Kind::Spin:
        paintSpin(static_cast<Spin&>(control), area);
        break;
    case Kind::Tree:
        paintTree(static_cast<Tree&>(control), area);
        break;
    case Kind::TabStrip:
        paintTabs(static_cast<TabStrip&>(control), area);
        break;
    case Kind::Table:
        paintTable(static_cast<Table&>(control), area);
        break;
    case Kind::Slider:
        paintSlider(static_cast<Gauge&>(control), area);
        break;
    case Kind::Progress:
        paintProgress(static_cast<Gauge&>(control), area);
        break;
    case Kind::Toolbar:
        paintToolbar(static_cast<Toolbar&>(control), area.from, area.width());
        break;
    case Kind::Symbol:
        paintSymbol(control, area);
        break;
    case Kind::Panel:
    case Kind::View:
        break;
    }
}

// --- The pointer --------------------------------------------------------------

ControlPainter::Touch ControlPainter::touch(const char* name, const Area& area, bool usable)
{
    if (!usable || area.width() <= 0 || area.height() <= 0)
        return {};
    ImGui::SetCursorScreenPos(area.from);
    Touch touch;
    touch.clicked = ImGui::InvisibleButton(name, { area.width(), area.height() });
    touch.hovered = ImGui::IsItemHovered();
    touch.held = ImGui::IsItemActive();
    touch.pressed = ImGui::IsItemActivated();
    touch.twice = touch.hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    return touch;
}

ControlPainter::Touch ControlPainter::touch(Control& control, const Area& area)
{
    const Touch result = touch("##control", area, control.isUsable());
    if (result.pressed)
        act(m_window, [&control] { control.focus(); });
    return result;
}

void ControlPainter::showFocus(const Control& control, const Area& area)
{
    if (m_front && control.hasFocus() && control.isUsable())
        frame(area, color::Accent, scaled(3));
}

// --- Buttons ---------------------------------------------------------------------

void ControlPainter::paintBox(const Area& area, i32 state, bool usable, bool hovered)
{
    const ImU32 mark = usable ? ImU32{ color::Accent } : ImU32{ color::TextOff };
    fill(area, !usable ? ImU32{ color::Off } : hovered ? ImU32{ color::ButtonHovered } : ImU32{ color::Field }, scaled(2));
    frame(area, state && usable ? mark : borderColor(usable), scaled(2));
    ImDrawList* list = ImGui::GetWindowDrawList();
    if (state == 1) {
        const float unit = area.width() / 14;
        const ImVec2 points[] = { { area.from.x + 3 * unit, area.from.y + 7.5f * unit },
                                  { area.from.x + 6 * unit, area.from.y + 10.5f * unit },
                                  { area.from.x + 11 * unit, area.from.y + 4 * unit } };
        list->AddPolyline(points, 3, mark, 2 * unit);
    } else if (state == 2) {
        fill(shrunk(area, 4), mark);
    }
}

void ControlPainter::paintButton(Button& button, const Area& area)
{
    const bool usable = button.isUsable();
    const bool focused = usable && m_front && button.hasFocus();
    const Touch touch = this->touch(button, area);
    if (touch.clicked)
        act(m_window, [&button] { button.click(); });
    if (touch.twice)
        act(m_window, [&button] { button.doubleClick(); });

    if (button.kind() == Kind::PushButton) {
        const bool isDefault = usable && m_front && button.parent()->isDefault(button);
        fill(area, !usable ? ImU32{ color::Off } : touch.held ? ImU32{ color::ButtonHeld }
                   : touch.hovered ? ImU32{ color::ButtonHovered } : ImU32{ color::Button }, scaled(4));
        frame(area, isDefault ? ImU32{ color::Accent } : borderColor(usable), scaled(4));
        if (focused)
            frame(shrunk(area, 2), color::Accent, scaled(3));
        drawCaption(padded(area, kPadding, kPadding), button.text(), { textColor(usable), 0.5f });
        return;
    }

    // [x] caption     (o) caption
    const bool lines = button.has(kLines);
    const float top = std::floor(lines ? area.from.y + scaled(1) : (area.from.y + area.to.y - scaled(kBoxSize)) / 2);
    const Area box{ { area.from.x, top }, { area.from.x + scaled(kBoxSize), top + scaled(kBoxSize) } };
    if (button.kind() == Kind::CheckBox) {
        paintBox(box, button.check(), usable, touch.hovered);
    } else {
        const ImVec2 center((box.from.x + box.to.x) / 2, (box.from.y + box.to.y) / 2);
        const float radius = box.width() / 2;
        ImDrawList* list = ImGui::GetWindowDrawList();
        list->AddCircleFilled(center, radius, !usable ? ImU32{ color::Off } : touch.hovered ? ImU32{ color::ButtonHovered }
                                              : ImU32{ color::Field });
        list->AddCircle(center, radius, button.check() && usable ? ImU32{ color::Accent } : borderColor(usable), 0, g_scale);
        if (button.check())
            list->AddCircleFilled(center, radius * 0.5f, usable ? ImU32{ color::Accent } : ImU32{ color::TextOff });
    }
    const Area text = padded(area, kBoxSize + kBoxGap, 0);
    if (lines)
        drawLines(text, button.text(), { textColor(usable) });
    else
        drawCaption(text, button.text(), { textColor(usable) });
    if (focused && button.text().empty()) {
        frame({ { box.from.x - scaled(2), box.from.y - scaled(2) }, { box.to.x + scaled(2), box.to.y + scaled(2) } },
              color::Accent, scaled(3));
    } else if (focused) {
        const float width = std::min(text.width(), widthOf(toUtf8(captionOf(button.text()).text)));
        frame({ { text.from.x - scaled(2), area.from.y }, { text.from.x + width + scaled(2), area.to.y } }, color::Accent,
              scaled(2));
    }
}

// --- Texts and pictures ---------------------------------------------------------------

void ControlPainter::paintText(Text& text, const Area& area)
{
    Area inside = area;
    if (text.has(kFrame)) {
        frame(area, color::Line, scaled(2));
        inside = padded(area, kPadding, kPadding);
        inside.from.y += scaled(2);
    }
    if (text.has(kClickable) && touch(text, area).pressed)
        act(m_window, [&text] { text.click(); });
    const float align = text.has(kCentered) ? 0.5f : text.has(kRightAligned) ? 1.0f : 0.0f;
    drawLines(inside, text.text(), { textColor(text.isUsable()), align });
    if (text.isFocusShown())
        frame(area, color::Accent, scaled(2));
}

ImTextureRef ControlPainter::texture(const Control& control, const Image& image, u32 version)
{
    Memory& memory = remember(control);
    if (!memory.texture || memory.version != version) {
        if (memory.texture)
            SDL_DestroyTexture(memory.texture);
        memory.texture = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, image.width,
                                           image.height);
        SDL_UpdateTexture(memory.texture, nullptr, image.pixels.data(), image.width * 4);
        SDL_SetTextureBlendMode(memory.texture, SDL_BLENDMODE_BLEND);
        memory.version = version;
    }
    return static_cast<ImTextureID>(reinterpret_cast<intptr_t>(memory.texture));
}

void ControlPainter::paintPicture(Picture& picture, const Area& area)
{
    if (picture.image().pixels.empty())
        fill(area, color::Off);
    else
        ImGui::GetWindowDrawList()->AddImage(texture(picture, picture.image(), picture.version()), area.from, area.to);
    if (picture.has(kFrame))
        frame(area, color::Border);
}

//     +- caption ----+
//     |              |
//     +--------------+
void ControlPainter::paintGroup(const Control& group, const Area& area)
{
    ImDrawList* list = ImGui::GetWindowDrawList();
    const float top = std::floor(area.from.y + scaled(kLineHeight) / 2);
    const std::string caption = captionOf(group.text()).text;
    const float left = area.from.x + scaled(2 * kPadding);
    const float width = caption.empty() ? 0 : widthOf(toUtf8(caption)) + scaled(2 * kPadding);
    // The frame is one line that leaves the caption out.
    const ImVec2 corners[] = { { left, top }, { area.from.x, top }, { area.from.x, area.to.y }, { area.to.x, area.to.y },
                               { area.to.x, top }, { std::min(left + width, area.to.x), top } };
    for (const ImVec2& corner : corners)
        list->PathLineTo({ std::floor(corner.x) + 0.5f, std::floor(corner.y) + 0.5f });
    list->PathStroke(color::Line, g_scale);
    drawCaption({ { left + scaled(kPadding), area.from.y }, { area.to.x, area.from.y + scaled(kLineHeight) } }, group.text(),
                { textColor(group.isUsable()) });
}

void ControlPainter::paintSymbol(const Control& symbol, const Area& area)
{
    const char sign = symbol.text().empty() ? ' ' : symbol.text()[0];
    const ImU32 fillColor = sign == 'x' ? ImU32{ color::Error } : sign == '!' ? ImU32{ color::Warning } : ImU32{ color::Accent };
    ImGui::GetWindowDrawList()->AddCircleFilled({ (area.from.x + area.to.x) / 2, (area.from.y + area.to.y) / 2 },
                                                area.width() / 2, fillColor, 48);
    drawLine(area, symbol.text(), { color::AccentText, 0.5f, true });
}

// --- Edits ------------------------------------------------------------------------------

void ControlPainter::paintTyped(Control& control, const Area& area, i32 limit, bool digits,
                                std::function<void(std::string)> type)
{
    Memory& memory = remember(control);
    const bool usable = control.isUsable();
    const bool wanted = usable && m_front && control.hasFocus();
    const std::string bytes = control.text();
    const bool changed = memory.bytes != bytes;
    if (changed) {
        memory.bytes = bytes;
        memory.typed = toUtf8(bytes);
    }

    const bool lines = control.has(kLines);
    const bool readOnly = control.kind() == Kind::Edit && static_cast<Edit&>(control).isReadOnly();
    const bool frameless = control.has(kNoFrame);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        { scaled(kPadding), lines ? scaled(3) : std::max(0.0f, (area.height() - scaled(kFontHeight)) / 2) });
    ImGui::PushStyleColor(ImGuiCol_Text, textColor(usable));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, frameless ? ImU32{ color::Window } : usable && !readOnly ? ImU32{ color::Field }
                                                                                 : ImU32{ color::Off });
    ImGui::PushStyleColor(ImGuiCol_Border, frameless ? ImU32{ color::Window } : wanted ? ImU32{ color::Accent } : borderColor(usable));
    ImGui::BeginDisabled(!usable);

    // The library says where the focus is. Dear ImGui loses it to anything
    // that is clicked, and gets it back when the pointer is done.
    if (wanted && !memory.hadFocus)
        memory.selects = m_window->isFocusFromKeyboard();
    memory.hadFocus = wanted;
    if (wanted && !memory.isTyping && !ImGui::IsAnyMouseDown() && !m_listOpen)
        ImGui::SetKeyboardFocusHere();
    const ImGuiID id = ImGui::GetID("##text");
    if (changed)
        if (ImGuiInputTextState* state = ImGui::GetInputTextState(id))
            state->ReloadUserBufAndMoveToEnd();

    Typing typing{ &memory.typed, limit, digits };
    ImGuiInputTextFlags flags = ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackCharFilter
                                | ImGuiInputTextFlags_CallbackEdit;
    if (readOnly)
        flags |= ImGuiInputTextFlags_ReadOnly;
    ImGui::SetCursorScreenPos(area.from);
    bool edited;
    if (lines) {
        flags |= ImGuiInputTextFlags_WordWrap;
        if (!control.has(kEnterIsText))
            flags |= ImGuiInputTextFlags_CtrlEnterForNewLine;
        edited = ImGui::InputTextMultiline("##text", memory.typed.data(), memory.typed.capacity() + 1,
                                           { area.width(), area.height() }, flags, onTyping, &typing);
    } else {
        ImGui::SetNextItemWidth(area.width());
        edited = ImGui::InputText("##text", memory.typed.data(), memory.typed.capacity() + 1, flags, onTyping, &typing);
    }
    memory.isTyping = ImGui::IsItemActive();
    if (memory.isTyping && memory.selects) {
        ImGui::GetInputTextState(id)->SelectAll();
        memory.selects = false;
    }
    if (ImGui::IsItemActivated() && !control.hasFocus())
        act(m_window, [&control] { control.focus(); });
    if (edited) {
        memory.bytes = fromUtf8(memory.typed);
        act(m_window, [type = std::move(type), text = memory.bytes] { type(text); });
    }
    ImGui::EndDisabled();
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar();
}

void ControlPainter::paintEdit(Edit& edit, const Area& area)
{
    paintTyped(edit, area, edit.limit(), edit.has(kDigits), [&edit](const std::string& text) { edit.type(text); });
}

void ControlPainter::paintSpin(Spin& spin, const Area& area)
{
    const bool usable = spin.isUsable();
    const float middle = std::floor((area.from.y + area.to.y) / 2);
    const Area halves[] = { { area.from, { area.to.x, middle } }, { { area.from.x, middle }, area.to } };
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
    for (i32 half = 0; half < 2; ++half) {
        const Touch touch = this->touch(half == 0 ? "##up" : "##down", halves[half], usable);
        if (touch.clicked) {
            // Held for a while, the arrow takes longer steps.
            const float held = ImGui::GetIO().MouseDownDuration[ImGuiMouseButton_Left];
            const i32 step = (half == 0 ? 1 : -1) * (held < 2 ? 1 : held < 5 ? 5 : 20);
            act(m_window, [&spin, step] { spin.step(step); });
        }
        fill(halves[half], !usable ? ImU32{ color::Off } : touch.held ? ImU32{ color::ButtonHeld }
                           : touch.hovered ? ImU32{ color::ButtonHovered } : ImU32{ color::Button });
        frame(halves[half], borderColor(usable));
        arrow(halves[half], half == 0 ? ImGuiDir_Up : ImGuiDir_Down, textColor(usable));
    }
    ImGui::PopItemFlag();
}

// --- Lists ---------------------------------------------------------------------------------

bool ControlPainter::beginRows(const Control& control, const Area& area, ImVec2 content)
{
    fill(area, control.isUsable() ? ImU32{ color::Field } : ImU32{ color::Off });
    frame(area, borderColor(control.isUsable()));
    showFocus(control, area);
    const Area inside{ { area.from.x + g_scale, area.from.y + g_scale }, { area.to.x - g_scale, area.to.y - g_scale } };
    ImGui::SetCursorScreenPos(inside.from);
    ImGui::SetNextWindowContentSize(content);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0, 0 });
    const bool visible = ImGui::BeginChild("##rows", { inside.width(), inside.height() }, 0,
                                           control.has(kColumns) ? ImGuiWindowFlags_HorizontalScrollbar : 0);
    ImGui::PopStyleVar();
    return visible;
}

void ControlPainter::endRows()
{
    ImGui::EndChild();
}

void ControlPainter::paintCombo(Combo& combo, const Area& area)
{
    const bool usable = combo.isUsable();
    Memory& memory = remember(combo);
    const Area button = combo.has(kTyped) ? Area{ { area.to.x - scaled(18), area.from.y }, area.to } : area;
    if (combo.has(kTyped))
        paintTyped(combo, { area.from, { button.from.x, area.to.y } }, combo.limit(), combo.isDigitsOnly(),
                   [&combo](const std::string& text) { combo.type(text); });
    const Touch touch = this->touch(combo, button);
    // A click on the open combo has closed the list already.
    if (touch.pressed && !memory.wasOpen)
        ImGui::OpenPopup("##list");

    fill(button, !usable ? ImU32{ color::Off } : touch.hovered ? ImU32{ color::ButtonHovered } : ImU32{ color::Field },
         scaled(2));
    frame(button, borderColor(usable), scaled(2));
    arrow({ { area.to.x - scaled(18), area.from.y }, area.to }, ImGuiDir_Down, textColor(usable));
    if (!combo.has(kTyped)) {
        drawLine(padded(area, kPadding, 18), combo.text(), { textColor(usable), combo.has(kRightAligned) ? 1.0f : 0.0f });
        showFocus(combo, area);
    }

    // The list lies below, or above where there is no room below.
    const float row = scaled(kRowHeight);
    const float height = std::min(scaled(std::max(combo.listHeight(), 2 * kRowHeight)),
                                  row * static_cast<float>(std::max(1, combo.count()))) + 2 * g_scale;
    const bool below = area.to.y + height <= ImGui::GetMainViewport()->Size.y;
    ImGui::SetNextWindowPos({ area.from.x, below ? area.to.y : area.from.y - height });
    ImGui::SetNextWindowSize({ area.width(), height });
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { g_scale, g_scale });
    memory.wasOpen = ImGui::BeginPopup("##list", ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav);
    ImGui::PopStyleVar();
    if (!memory.wasOpen)
        return;
    m_listOpen = true;
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    for (i32 index = 0; index < combo.count(); ++index) {
        const float top = start.y + row * static_cast<float>(index);
        const Area line{ { start.x, top }, { start.x + width, top + row } };
        ImGui::PushID(index);
        const Touch item = this->touch("##item", line, true);
        ImGui::PopID();
        const bool selected = index == combo.selected();
        if (selected || item.hovered)
            fill(line, selected ? ImU32{ color::Row } : ImU32{ color::RowHovered });
        drawLine(padded(line, kPadding, 0), combo.itemText(index), {});
        if (selected && (ImGui::IsWindowAppearing() || memory.scrolledTo != index)) {
            ImGui::SetScrollFromPosY(top - ImGui::GetWindowPos().y + row / 2, 0.5f);
            memory.scrolledTo = index;
        }
        if (item.clicked) {
            act(m_window, [&combo, index] { combo.choose(index); });
            ImGui::CloseCurrentPopup();
        }
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)
        || ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_Tab, false))
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void ControlPainter::paintList(List& list, const Area& area)
{
    const float row = scaled(kRowHeight);
    const i32 perColumn = list.has(kColumns) ? list.rowsInSight() : std::max(1, list.count());
    const i32 columns = (list.count() + perColumn - 1) / perColumn;
    const float columnWidth = list.has(kColumns) ? scaled(list.columnWidth()) : 0;
    const bool usable = list.isUsable();
    auto* checks = list.kind() == Kind::CheckList ? static_cast<CheckList*>(&list) : nullptr;
    if (beginRows(list, area, { columnWidth * static_cast<float>(columns), row * static_cast<float>(std::min(perColumn, list.count())) })) {
        Memory& memory = remember(list);
        const ImVec2 start = ImGui::GetCursorScreenPos();
        const float width = columnWidth > 0 ? columnWidth : ImGui::GetContentRegionAvail().x;
        for (i32 index = 0; index < list.count(); ++index) {
            const ImVec2 corner(start.x + width * static_cast<float>(index / perColumn),
                                start.y + row * static_cast<float>(index % perColumn));
            const Area line{ corner, { corner.x + width, corner.y + row } };
            if (!ImGui::IsRectVisible(line.from, line.to))
                continue;
            ImGui::PushID(index);
            const Area box = shrunk({ line.from, { line.from.x + row, line.to.y } }, (kRowHeight - kBoxSize) / 2);
            const bool itemUsable = usable && (!checks || checks->isItemEnabled(index));
            const Touch boxTouch = checks ? this->touch("##box", box, itemUsable) : Touch();
            const Touch item = this->touch("##item", padded(line, checks ? static_cast<i32>(kRowHeight) : 0, 0), usable);
            ImGui::PopID();
            if (index == list.selected())
                fill(line, color::Row);
            else if (item.hovered)
                fill(line, color::RowHovered);
            if (checks)
                paintBox(box, checks->check(index), itemUsable, boxTouch.hovered);
            drawRowText(padded(line, checks ? kRowHeight + kPadding : static_cast<i32>(kPadding), 0), list.itemText(index),
                        list.tabStops(), { textColor(itemUsable) });
            if (boxTouch.clicked)
                act(m_window, [checks, index] { checks->toggle(index); });
            if (item.pressed)
                act(m_window, [&list, index] { list.choose(index); });
            if (item.twice)
                act(m_window, [&list] { list.doubleClick(); });
        }
        if (memory.scrolls != list.scrolls()) {
            memory.scrolls = list.scrolls();
            if (!list.has(kColumns))
                ImGui::SetScrollY(row * static_cast<float>(list.top()));
            else if (list.selected() != -1)
                ImGui::SetScrollFromPosX(start.x + width * (static_cast<float>(list.selected() / perColumn) + 0.5f)
                                             - ImGui::GetWindowPos().x, 0.5f);
        }
    }
    endRows();
}

void ControlPainter::paintTree(Tree& tree, const Area& area)
{
    const float row = scaled(kRowHeight);
    const std::vector<Tree::Item*> items = tree.itemsInSight();
    const bool usable = tree.isUsable();
    if (beginRows(tree, area, { 0, row * static_cast<float>(items.size()) })) {
        Memory& memory = remember(tree);
        const ImVec2 start = ImGui::GetCursorScreenPos();
        const float width = ImGui::GetContentRegionAvail().x;
        float top = start.y;
        for (Tree::Item* item : items) {
            const Area line{ { start.x, top }, { start.x + width, top + row } };
            top += row;
            if (item == tree.scrollTarget() && memory.scrolls != tree.scrolls()) {
                memory.scrolls = tree.scrolls();
                ImGui::SetScrollFromPosY(line.from.y - ImGui::GetWindowPos().y + row / 2, 0.5f);
            }
            i32 level = 0;
            for (const Tree::Item* parent = item->parent; parent; parent = parent->parent)
                ++level;
            const Area sign{ { line.from.x + scaled(level * kIndent), line.from.y },
                             { line.from.x + scaled((level + 1) * kIndent), line.to.y } };
            const Area text{ { sign.to.x, line.from.y }, line.to };
            ImGui::PushID(item);
            const Touch signTouch = touch("##sign", sign, usable && !item->children.empty());
            const Touch itemTouch = touch("##item", text, usable);
            ImGui::PopID();
            if (item == tree.selected())
                fill(line, color::Row);
            else if (itemTouch.hovered)
                fill(line, color::RowHovered);
            if (!item->children.empty())
                arrow(sign, item->open ? ImGuiDir_Down : ImGuiDir_Right, textColor(usable));
            drawLine(padded(text, 2, 0), item->text, { textColor(usable), 0, item->bold });
            if (signTouch.clicked || (itemTouch.twice && !item->children.empty()))
                act(m_window, [&tree, item] { tree.expand(item, !item->open); });
            if (itemTouch.pressed)
                act(m_window, [&tree, item] {
                    tree.focus();
                    tree.select(item);
                });
        }
    }
    endRows();
}

void ControlPainter::paintTabs(TabStrip& tabs, const Area& area)
{
    const bool usable = tabs.isUsable();
    const float bodyTop = area.from.y + scaled(tabs.tabsHeight());
    frame({ { area.from.x, bodyTop }, area.to }, color::Line);
    const std::vector<Rect> places = tabs.places();
    for (i32 index = 0; index < tabs.count(); ++index) {
        const Area tab = placed(places[static_cast<size_t>(index)], area.from);
        ImGui::PushID(index);
        const Touch touch = this->touch("##tab", tab, usable);
        ImGui::PopID();
        if (touch.pressed)
            act(m_window, [&tabs, index] { tabs.choose(index); });
        const bool selected = index == tabs.selected();
        fill(tab, selected ? ImU32{ color::Field } : touch.hovered ? ImU32{ color::ButtonHovered } : ImU32{ color::Off });
        frame({ tab.from, { tab.to.x + g_scale, tab.to.y } }, color::Line);
        if (selected)
            fill({ tab.from, { tab.to.x, tab.from.y + scaled(2) } }, usable ? ImU32{ color::Accent } : ImU32{ color::TextOff });
        drawCaption(tab, tabs.tabText(index), { textColor(usable), 0.5f });
        if (selected)
            showFocus(tabs, shrunk(tab, 3));
    }
}

void ControlPainter::paintTable(Table& table, const Area& area)
{
    const bool usable = table.isUsable();
    // The headings, and the rows below them.
    const float headBottom = area.from.y + scaled(kRowHeight + 4);
    float x = area.from.x;
    for (size_t column = 0; column < table.columns().size(); ++column) {
        const bool last = column + 1 == table.columns().size();
        const Area head{ { x, area.from.y }, { last ? area.to.x : x + scaled(table.columns()[column].width), headBottom } };
        x = head.to.x;
        ImGui::PushID(static_cast<int>(column));
        const Touch touch = this->touch("##head", head, usable);
        ImGui::PopID();
        if (touch.clicked)
            act(m_window, [&table, index = static_cast<i32>(column)] { table.clickColumn(index); });
        fill(head, touch.hovered ? ImU32{ color::ButtonHovered } : ImU32{ color::Off });
        frame(head, borderColor(usable));
        drawLine(padded(head, kPadding, kPadding), table.columns()[column].title, { textColor(usable) });
    }
    const float row = scaled(kRowHeight);
    const Area body{ { area.from.x, headBottom - g_scale }, area.to };
    if (beginRows(table, body, { 0, row * static_cast<float>(table.count()) })) {
        Memory& memory = remember(table);
        const ImVec2 start = ImGui::GetCursorScreenPos();
        const float width = ImGui::GetContentRegionAvail().x;
        for (i32 index = 0; index < table.count(); ++index) {
            const float top = start.y + row * static_cast<float>(index);
            const Area line{ { start.x, top }, { start.x + width, top + row } };
            ImGui::PushID(index);
            const Touch touch = this->touch("##row", line, usable);
            ImGui::PopID();
            if (index == table.selected())
                fill(line, color::Row);
            else if (touch.hovered)
                fill(line, color::RowHovered);
            float left = line.from.x;
            for (size_t column = 0; column < table.columns().size(); ++column) {
                const float right = std::min(line.to.x, left + scaled(table.columns()[column].width));
                drawLine(padded({ { left, line.from.y }, { right, line.to.y } }, kPadding, kPadding),
                         table.cell(index, static_cast<i32>(column)), { textColor(usable) });
                left = right;
            }
            if (touch.pressed)
                act(m_window, [&table, index] {
                    table.focus();
                    table.select(index);
                });
            if (touch.twice)
                act(m_window, [&table] { table.doubleClick(); });
        }
        if (memory.scrolls != table.scrolls()) {
            memory.scrolls = table.scrolls();
            if (table.selected() != -1)
                ImGui::SetScrollFromPosY(start.y + row * (static_cast<float>(table.selected()) + 0.5f)
                                             - ImGui::GetWindowPos().y, 0.5f);
        }
    }
    endRows();
}

// --- Gauges ------------------------------------------------------------------------------------

//     ----------[]--------
//     |    |    |    |    |
void ControlPainter::paintSlider(Gauge& gauge, const Area& area)
{
    const bool usable = gauge.isUsable();
    const Touch touch = this->touch(gauge, area);
    const float half = scaled(5);
    const float left = area.from.x + half;
    const float length = area.width() - 2 * half;
    const i32 steps = std::max(1, gauge.highest() - gauge.lowest());
    if (touch.held) {
        const float share = std::clamp((ImGui::GetIO().MousePos.x - left) / length, 0.0f, 1.0f);
        const i32 position = gauge.lowest() + static_cast<i32>(std::lround(share * static_cast<float>(steps)));
        if (position != gauge.position())
            act(m_window, [&gauge, position] { gauge.slide(position); });
    }
    const float middle = std::floor(area.from.y + area.height() * (gauge.has(kTicks) ? 0.4f : 0.5f));
    fill({ { left, middle - scaled(1) }, { left + length, middle + scaled(1) } }, color::Border);
    ImDrawList* list = ImGui::GetWindowDrawList();
    if (gauge.has(kTicks) && length / static_cast<float>(steps) >= scaled(3))
        for (i32 step = 0; step <= steps; ++step) {
            const float x = std::floor(left + length * static_cast<float>(step) / static_cast<float>(steps));
            list->AddLine({ x, area.to.y - scaled(6) }, { x, area.to.y - scaled(1) }, borderColor(usable), g_scale);
        }
    const float x = std::floor(left + length * static_cast<float>(gauge.position() - gauge.lowest()) / static_cast<float>(steps));
    const Area grip{ { x - half, middle - scaled(9) }, { x + half, middle + scaled(9) } };
    fill(grip, !usable ? ImU32{ color::Off } : touch.held ? ImU32{ color::ButtonHeld } : ImU32{ color::Button }, scaled(3));
    frame(grip, m_front && gauge.hasFocus() ? ImU32{ color::Accent } : borderColor(usable), scaled(3));
}

void ControlPainter::paintProgress(const Gauge& gauge, const Area& area)
{
    fill(area, color::Field);
    const float share = static_cast<float>(gauge.position() - gauge.lowest())
                        / static_cast<float>(std::max(1, gauge.highest() - gauge.lowest()));
    fill({ area.from, { area.from.x + area.width() * share, area.to.y } }, color::Accent);
    frame(area, color::Border);
}

// --- Toolbars --------------------------------------------------------------------------------------

float ControlPainter::paintToolbar(Toolbar& toolbar, ImVec2 origin, float width)
{
    MainWindow& main = *Desktop::current().mainWindow();
    const float space = scaled(4);
    ImVec2 at = origin;
    // The pictures are drawn twice their size, a whole number of pixels.
    const float grow = 2 * std::max(1.0f, std::floor(g_scale));
    const ImVec2 picture(static_cast<float>(toolbar.pictureWidth()) * grow, static_cast<float>(toolbar.pictureHeight()) * grow);
    const float height = picture.y + 2 * space;
    i32 number = 0;
    for (i32 command : toolbar.commands()) {
        if (command == 0) {
            at.x += space;
            fill({ { at.x, at.y + space }, { at.x + g_scale, at.y + height - space } }, color::Line);
            at.x += space;
            continue;
        }
        const std::string tip = main.tip(command);
        const std::string label = tip.empty() ? std::to_string(command) : tip;
        const bool pictured = !toolbar.pictures().pixels.empty();
        const float inner = pictured ? picture.x : widthOf(toUtf8(label));
        if (at.x > origin.x && at.x + inner + 2 * space > origin.x + width)
            at = { origin.x, at.y + height };
        const Area button{ at, { at.x + inner + 2 * space, at.y + height } };
        at.x = button.to.x;
        const CommandState state = main.state(command);
        ImGui::PushID(command);
        const Touch touch = this->touch("##tool", button, true);
        if (pictured && !tip.empty())
            ImGui::SetItemTooltip("%s", toUtf8(tip).c_str());
        ImGui::PopID();
        if (touch.hovered)
            m_pointed = command;
        if (touch.clicked && state.enabled)
            act(m_window, [&toolbar, command] { toolbar.click(command); });
        if (state.checked || (touch.hovered && state.enabled)) {
            fill(button, touch.held || state.checked ? ImU32{ color::ButtonHeld } : ImU32{ color::ButtonHovered }, scaled(3));
            frame(button, color::Border, scaled(3));
        }
        if (pictured) {
            const float share = static_cast<float>(toolbar.pictureWidth()) / static_cast<float>(toolbar.pictures().width);
            const ImVec2 corner(button.from.x + space, button.from.y + space);
            ImGui::GetWindowDrawList()->AddImage(texture(toolbar, toolbar.pictures(), toolbar.version()), corner,
                                                 { corner.x + picture.x, corner.y + picture.y },
                                                 { share * static_cast<float>(number), 0 },
                                                 { share * static_cast<float>(number + 1), 1 },
                                                 state.enabled ? IM_COL32_WHITE : IM_COL32(255, 255, 255, 90));
        } else {
            drawLine(button, label, { textColor(state.enabled), 0.5f });
        }
        ++number;
    }
    return at.y + height - origin.y;
}

// --- The view ------------------------------------------------------------------------------------------

//     +------------------+
//     |   +----------+   |     In the middle where there is more room than
//     |   | picture  |   |     picture, and scrolled where there is less.
//     |   +----------+   |
//     +------------------+
void ControlPainter::paintView(View& view, const Area& area, bool usable)
{
    fill(area, color::Off);
    const ImVec2 size(scaled(view.image().width), scaled(view.image().height));
    ImGui::SetCursorScreenPos(area.from);
    ImGui::SetNextWindowContentSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0, 0 });
    ImGui::BeginChild("##view", { area.width(), area.height() }, 0,
                      ImGuiWindowFlags_HorizontalScrollbar | (usable ? 0 : ImGuiWindowFlags_NoInputs));
    ImGui::PopStyleVar();
    const ImVec2 room = ImGui::GetCurrentWindow()->InnerRect.GetSize();
    ImVec2 corner = ImGui::GetCursorScreenPos();
    corner.x += std::floor(std::max(0.0f, (room.x - size.x) / 2));
    corner.y += std::floor(std::max(0.0f, (room.y - size.y) / 2));
    const Area place{ corner, { corner.x + size.x, corner.y + size.y } };
    m_viewPlace = { static_cast<i32>(corner.x), static_cast<i32>(corner.y), static_cast<i32>(size.x), static_cast<i32>(size.y) };
    ImGui::GetWindowDrawList()->AddImage(texture(view, view.image(), view.version()), place.from, place.to);
    // The pointer has no place while it is outside the window.
    if (usable && ImGui::IsMousePosValid()) {
        const ImVec2 pointer = ImGui::GetIO().MousePos;
        const i32 x = static_cast<i32>((pointer.x - corner.x) / g_scale);
        const i32 y = static_cast<i32>((pointer.y - corner.y) / g_scale);
        const Touch touch = this->touch("##picture", place, true);
        if (touch.pressed)
            act(nullptr, [&view, x, y] { view.onPress(x, y); });
        if (touch.twice)
            act(nullptr, [&view, x, y] { view.onDoublePress(x, y); });
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
            act(nullptr, [&view, x, y] { view.onRightClick(x, y); });
        const std::string tip = touch.hovered ? view.tip(x, y) : std::string();
        if (!tip.empty())
            ImGui::SetItemTooltip("%s", toUtf8(tip).c_str());
    }
    ImGui::EndChild();
}

}
