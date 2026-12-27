// A main window with an area that the program draws itself, and the question
// for a file.
#include "Dialogs/Canvas.h"
#include "Dialogs/FileDialog.h"
#include "Dialogs/MainWindow.h"
#include "Dialogs/WindowPainter.h"
#include "Editor/Resources.h"
#include "Editor/resource.h"
#include "check.h"
#include "hand.h"

#include <filesystem>
#include <fstream>

using namespace dialogs;

namespace {

// Writes down what it hears. It is red with a blue corner, and has a picture
// of green pixels.
class Area : public Canvas {
public:
    Area() : Canvas(kFrame | kScrollsAcross | kScrollsDown)
    {
        setScrollBar(Axis::Down, { 100, 10, 0 });
        setScrollBar(Axis::Across, { 10, 10, 0 });
    }

    void onPaint(Drawing& drawing) override
    {
        const u16 green[] = { 0x03e0, 0x03e0, 0x03e0, 0x03e0 };
        drawing.fill({ 0, 0, client().width, client().height }, 0xff0000ff);
        // Cut off at the corner.
        drawing.fill({ -20, -20, 30, 30 }, 0xffff0000);
        drawing.picture({ 40, 40 }, green, 2, 2, 2, 1);
        drawing.text({ 60, 60, 100, 20 }, "words", 0xffffffff);
        drawing.text({ 60, 90, 20, 100 }, "words", 0xffffffff, Drawing::Turn::Up);
    }

    std::string take() { return std::exchange(m_heard, ""); }

protected:
    void onPointerMoved(Point at) override { hear("at " + std::to_string(at.x) + "," + std::to_string(at.y)); }
    void onPointerLeft() override { hear("left"); }
    void onButtonDown(MouseButton button, u32 modifiers) override
    {
        hear("down " + std::to_string(static_cast<i32>(button)) + (modifiers & kControl ? " with Ctrl" : ""));
        capture();
    }
    void onButtonUp(MouseButton button) override
    {
        hear("up " + std::to_string(static_cast<i32>(button)));
        releaseCapture();
    }
    void onDoubleClick() override { hear("twice"); }
    void onWheel(i32 notches, u32) override { hear("wheel " + std::to_string(notches)); }
    void onScroll(Axis axis, ScrollStep step, i32 position) override
    {
        hear("scroll " + std::to_string(static_cast<i32>(axis)) + " " + std::to_string(static_cast<i32>(step))
             + (step == ScrollStep::To ? " " + std::to_string(position) : ""));
        if (step == ScrollStep::To)
            setScrollBar(axis, { 100, 10, position });
    }
    void onCaptureLost() override { hear("free"); }
    void onKey(KeyPress press) override { hear(press.key == Key::Escape ? "Escape" : "a key"); }

private:
    void hear(const std::string& what) { m_heard += (m_heard.empty() ? "" : "; ") + what; }

    std::string m_heard;
};

class Middle : public Dialog {
public:
    Middle() : Dialog(kEmptyPanel), m_area(static_cast<Area&>(adopt(std::make_unique<Area>()))) { show(); }

    Area& m_area;

protected:
    void onSize() override { m_area.setRect({ 10, 10, rect().width - 20, rect().height - 20 }); }
};

class Window : public MainWindow {
public:
    Window() : MainWindow("Areas", IDR_MAINFRAME, IDR_MAINFRAME)
    {
        onCommand(ID_FILE_SAVE, [this] { ++m_saved; });
        setContents(m_middle);
    }

    i32 onIdle() override
    {
        ++m_idle;
        return Desktop::kLongestPause;
    }

    Middle m_middle;
    i32 m_saved = 0;
    i32 m_idle = 0;
};

}

void checkCanvas(WindowPainter& window, const std::string& folder)
{
    Hand hand(window, folder);
    Desktop desktop(hand, kMapEditorResources);
    Window editor;
    Area& area = editor.m_middle.m_area;
    const auto corner = [&] {
        const Rect place = window.placeOf(area);
        return SDL_FPoint{ static_cast<float>(place.x + area.client().x), static_cast<float>(place.y + area.client().y) };
    };
    const auto point = [&](float x, float y) { hand.point({ corner().x + x, corner().y + y }); };
    const auto hears = [&](const std::string& expected, const std::string& what) {
        const std::string heard = area.take();
        check(heard == expected, what + ": \"" + heard + "\", not \"" + expected + "\"");
    };
    hand.then([&] {
        area.take();
        point(30, 40);
    });
    hand.then([&] {
        const Rect inside = area.client();
        check(inside.x == 1 && inside.width < area.rect().width - 10 && inside.height < area.rect().height - 10,
              "the scroll bars and the frame take their room");
        hears("at 30,40", "the pointer comes");
        hand.save("canvas");
        hand.wheel(-2);
    });
    hand.then([&] {
        hears("wheel -2", "the wheel turns");
        hand.button(true);
        hand.button(false);
        hand.button(true);
        hand.button(false);
    });
    hand.then([] {});
    hand.then([&] {
        hears("down 0; up 0; free; twice; up 0", "a double click");
        hand.hold(SDLK_LCTRL, true, SDL_KMOD_LCTRL);
        hand.button(true, SDL_BUTTON_RIGHT);
    });
    // The pointer goes over the menu, and the window's shortcuts rest.
    hand.then([&] {
        check(area.hasCapture() && desktop.captured() == &area, "a canvas can have the pointer to itself");
        hand.hold(SDLK_LCTRL, false);
        hand.point({ corner().x - 5, corner().y - 25 });
        hand.key(SDLK_ESCAPE);
        hand.key(SDLK_S, SDL_KMOD_LCTRL);
    });
    hand.then([&] {
        const std::string heard = area.take();
        check(heard.find("down 1 with Ctrl") == 0 && heard.find("at -5,-25") != std::string::npos
                  && heard.find("Escape") != std::string::npos,
              "and hears of it everywhere: " + heard);
        check(editor.m_saved == 0, "a key goes to it alone");
        hand.button(false, SDL_BUTTON_RIGHT);
    });
    hand.then([&] {
        const std::string heard = area.take();
        check(heard.find("up 1; free") != std::string::npos && !desktop.captured(), "until the button is up: " + heard);
        hand.key(SDLK_S, SDL_KMOD_LCTRL);
    });
    // The scroll bar at the right, 16 pixels wide, with an arrow at each end.
    hand.then([&] {
        checkEqual(editor.m_saved, 1, "then the shortcuts work again");
        area.take();
        point(static_cast<float>(area.client().width) + 8, static_cast<float>(area.client().height) - 8);
        hand.button(true);
        hand.button(false);
    });
    hand.then([&] {
        const std::string heard = area.take();
        check(heard.find("scroll 1 1") != std::string::npos && heard.find("down") == std::string::npos,
              "the lower arrow scrolls a line: " + heard);
        // The bar at the lower edge has all of its range in sight.
        point(static_cast<float>(area.client().width) - 8, static_cast<float>(area.client().height) + 8);
        hand.button(true);
        hand.button(false);
    });
    hand.then([&] {
        check(area.take().find("scroll") == std::string::npos, "a bar with nothing to scroll does nothing");
        point(static_cast<float>(area.client().width) + 8, 20);
        hand.button(true);
    });
    hand.then([&] { point(static_cast<float>(area.client().width) + 8, 5000); });
    hand.then([&] {
        hand.button(false);
        checkEqual(area.scrollBar(Axis::Down).position, 90, "the thumb goes to the end");
        check(editor.m_idle > 10, "the program can work between the pictures");
        editor.close();
    });
    editor.run();
    check(hand.isDone(), "after every step");
}

// SDL's dummy screen has no dialogs, so the library asks for the path.
void checkFileQuestions(WindowPainter& window, const std::string& folder)
{
    namespace fs = std::filesystem;
    const fs::path files = fs::temp_directory_path() / ("homm3-files-" + std::to_string(SDL_GetTicksNS()));
    fs::create_directories(files);
    std::ofstream(files / "old.h3m") << "old";
    Hand hand(window, folder);
    const Desktop desktop(hand, kMapEditorResources);
    FileQuestion question = { FileQuestion::Purpose::Save, "Save As", { "Maps", "h3m" }, (files / "old").string() };
    const auto answer = [&](i32 button) {
        hand.then([&desktop, button] { desktop.front()->control(button).focus(); });
        hand.then([&hand] { hand.key(SDLK_SPACE); });
    };
    answer(IDOK);
    answer(IDNO);
    check(!askForFile(question), "an old file is not replaced without a Yes");
    answer(IDOK);
    answer(IDYES);
    check(askForFile(question) == (files / "old.h3m").string(), "and is with one, under its extension");
    question.start = (files / "new.map").string();
    answer(IDOK);
    check(askForFile(question) == question.start, "a new file is not asked about, and keeps its extension");
    answer(IDCANCEL);
    check(!askForFile(question), "Cancel is no file");
    question.purpose = FileQuestion::Purpose::Open;
    question.start = (files / "none").string();
    answer(IDOK);
    check(askForFile(question) == question.start, "a file to open is as the player has it");
    check(hand.isDone(), "after every step");
    fs::remove_all(files);
}
