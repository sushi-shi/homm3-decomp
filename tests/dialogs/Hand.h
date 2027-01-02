// The mouse and the keyboard of a test on SDL's dummy screen. The events are
// SDL's own, as a player's are.
#ifndef HOMM3_TESTS_HAND_H
#define HOMM3_TESTS_HAND_H

#include "Dialogs/WindowPainter.h"

#include <SDL3/SDL.h>

#include <deque>
#include <stdexcept>

// A window that is on no screen: never on that of the person who runs a test.
inline std::unique_ptr<dialogs::WindowPainter> openHiddenWindow(const std::string& title, const dialogs::WindowSize& size,
                                                                const dialogs::Rect& room = {})
{
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    return dialogs::openWindow(utf8::Text::fromBytes(title), size, room);
}

// Sends events before the pictures of a window painter. A step waits until
// the window has followed the one before it.
class Hand : public dialogs::Painter {
public:
    // folder gets the pictures that save() makes, "" for none. patience: the
    // pictures from one step to the next. Dear ImGui follows a click in an open
    // list or a menu only after several.
    explicit Hand(dialogs::WindowPainter& window, std::string folder = "", i32 patience = 8)
        : m_window(window), m_folder(std::move(folder)), m_patience(patience)
    {
        SDL_Window** windows = SDL_GetWindows(nullptr);
        m_id = SDL_GetWindowID(windows[0]);
        SDL_free(windows);
    }

    void then(std::function<void()> step) { m_steps.push_back(std::move(step)); }
    bool isDone() const { return m_steps.empty(); }
    size_t stepsLeft() const { return m_steps.size(); }

    void point(SDL_FPoint at)
    {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = m_id;
        event.motion.x = at.x;
        event.motion.y = at.y;
        SDL_PushEvent(&event);
        m_at = at;
    }

    // clicks: 2 for the second press of a double click, which SDL counts.
    void button(bool down, Uint8 which = SDL_BUTTON_LEFT, Uint8 clicks = 1)
    {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.windowID = m_id;
        event.button.button = which;
        event.button.down = down;
        event.button.clicks = clicks;
        event.button.x = m_at.x;
        event.button.y = m_at.y;
        SDL_PushEvent(&event);
    }

    dialogs::Rect placeOf(const dialogs::Control& control) const { return m_window.placeOf(control); }

    // A click on a point of a control, counted from its middle.
    void click(const dialogs::Control& control, float right = 0, float down = 0)
    {
        const dialogs::Rect place = m_window.placeOf(control);
        const float x = static_cast<float>(place.x) + static_cast<float>(place.width) / 2 + right;
        const float y = static_cast<float>(place.y) + static_cast<float>(place.height) / 2 + down;
        click({ x, y });
    }

    void click(SDL_FPoint at, Uint8 which = SDL_BUTTON_LEFT)
    {
        point(at);
        button(true, which);
        button(false, which);
    }

    // Where the pointer is.
    void doubleClick()
    {
        button(true);
        button(false);
        button(true, SDL_BUTTON_LEFT, 2);
        button(false, SDL_BUTTON_LEFT, 2);
    }

    void wheel(float up)
    {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_WHEEL;
        event.wheel.windowID = m_id;
        event.wheel.y = up;
        SDL_PushEvent(&event);
    }

    void key(SDL_Keycode code, SDL_Keymod modifiers = SDL_KMOD_NONE)
    {
        hold(code, true, modifiers);
        hold(code, false);
    }

    // A key goes down, or up again. A player of a Mac presses Command for Ctrl.
    void hold(SDL_Keycode code, bool down, SDL_Keymod modifiers = SDL_KMOD_NONE)
    {
        if (isMac()) {
            code = code == SDLK_LCTRL ? SDLK_LGUI : code;
            modifiers = modifiers == SDL_KMOD_LCTRL ? SDL_KMOD_LGUI : modifiers;
        }
        SDL_Event event{};
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.windowID = m_id;
        event.key.key = code;
        event.key.scancode = SDL_GetScancodeFromKey(code, nullptr);
        event.key.mod = modifiers;
        event.key.down = down;
        SDL_PushEvent(&event);
    }

    void text(const std::string& utf8)
    {
        SDL_Event event{};
        event.type = SDL_EVENT_TEXT_INPUT;
        event.text.windowID = m_id;
        event.text.text = kept(utf8);
        SDL_PushEvent(&event);
    }

    // The window gets the focus or loses it to another program's.
    void focus(bool has)
    {
        SDL_Event event{};
        event.type = has ? SDL_EVENT_WINDOW_FOCUS_GAINED : SDL_EVENT_WINDOW_FOCUS_LOST;
        event.window.windowID = m_id;
        SDL_PushEvent(&event);
    }

    // A file let go over the window.
    void drop(const std::string& path)
    {
        SDL_Event event{};
        event.type = SDL_EVENT_DROP_FILE;
        event.drop.windowID = m_id;
        event.drop.data = kept(path);
        SDL_PushEvent(&event);
    }

    // Of the last picture, if there is a folder for them.
    void save(const char* name, const dialogs::Dialog* dialog = nullptr)
    {
        if (!m_folder.empty() && !m_window.savePicture(utf8::Text::fromBytes(m_folder + "/" + name + ".png"), dialog))
            throw std::runtime_error("no picture of " + std::string(name) + " in " + m_folder);
    }

    std::vector<dialogs::Action> paint(dialogs::Desktop& desktop, bool wait) override
    {
        // A picture amid a piece of work takes no step.
        if (wait && ++m_pictures % m_patience == 0) {
            if (m_steps.empty())
                throw std::logic_error("the steps are over, and a dialog still waits");
            const std::function<void()> step = std::move(m_steps.front());
            m_steps.pop_front();
            step();
        }
        return m_window.paint(desktop, false);
    }

    i32 textWidth(const utf8::Text& text) override { return m_window.textWidth(text); }
    bool showFileDialog(const dialogs::FileQuestion& question, std::function<void(const dialogs::FileAnswer&)> answer) override
    {
        return m_window.showFileDialog(question, std::move(answer));
    }
    void setClipboard(const utf8::Text& text) override { m_window.setClipboard(text); }
    const utf8::Text& clipboard() override { return m_window.clipboard(); }

private:
    static bool isMac() { return std::string(SDL_GetPlatform()) == "macOS"; }

    // An event has no copy of its text.
    const char* kept(const std::string& text)
    {
        m_texts.push_back(text);
        return m_texts.back().c_str();
    }

    dialogs::WindowPainter& m_window;
    std::string m_folder;
    i32 m_patience;
    SDL_WindowID m_id;
    SDL_FPoint m_at{};
    std::deque<std::function<void()>> m_steps;
    std::deque<std::string> m_texts;
    i32 m_pictures = 0;
};

#endif
