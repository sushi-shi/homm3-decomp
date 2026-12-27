// The controls that are not lists.
#include "Dialogs/Control.h"

#include "Dialogs/Dialog.h"
#include "Dialogs/Layout.h"

#include <algorithm>
#include <charconv>

namespace dialogs {
namespace {

u32 g_serials = 0;

}

Control::Control(const ControlTemplate& shape)
    : m_kind(shape.kind),
      m_id(shape.id),
      m_style(shape.style),
      m_serial(++g_serials),
      m_rect(toPixels(shape.units)),
      m_text(shape.text),
      m_visible(!(shape.style & kHidden))
{
}

Control::~Control() = default;

void Control::enable(bool enabled)
{
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    onEnable(enabled);
}

bool Control::isUsable() const
{
    for (const Control* control = this; control; control = control->m_parent)
        if (!control->m_enabled || !control->m_visible || control->m_removed)
            return false;
    return true;
}

Control* Control::next() const
{
    const std::vector<Control*>& all = m_parent->children();
    const auto self = std::find(all.begin(), all.end(), this);
    return self == all.end() || self + 1 == all.end() ? nullptr : self[1];
}

void Control::placeAfter(const Control& other)
{
    std::vector<Control*>& all = m_parent->m_children;
    all.erase(std::find(all.begin(), all.end(), this));
    all.insert(std::find(all.begin(), all.end(), &other) + 1, this);
}

void Control::remove()
{
    if (m_removed)
        return;
    Dialog& root = m_parent->root();
    if (hasFocus())
        root.m_focus = nullptr;
    std::vector<Control*>& all = m_parent->m_children;
    all.erase(std::find(all.begin(), all.end(), this));
    m_removed = true;
}

void Control::focus()
{
    if (takesFocus())
        m_parent->root().setFocus(this);
}

bool Control::hasFocus() const
{
    return m_parent && m_parent->root().focused() == this;
}

bool Control::tell(Event event, i32 first, i32 second)
{
    return m_parent && m_parent->notify(event, m_id, first, second);
}

// --- Button ----------------------------------------------------------------

//     (o) ( ) ( ) | (o) ( )
//      ^ kGroupStart ^ kGroupStart
std::vector<Button*> Button::group() const
{
    std::vector<Button*> buttons;
    bool within = false;
    for (Control* control : parent()->children()) {
        if (control->has(kGroupStart) || control->kind() == Kind::Text) {
            if (within)
                break;
            buttons.clear();
        }
        within = within || control == this;
        if (control->kind() == Kind::RadioButton)
            buttons.push_back(static_cast<Button*>(control));
    }
    return buttons;
}

bool Button::isTabStop() const
{
    if (kind() == Kind::PushButton)
        return !has(kNoTabStop);
    if (kind() == Kind::CheckBox)
        return has(kTabStop);
    const std::vector<Button*> all = group();
    const auto checked = std::find_if(all.begin(), all.end(),
                                      [](const Button* button) { return button->check() != 0 && button->isUsable(); });
    if (checked != all.end())
        return *checked == this;
    const auto first = std::find_if(all.begin(), all.end(), [](const Button* button) { return button->isUsable(); });
    return first != all.end() && *first == this;
}

bool Button::press(KeyPress press)
{
    if (press.key != Key::Space)
        return false;
    click();
    return true;
}

void Button::click()
{
    if (!isUsable())
        return;
    focus();
    // The control that lost the focus may have changed the dialog.
    if (!isUsable())
        return;
    if (kind() == Kind::RadioButton) {
        for (Button* button : group())
            button->m_check = button == this;
    } else if (kind() == Kind::CheckBox && !has(kThreeStates)) {
        m_check = !m_check;
    }
    if (!tell(Event::Click) && kind() == Kind::PushButton)
        parent()->answer(id());
}

void Button::doubleClick()
{
    if (isUsable())
        tell(Event::DoubleClick);
}

// --- Text and Picture --------------------------------------------------------

void Text::click()
{
    if (isUsable() && has(kClickable))
        tell(Event::Click);
}

Image imageFrom15Bit(const u16* pixels, i32 width, i32 height, i32 pitch)
{
    Image image{ width, height, {} };
    image.pixels.reserve(static_cast<size_t>(width) * static_cast<size_t>(height));
    const auto widen = [](u32 bits) { return bits << 3 | bits >> 2; };
    for (i32 y = 0; y < height; ++y)
        for (i32 x = 0; x < width; ++x) {
            const u32 pixel = pixels[y * pitch + x];
            image.pixels.push_back(widen(pixel >> 10 & 31) | widen(pixel >> 5 & 31) << 8 | widen(pixel & 31) << 16
                                   | 0xFF000000u);
        }
    return image;
}

void Picture::setImage(Image image)
{
    m_image = std::move(image);
    ++m_version;
}

// --- View --------------------------------------------------------------------

View::View() : Control({ Kind::View, 0, {}, 0, "" }) {}

void View::setImage(Image image)
{
    m_image = std::move(image);
    ++m_version;
}

// --- Edit --------------------------------------------------------------------

Edit::Edit(const ControlTemplate& shape) : Control(shape), m_readOnly((shape.style & kReadOnly) != 0) {}

void Edit::setText(const std::string& text)
{
    Control::setText(text);
    if (!has(kLines))
        tell(Event::Change);
}

bool Edit::press(KeyPress press)
{
    // The arrows of the spin at its end; in the text of several lines they
    // move the cursor.
    if (m_spin && (press.key == Key::Up || press.key == Key::Down)) {
        m_spin->step(press.key == Key::Up ? 1 : -1);
        return true;
    }
    return press.key == Key::Enter && has(kLines) && (has(kEnterIsText) || (press.modifiers & kControl));
}

void Edit::type(const std::string& text)
{
    if (!isUsable() || m_readOnly)
        return;
    focus();
    Control::setText(text);
    tell(Event::Change);
}

// --- Spin --------------------------------------------------------------------

void Spin::setRange(i32 lowest, i32 highest)
{
    m_lowest = lowest;
    m_highest = highest;
}

void Spin::setPosition(i32 position)
{
    m_position = std::clamp(position, m_lowest, m_highest);
    if (m_edit)
        m_edit->setText(std::to_string(m_position));
}

i32 Spin::position() const
{
    if (m_edit) {
        const std::string text = m_edit->text();
        i32 number = 0;
        const auto end = std::from_chars(text.data(), text.data() + text.size(), number);
        if (end.ec == std::errc() && number >= m_lowest && number <= m_highest)
            return number;
    }
    return m_position;
}

i32 Spin::stepAfter(double seconds) const
{
    return std::min(m_longestStep, seconds < 2 ? 1 : seconds < 5 ? 5 : 20);
}

void Spin::step(i32 step)
{
    if (!isUsable())
        return;
    if (m_edit)
        m_edit->focus();
    const i32 from = position();
    if (parent()->handles(Event::Step, id()) && !tell(Event::Step, from, step))
        return;
    setPosition(from + step);
}

// --- Gauge -------------------------------------------------------------------

void Gauge::setRange(i32 lowest, i32 highest)
{
    m_lowest = lowest;
    m_highest = highest;
    m_position = std::clamp(m_position, lowest, highest);
}

void Gauge::setPosition(i32 position)
{
    m_position = std::clamp(position, m_lowest, m_highest);
}

bool Gauge::press(KeyPress press)
{
    const i32 page = std::max(1, (m_highest - m_lowest) / 5);
    switch (press.key) {
    case Key::Left:
    case Key::Up:
        slide(m_position - 1);
        return true;
    case Key::Right:
    case Key::Down:
        slide(m_position + 1);
        return true;
    case Key::PageUp:
        slide(m_position - page);
        return true;
    case Key::PageDown:
        slide(m_position + page);
        return true;
    case Key::Home:
        slide(m_lowest);
        return true;
    case Key::End:
        slide(m_highest);
        return true;
    default:
        return false;
    }
}

void Gauge::slide(i32 position)
{
    if (!isUsable())
        return;
    focus();
    setPosition(position);
    tell(Event::Select);
}

std::unique_ptr<Control> makeControl(const ControlTemplate& shape)
{
    switch (shape.kind) {
    case Kind::Text:
        return std::make_unique<Text>(shape);
    case Kind::Picture:
        return std::make_unique<Picture>(shape);
    case Kind::PushButton:
    case Kind::CheckBox:
    case Kind::RadioButton:
        return std::make_unique<Button>(shape);
    case Kind::Edit:
        return std::make_unique<Edit>(shape);
    case Kind::Combo:
        return std::make_unique<Combo>(shape);
    case Kind::List:
        return std::make_unique<List>(shape);
    case Kind::CheckList:
        return std::make_unique<CheckList>(shape);
    case Kind::Spin:
        return std::make_unique<Spin>(shape);
    case Kind::Tree:
        return std::make_unique<Tree>(shape);
    case Kind::TabStrip:
        return std::make_unique<TabStrip>(shape);
    case Kind::Table:
        return std::make_unique<Table>(shape);
    case Kind::Slider:
    case Kind::Progress:
        return std::make_unique<Gauge>(shape);
    case Kind::Line:
    case Kind::Group:
    case Kind::Symbol:
    case Kind::Panel:
    case Kind::Toolbar:
    case Kind::View:
        break;
    }
    return std::make_unique<Control>(shape);
}

}
