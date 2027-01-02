// Draws the controls of a dialog and notes what the player does with them.
#ifndef HOMM3_DIALOGS_CONTROLPAINTER_H
#define HOMM3_DIALOGS_CONTROLPAINTER_H

#include "Platform/Utf8.h"

#include "Canvas.h"
#include "Dialogs/Desktop.h"
#include "Dialogs/MainWindow.h"

#include <SDL3/SDL_render.h>

#include <map>

namespace dialogs::paint {

class ControlPainter {
public:
    explicit ControlPainter(SDL_Renderer* renderer) : m_renderer(renderer) {}
    ~ControlPainter();
    ControlPainter(const ControlPainter&) = delete;
    ControlPainter& operator=(const ControlPainter&) = delete;

    // The controls of a window whose inner corner is at origin. front: it
    // gets the keys.
    void paint(Dialog& window, ImVec2 origin, bool front);
    // Those of the main window's contents.
    void paintContents(Dialog& panel, ImVec2 origin);
    // The buttons of a toolbar from a point on, in rows of a width; returns
    // the height they take.
    float paintToolbar(Toolbar& toolbar, ImVec2 origin, float width);
    // What the player did since the last call.
    std::vector<Action> takeActions();
    void act(Dialog* window, std::function<void()> run) { m_actions.push_back({ window, std::move(run) }); }
    // Whether the list of a combo is open, which takes some of the keys.
    bool isListOpen() const { return m_listOpen; }
    // The command of the toolbar button under the pointer, or 0.
    i32 pointed() const { return m_pointed; }
    // The cursor of the canvas under the pointer, or nullptr.
    const Cursor* cursor() const { return m_cursor; }
    // The main window is painted first, then the dialogs.
    void beginFrame();

private:
    // What Dear ImGui needs to remember of a control from picture to picture.
    // It is forgotten when a picture is without the control.
    struct Memory {
        bool isUsed = false;
        // The text that the edit's buffer came from, and the buffer.
        utf8::Text bytes;
        std::string typed;
        bool isTyping = false;
        bool hadFocus = false;
        // The focus came with a key, which selects the whole text.
        bool selects = false;
        // The last wish to scroll that was followed.
        u32 scrolls = 0;
        // Whether the list of a combo was open, and the item it scrolled to.
        bool wasOpen = false;
        i32 scrolledTo = -1;
        SDL_Texture* texture = nullptr;
        u32 version = 0;
        // Of a canvas: where the pointer was, and the place in the thumb of
        // the scroll bar that the pointer holds.
        Point pointer;
        bool isOver = false;
        float grip = 0;
    };

    // How the pointer is on an area.
    struct Touch {
        bool hovered = false;
        bool held = false;    // the button went down on it and is still down
        bool pressed = false; // the button has just gone down on it
        bool clicked = false; // and up again
        bool twice = false;
    };

    Memory& remember(const Control& control);
    void paintPanel(Dialog& panel, ImVec2 origin);
    void paintControl(Control& control, ImVec2 origin);
    Touch touch(const char* name, const Area& area, bool usable);
    // The same, which also gives the control the focus.
    Touch touch(Control& control, const Area& area);
    void showFocus(const Control& control, const Area& area);

    void paintButton(Button& button, const Area& area);
    void paintBox(const Area& area, i32 state, bool usable, bool hovered);
    void paintText(Text& text, const Area& area);
    void paintPicture(Picture& picture, const Area& area);
    void paintGroup(const Control& group, const Area& area);
    void paintSymbol(const Control& symbol, const Area& area);
    // The text itself, of an edit or of a combo with an edit.
    void paintTyped(Control& control, const Area& area, i32 limit, bool digits, std::function<void(utf8::Text)> type);
    void paintEdit(Edit& edit, const Area& area);
    void paintSpin(Spin& spin, const Area& area);
    void paintCombo(Combo& combo, const Area& area);
    void paintList(List& list, const Area& area);
    void paintTree(Tree& tree, const Area& area);
    void paintTabs(TabStrip& tabs, const Area& area);
    void paintTable(Table& table, const Area& area);
    void paintSlider(Gauge& gauge, const Area& area);
    void paintProgress(const Gauge& gauge, const Area& area);
    void paintCanvas(Canvas& canvas, const Area& area);
    void watchPointer(Canvas& canvas, const Area& client);
    void paintScrollBar(Canvas& canvas, Axis axis, const Area& bar);
    // A list's frame and a scrolling window in it; false if out of sight.
    bool beginRows(const Control& control, const Area& area, ImVec2 content);
    void endRows();
    ImTextureRef texture(const Control& control, const Image& image, u32 version);
    // The same for the pixels that a canvas draws.
    SDL_Texture* texture(const Control& control, const u16* pixels, i32 width, i32 height, i32 pitch, u32 version);
    friend class CanvasDrawing;

    SDL_Renderer* m_renderer;
    std::map<u32, Memory> m_memory;
    std::vector<Action> m_actions;
    Dialog* m_window = nullptr;
    bool m_front = false;
    bool m_listOpen = false;
    i32 m_pointed = 0;
    const Cursor* m_cursor = nullptr;
};

}

#endif
