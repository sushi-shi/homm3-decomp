// The tests of the map editor's program (docs/editors.md): the real windows
// with the real painter on SDL's dummy screen, driven by SDL's events.
//
//     homm3_editor_map_window basics
//     homm3_editor_map_window pictures | session | tools | objects | dialogs
//     homm3_editor_map_window look FOLDER     pictures for a person to look at
//
// All but basics need the installed game.
#ifndef HOMM3_TESTS_EDITOR_MAP_WINDOW_TEST_H
#define HOMM3_TESTS_EDITOR_MAP_WINDOW_TEST_H

#include "../dialogs/hand.h"
#include "map_test.h"

#include "Dialogs/Desktop.h"
#include "Editor/MapEditor.h"
#include "Editor/MapEditWnd.h"

namespace map_window {

using map_test::check;
using map_test::checkSame;
using map_test::fail;

// The editor with a map, and a player at it.
class Session {
public:
    Session(dialogs::WindowPainter& window, const std::string& pathName, const std::string& folder = "");

    // What the player does next, once the window has followed the step before.
    Session& then(std::function<void()> step);
    // A step for the dialog that is open.
    Session& answer(std::function<void(dialogs::Dialog& dialog)> step);
    // A command, as the menu gives it. It must be there and enabled.
    Session& command(i32 id);
    // Plays the steps and closes the window without saving.
    void play();

    // The pointer over a cell of the map in sight: its middle, or as many
    // pixels right of and below it.
    void point(i32 x, i32 y, i32 right = 0, i32 down = 0);
    void press(i32 x, i32 y);
    void release();
    // A press in one cell and a release in another, over some cells between.
    Session& drag(std::vector<TCell> cells);

    TMapDoc& doc() { return m_app.getDocument(); }
    const TGameMap& map() { return *doc().getPMap(); }
    std::string bytes() { return map_test::unpackedBytes(map()); }
    TMapView& view() { return *m_app.getMainFrame().getPView(); }
    TMapEditWnd& edit() { return view().getMapFrameWnd().getEditWnd(); }
    dialogs::Hand& hand() { return m_hand; }
    dialogs::Desktop& desktop() { return m_desktop; }
    TMapEditorApp& app() { return m_app; }
    // The top left cell in sight.
    TCell corner();

private:
    dialogs::WindowPainter& m_window;
    dialogs::Hand m_hand;
    dialogs::Desktop m_desktop;
    TMapEditorApp m_app;
};

void basics(dialogs::WindowPainter& window);
void pictures(dialogs::WindowPainter& window);
void session(dialogs::WindowPainter& window);
void tools(dialogs::WindowPainter& window);
void objects(dialogs::WindowPainter& window);
void dialogBoxes(dialogs::WindowPainter& window);
void look(dialogs::WindowPainter& window, const std::string& folder);

}

#endif
