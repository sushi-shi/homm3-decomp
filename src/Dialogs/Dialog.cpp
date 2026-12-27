#include "Dialogs/Dialog.h"

#include "Dialogs/Desktop.h"
#include "Dialogs/Layout.h"

#include <algorithm>

namespace dialogs {

const DialogTemplate kEmptyPanel = { 0, "kEmptyPanel", 0, 0, kInside | kHidden, "", {} };

namespace {

ControlTemplate frameOf(const DialogTemplate& shape)
{
    return { Kind::Panel, shape.id, { 0, 0, shape.width, shape.height }, shape.style, shape.text };
}

}

Dialog::Dialog(i32 id) : Dialog(Desktop::current().resources().dialog(id)) {}

Dialog::Dialog(const DialogTemplate& shape) : Control(frameOf(shape))
{
    Control* before = nullptr;
    for (const ControlTemplate& row : shape.controls) {
        Control& control = adopt(makeControl(row));
        // A spin inside its edit takes the end of the edit's room:
        //
        //     +-----------+      +-------+--+
        //     | 25        |  ->  | 25    |^v|
        //     +-----------+      +-------+--+
        if (control.has(kInsideEdit) && before && before->kind() == Kind::Edit) {
            Edit& edit = static_cast<Edit&>(*before);
            Spin& spin = static_cast<Spin&>(control);
            edit.m_spin = &spin;
            spin.m_edit = &edit;
            const Rect whole = edit.rect();
            const i32 width = spin.rect().width;
            edit.setRect({ whole.x, whole.y, whole.width - width, whole.height });
            spin.setRect({ whole.right() - width, whole.y, width, whole.height });
        }
        before = &control;
    }
}

Dialog::~Dialog()
{
    detach();
    // A panel may outlive the dialog it was in.
    for (Control* child : m_children)
        child->m_parent = nullptr;
}

void Dialog::detach()
{
    if (m_parent) {
        Dialog& window = root();
        for (Control* control = window.m_focus; control; control = control->m_parent)
            if (control == this) {
                window.m_focus = nullptr;
                break;
            }
        std::vector<Control*>& siblings = m_parent->m_children;
        siblings.erase(std::remove(siblings.begin(), siblings.end(), this), siblings.end());
        m_parent = nullptr;
    }
    Desktop::drop(*this);
}

Control& Dialog::adopt(std::unique_ptr<Control> control)
{
    control->m_parent = this;
    m_children.push_back(control.get());
    m_owned.push_back(std::move(control));
    return *m_owned.back();
}

// --- Opening and closing -------------------------------------------------------

void Dialog::start()
{
    m_started = true;
    onInit();
    if (!m_parent && !m_focus)
        stepFocus(false);
}

i32 Dialog::run()
{
    if (m_started)
        throw std::logic_error("dialog " + std::to_string(id()) + " has run already");
    struct Shown {
        Dialog& dialog;
        ~Shown() { Desktop::drop(dialog); }
    };
    Desktop& desktop = Desktop::current();
    const Shown shown{ *this };
    // The dialog is there while onInit runs, so that a question it asks comes
    // over it.
    desktop.add(*this, true);
    start();
    while (m_answer == 0)
        desktop.frame();
    return m_answer;
}

void Dialog::open()
{
    Desktop::current().add(*this, false);
    start();
}

void Dialog::close(i32 answer)
{
    m_answer = answer;
    // run() drops a dialog that waits, and a panel is on no list.
    if (!Desktop::current().isWaiting(*this))
        Desktop::drop(*this);
}

void Dialog::create(Dialog& parent)
{
    m_parent = &parent;
    parent.m_children.push_back(this);
    start();
}

void Dialog::placeAt(const Control& frame)
{
    setRect({ frame.rect().x, frame.rect().y, rect().width, rect().height });
    placeAfter(frame);
}

void Dialog::onOK()
{
    takeValues();
    close(IDOK);
}

// --- The controls ----------------------------------------------------------------

std::string Dialog::describe(i32 id) const
{
    return "control " + std::to_string(id) + " of dialog " + std::to_string(this->id());
}

Control* Dialog::find(i32 id) const
{
    const auto found = std::find_if(m_children.begin(), m_children.end(),
                                    [id](const Control* control) { return control->id() == id; });
    return found == m_children.end() ? nullptr : *found;
}

Control& Dialog::control(i32 id) const
{
    Control* found = find(id);
    if (!found)
        throw std::logic_error(describe(id) + " is not there");
    return *found;
}

i32 Dialog::radio(i32 firstId) const
{
    const std::vector<Button*> group = get<Button>(firstId).group();
    const auto on = std::find_if(group.begin(), group.end(), [](const Button* button) { return button->check() != 0; });
    return on == group.end() ? -1 : static_cast<i32>(on - group.begin());
}

void Dialog::setRadio(i32 firstId, i32 index)
{
    i32 place = 0;
    for (Button* button : get<Button>(firstId).group())
        button->setCheck(place++ == index);
}

// --- Variables shown in controls ---------------------------------------------------

void Dialog::bindText(i32 id, std::string& value)
{
    // An equal text is not written again, which would tell of a change.
    m_bindings.push_back({ [this, id, &value] {
                              if (control(id).text() != value)
                                  control(id).setText(value);
                          },
                           [this, id, &value] { value = control(id).text(); } });
}

void Dialog::bindCheck(i32 id, i32& value)
{
    m_bindings.push_back({ [this, id, &value] { get<Button>(id).setCheck(value); },
                           [this, id, &value] { value = get<Button>(id).check(); } });
}

void Dialog::bindRadio(i32 firstId, i32& value)
{
    m_bindings.push_back({ [this, firstId, &value] { setRadio(firstId, value); },
                           [this, firstId, &value] { value = radio(firstId); } });
}

void Dialog::showValues()
{
    for (const Binding& binding : m_bindings)
        binding.show();
}

void Dialog::takeValues()
{
    for (const Binding& binding : m_bindings)
        binding.take();
}

// --- The focus ------------------------------------------------------------------------

Dialog& Dialog::root()
{
    Dialog* dialog = this;
    while (dialog->m_parent)
        dialog = dialog->m_parent;
    return *dialog;
}

const Dialog& Dialog::root() const
{
    return const_cast<Dialog*>(this)->root();
}

void Dialog::setFocus(Control* control)
{
    Dialog& window = root();
    if (window.m_focus == control)
        return;
    window.m_focusFromKeyboard = false;
    Control* before = window.m_focus;
    window.m_focus = control;
    if (before)
        before->tell(Event::FocusLost);
    // The handler may have moved it on.
    if (control && window.m_focus == control)
        control->tell(Event::Focus);
}

std::vector<Control*> Dialog::usableControls() const
{
    std::vector<Control*> controls;
    for (Control* control : m_children) {
        if (!control->m_enabled || !control->m_visible)
            continue;
        if (control->kind() == Kind::Panel) {
            const std::vector<Control*> inside = static_cast<const Dialog*>(control)->usableControls();
            controls.insert(controls.end(), inside.begin(), inside.end());
        } else {
            controls.push_back(control);
        }
    }
    return controls;
}

void Dialog::stepFocus(bool backwards)
{
    std::vector<Control*> controls = usableControls();
    if (backwards)
        std::reverse(controls.begin(), controls.end());
    // From the control behind the one with the focus, round to it again.
    const auto focused = std::find(controls.begin(), controls.end(), m_focus);
    if (focused != controls.end())
        std::rotate(controls.begin(), focused + 1, controls.end());
    const auto stop = std::find_if(controls.begin(), controls.end(),
                                   [](const Control* control) { return control->isTabStop(); });
    if (stop == controls.end())
        return;
    setFocus(*stop);
    m_focusFromKeyboard = true;
}

void Dialog::focusAfter(const Control& other)
{
    const std::vector<Control*> controls = root().usableControls();
    auto found = std::find(controls.begin(), controls.end(), &other);
    while (found != controls.end() && !(*found)->isTabStop())
        ++found;
    if (found != controls.end())
        setFocus(*found);
}

void Dialog::stepRadio(Button& from, i32 step)
{
    std::vector<Button*> group = from.group();
    group.erase(std::remove_if(group.begin(), group.end(), [](const Button* button) { return !button->isUsable(); }),
                group.end());
    const i32 count = static_cast<i32>(group.size());
    const i32 self = static_cast<i32>(std::find(group.begin(), group.end(), &from) - group.begin());
    if (count > 1)
        group[static_cast<size_t>((self + step + count) % count)]->click();
}

Button* Dialog::defaultButton() const
{
    if (m_focus && m_focus->kind() == Kind::PushButton && m_focus->isUsable())
        return static_cast<Button*>(m_focus);
    for (Control* control : usableControls())
        if (control->kind() == Kind::PushButton && control->has(kDefault))
            return static_cast<Button*>(control);
    return nullptr;
}

bool Dialog::isDefault(const Button& button) const
{
    return root().defaultButton() == &button;
}

// --- What the player does ----------------------------------------------------------------

void Dialog::pressKey(KeyPress press)
{
    if (m_focus && m_focus->isUsable()
        && (m_focus->tell(Event::Key, static_cast<i32>(press.key), static_cast<i32>(press.modifiers))
            || m_focus->press(press)))
        return;
    const bool onRadio = m_focus && m_focus->kind() == Kind::RadioButton;
    switch (press.key) {
    case Key::Tab:
        if (!(press.modifiers & kControl))
            stepFocus((press.modifiers & kShift) != 0);
        return;
    case Key::Enter:
        if (Button* button = defaultButton()) {
            // An edit hears first that the player is done with it, as it
            // does when the button is clicked.
            Control* before = m_focus;
            button->click();
            // The focus is back where it was if the dialog stays.
            if (m_answer == 0 && before && before->isUsable())
                setFocus(before);
        }
        return;
    case Key::Escape:
        onCancel();
        return;
    case Key::Left:
    case Key::Up:
    case Key::Right:
    case Key::Down:
        if (onRadio)
            stepRadio(static_cast<Button&>(*m_focus), press.key == Key::Left || press.key == Key::Up ? -1 : 1);
        return;
    default:
        if (press.modifiers == kAlt && isCharacter(press.key))
            pressMnemonic(static_cast<i32>(press.key));
        return;
    }
}

// Alt and the underlined letter of a caption: a button is pressed, and a
// label gives the focus to the control behind it. Of several controls with
// the letter the next one from the focus is meant.
bool Dialog::pressMnemonic(i32 character)
{
    std::vector<Control*> controls = usableControls();
    const auto focused = std::find(controls.begin(), controls.end(), m_focus);
    if (focused != controls.end())
        std::rotate(controls.begin(), focused + 1, controls.end());
    for (Control* control : controls) {
        const bool isButton = control->kind() == Kind::PushButton || control->kind() == Kind::CheckBox
                              || control->kind() == Kind::RadioButton;
        const bool isLabel = control->kind() == Kind::Text || control->kind() == Kind::Group;
        if ((!isButton && !isLabel) || mnemonicOf(control->text()) != character)
            continue;
        if (isButton) {
            static_cast<Button*>(control)->click();
        } else {
            focusAfter(*control);
            m_focusFromKeyboard = true;
        }
        return true;
    }
    return false;
}

// --- Handlers ------------------------------------------------------------------------------

void Dialog::on(Event event, i32 id, Handler handler)
{
    m_handlers[{ event, id }] = std::move(handler);
}

bool Dialog::notify(Event event, i32 id, i32 first, i32 second)
{
    const auto handler = m_handlers.find({ event, id });
    return handler != m_handlers.end() && handler->second(first, second);
}

void Dialog::answer(i32 id)
{
    if (id == IDOK)
        onOK();
    else if (id == IDCANCEL)
        onCancel();
}

}
