// A player at a window painter on SDL's dummy screen. The events are SDL's own,
// as a player's are.
#ifndef HOMM3_TESTS_DIALOGS_HAND_H
#define HOMM3_TESTS_DIALOGS_HAND_H

#include "Dialogs/WindowPainter.h"

#include <SDL3/SDL.h>

#include <deque>
#include <stdexcept>

namespace dialogs {

// Sends events before the pictures of a window painter. A step waits until
// the window has followed the one before it.
class Hand : public Painter {
public:
    // folder: where save() puts its pictures, or empty. patience: the pictures
    // from one step to the next. Dear ImGui follows a click in an open list or
    // a menu only after several.
    explicit Hand(WindowPainter& window, const std::string& folder = "", i32 patience = 8)
        : m_window(window), m_folder(folder), m_patience(patience)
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

    void button(bool down, Uint8 which = SDL_BUTTON_LEFT)
    {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.windowID = m_id;
        event.button.button = which;
        event.button.down = down;
        event.button.x = m_at.x;
        event.button.y = m_at.y;
        SDL_PushEvent(&event);
    }

    void wheel(float notches)
    {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_WHEEL;
        event.wheel.windowID = m_id;
        event.wheel.y = notches;
        SDL_PushEvent(&event);
    }

    // A click on a point of a control, counted from its middle.
    void click(const Control& control, float right = 0, float down = 0)
    {
        const Rect place = m_window.placeOf(control);
        SDL_FPoint at{ static_cast<float>(place.x + place.width / 2), static_cast<float>(place.y + place.height / 2) };
        at.x += right;
        at.y += down;
        click(at);
    }

    void click(SDL_FPoint at)
    {
        point(at);
        button(true);
        button(false);
    }

    void key(SDL_Keycode code, SDL_Keymod modifiers = SDL_KMOD_NONE)
    {
        hold(code, true, modifiers);
        hold(code, false);
    }

    // A key goes down, or up again.
    void hold(SDL_Keycode code, bool down, SDL_Keymod modifiers = SDL_KMOD_NONE)
    {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.windowID = m_id;
        event.key.key = code;
        event.key.scancode = SDL_GetScancodeFromKey(code, nullptr);
        event.key.mod = modifiers;
        event.key.down = down;
        SDL_PushEvent(&event);
    }

    void text(const char* utf8)
    {
        SDL_Event event{};
        event.type = SDL_EVENT_TEXT_INPUT;
        event.text.windowID = m_id;
        event.text.text = utf8;
        SDL_PushEvent(&event);
    }

    // Of the last picture, if there is a folder for them.
    void save(const char* name)
    {
        if (!m_folder.empty() && !m_window.savePicture(m_folder + "/" + name + ".png"))
            throw std::runtime_error("no picture of " + std::string(name) + " in " + m_folder);
    }

    std::vector<Action> paint(Desktop& desktop, bool wait) override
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

    i32 textWidth(const std::string& text) override { return m_window.textWidth(text); }
    bool showFileDialog(const FileQuestion& question, std::function<void(const FileAnswer&)> answer) override
    {
        return m_window.showFileDialog(question, std::move(answer));
    }
    void setClipboard(const std::string& text) override { m_window.setClipboard(text); }
    const std::string& clipboard() override { return m_window.clipboard(); }

private:
    WindowPainter& m_window;
    std::string m_folder;
    i32 m_patience;
    SDL_WindowID m_id;
    SDL_FPoint m_at{};
    std::deque<std::function<void()>> m_steps;
    i32 m_pictures = 0;
};

}

#endif
