// The mouse and the keyboard of a test on SDL's dummy screen. The events are
// SDL's own, as a player's are.
#ifndef HOMM3_TESTS_HAND_H
#define HOMM3_TESTS_HAND_H

#include "Dialogs/WindowPainter.h"
#include "check.h"

#include <SDL3/SDL.h>

#include <deque>

// Sends events before the pictures of a window painter. A step waits until
// the window has followed the one before it.
class Hand : public dialogs::Painter {
public:
    // folder gets the pictures that save() makes, "" for none.
    Hand(dialogs::WindowPainter& window, std::string folder) : m_window(window), m_folder(std::move(folder))
    {
        SDL_Window** windows = SDL_GetWindows(nullptr);
        m_id = SDL_GetWindowID(windows[0]);
        SDL_free(windows);
    }

    void then(std::function<void()> step) { m_steps.push_back(std::move(step)); }
    bool isDone() const { return m_steps.empty(); }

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

    // A click on a pixel of the main window's view.
    void click(const dialogs::View& view, i32 x, i32 y, Uint8 which = SDL_BUTTON_LEFT) { click(pixelOf(view, x, y), which); }
    SDL_FPoint pixelOf(const dialogs::View& view, i32 x, i32 y) const
    {
        const dialogs::Rect place = m_window.placeOf(view);
        return { static_cast<float>(place.x + x), static_cast<float>(place.y + y) };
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
        for (const bool down : { true, false }) {
            SDL_Event event{};
            event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            event.key.windowID = m_id;
            event.key.key = code;
            event.key.scancode = SDL_GetScancodeFromKey(code, nullptr);
            event.key.mod = down ? modifiers : SDL_KMOD_NONE;
            event.key.down = down;
            SDL_PushEvent(&event);
        }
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
    void save(const char* name, const dialogs::Dialog* dialog = nullptr)
    {
        if (!m_folder.empty())
            check(m_window.savePicture(m_folder + "/" + name + ".png", dialog), std::string("the picture of ") + name);
    }

    std::vector<dialogs::Action> paint(dialogs::Desktop& desktop, bool wait) override
    {
        if (wait && ++m_pictures % 8 == 0) {
            if (m_steps.empty())
                throw std::logic_error("the steps are over, and a dialog still waits");
            const std::function<void()> step = std::move(m_steps.front());
            m_steps.pop_front();
            step();
        }
        return m_window.paint(desktop, false);
    }

    i32 textWidth(const std::string& text) override { return m_window.textWidth(text); }

private:
    dialogs::WindowPainter& m_window;
    std::string m_folder;
    SDL_WindowID m_id;
    SDL_FPoint m_at{};
    std::deque<std::function<void()>> m_steps;
    i32 m_pictures = 0;
};

#endif
