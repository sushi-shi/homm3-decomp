// The window of the dialogs over SDL3: its pictures, the keys, the dialogs'
// frames and the main window with its menus.
#include "Dialogs/WindowPainter.h"

#include "Canvas.h"
#include "ControlPainter.h"
#include "Dialogs/FileDialog.h"
#include "Dialogs/Layout.h"
#include "Font.h"
#include "Browser.h"
#include "Platform/CodePages.h"

#include <SDL3/SDL.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <filesystem>
#include <mutex>
#include <optional>
#include <stdexcept>

namespace dialogs {
namespace {

using namespace paint;

enum { kTitleHeight = 28 };

// The line around a dialog, which has no scale.
enum { kFrame = 1 };

i32 titleHeight(const Control& window)
{
    return window.has(kNoTitle) ? 0 : kTitleHeight;
}

// The keys that work the same in every control and window. Letters, digits
// and function keys follow below the table.
const struct {
    ImGuiKey from;
    Key to;
} kKeys[] = {
    { ImGuiKey_Backspace, Key::Backspace }, { ImGuiKey_Tab, Key::Tab },
    { ImGuiKey_Enter, Key::Enter },         { ImGuiKey_KeypadEnter, Key::Enter },
    { ImGuiKey_Escape, Key::Escape },       { ImGuiKey_Space, Key::Space },
    { ImGuiKey_PageUp, Key::PageUp },       { ImGuiKey_PageDown, Key::PageDown },
    { ImGuiKey_End, Key::End },             { ImGuiKey_Home, Key::Home },
    { ImGuiKey_LeftArrow, Key::Left },      { ImGuiKey_UpArrow, Key::Up },
    { ImGuiKey_RightArrow, Key::Right },    { ImGuiKey_DownArrow, Key::Down },
    { ImGuiKey_Insert, Key::Insert },       { ImGuiKey_Delete, Key::Delete },
};

std::runtime_error failure(const char* what)
{
    return std::runtime_error(std::string(what) + ": " + SDL_GetError());
}

ImVec4 colorOf(ImU32 value)
{
    return ImGui::ColorConvertU32ToFloat4(value);
}

class ImGuiPainter final : public WindowPainter {
public:
    ImGuiPainter(const std::string& title, const WindowSize& size, const Rect& room)
    {
        // As near to each other as the clicks of a double click are on Windows.
        SDL_SetHint(SDL_HINT_MOUSE_DOUBLE_CLICK_RADIUS, "4");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
            throw failure("no video");
        const float density = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
        g_scale = density > 0 ? density : 1;
        m_window = SDL_CreateWindow(title.c_str(), toSystem(size.width), toSystem(size.height),
                                    SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
        m_renderer = m_window ? SDL_CreateRenderer(m_window, nullptr) : nullptr;
        if (!m_renderer)
            throw failure("no window");
        m_browser = Browser::around();
        showWindow(size, room);
        // A picture that nobody sees need not wait for a screen.
        if (isOnScreen())
            SDL_SetRenderVSync(m_renderer, 1);
        ImGui::CreateContext();
        setUp();
        ImGui_ImplSDL3_InitForSDLRenderer(m_window, m_renderer);
        ImGui_ImplSDLRenderer3_Init(m_renderer);
        m_controls = std::make_unique<ControlPainter>(m_renderer);
        // The font answers questions about widths after the first picture.
        beginPicture();
        ImGui::EndFrame();
    }

    ~ImGuiPainter() override
    {
        showCursor(nullptr);
        for (const auto& [cursor, made] : m_cursors)
            SDL_DestroyCursor(made);
        m_controls.reset();
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        SDL_DestroyRenderer(m_renderer);
        SDL_DestroyWindow(m_window);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }

    WindowSize size() const override
    {
        return { m_size.width, m_size.height, (SDL_GetWindowFlags(m_window) & SDL_WINDOW_MAXIMIZED) != 0, m_size.place };
    }

    void setIcon(const std::vector<Image>& sizes) override
    {
        SDL_Surface* icon = nullptr;
        for (const Image& image : sizes) {
            SDL_Surface* surface = SDL_CreateSurface(image.width, image.height, SDL_PIXELFORMAT_ABGR8888);
            for (i32 y = 0; y < image.height; ++y)
                std::copy_n(image.pixels.data() + y * image.width, image.width,
                            reinterpret_cast<u32*>(static_cast<u8*>(surface->pixels) + y * surface->pitch));
            if (!icon) {
                icon = surface;
            } else {
                SDL_AddSurfaceAlternateImage(icon, surface);
                SDL_DestroySurface(surface);
            }
        }
        if (icon)
            SDL_SetWindowIcon(m_window, icon);
        SDL_DestroySurface(icon);
    }

    std::vector<Action> paint(Desktop& desktop, bool wait) override
    {
        if (m_browser)
            m_browser->show(desktop.mainWindow());
        takeEvents(desktop, wait);
        // In an open menu the arrow keys and Enter are Dear ImGui's.
        if (m_menuOpen || desktop.contextMenu())
            ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        else
            ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
        beginPicture();
        countClicks();
        m_controls->beginFrame();
        m_places.clear();
        m_hasMainWindow = desktop.mainWindow() != nullptr;
        if (m_hasMainWindow)
            paintMainWindow(desktop, *desktop.mainWindow());
        for (size_t place = 0; place < desktop.dialogs().size(); ++place)
            if (desktop.dialogs()[place]->isVisible())
                paintDialog(desktop, *desktop.dialogs()[place], static_cast<i32>(place));
        paintContextMenu(desktop);
        m_lastFront = desktop.front() ? desktop.front()->serial() : 0;
        if (!desktop.contextMenu() && !m_menuOpen)
            takeKeys(desktop);
        ImGui::Render();
        show();
        SDL_RenderPresent(m_renderer);
        showCursor(m_controls->cursor());
        takeFileAnswer(desktop);
        return m_controls->takeActions();
    }

    i32 textWidth(const std::string& text) override
    {
        return static_cast<i32>(std::ceil(widthOf(toUtf8(text)) / g_scale));
    }

    void setClipboard(const std::string& text) override
    {
        m_clipboard = text;
        m_clipboardPage = Desktop::current().codePage();
        SDL_SetClipboardText(toUtf8(text).c_str());
    }

    // The system is asked only after it has told of a change, as other programs
    // may take their time to answer, or if the texts have another code page now.
    const std::string& clipboard() override
    {
        const i32 codePage = Desktop::current().codePage();
        if (m_isClipboardOld || m_clipboardPage != codePage) {
            m_isClipboardOld = false;
            m_clipboardPage = codePage;
            char* text = SDL_GetClipboardText();
            m_clipboard = fromUtf8(text);
            SDL_free(text);
        }
        return m_clipboard;
    }

    bool showFileDialog(const FileQuestion& question, std::function<void(const FileAnswer&)> answer) override
    {
        if (!isOnScreen())
            return false;
        auto asked = std::make_shared<AskedFile>();
        for (const FileFilter& filter : question.filters) {
            asked->words.push_back(toUtf8(filter.text));
            asked->words.push_back(filter.extension.empty() ? "*" : filter.extension);
        }
        for (size_t place = 0; place < asked->words.size(); place += 2)
            asked->filters.push_back({ asked->words[place].c_str(), asked->words[place + 1].c_str() });
        const std::string title = toUtf8(question.title);
        // Without a name the path ends with a separator: SDL takes the last
        // part for the name of the file. Windows wants its own separators.
        const std::string start = (std::filesystem::u8path(question.folder) / std::filesystem::u8path(question.name))
                                      .make_preferred().u8string();
        m_askedFile = asked;
        m_onFile = std::move(answer);
        const SDL_PropertiesID properties = SDL_CreateProperties();
        SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, asked->filters.data());
        SDL_SetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, static_cast<Sint64>(asked->filters.size()));
        SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, m_window);
        SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING, start.c_str());
        SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING, title.c_str());
        SDL_ShowFileDialogWithProperties(question.purpose == FileQuestion::Purpose::Open ? SDL_FILEDIALOG_OPENFILE
                                                                                         : SDL_FILEDIALOG_SAVEFILE,
                                         onFile, new std::shared_ptr<AskedFile>(asked), properties);
        SDL_DestroyProperties(properties);
        return true;
    }

    bool isInPage() const override { return m_browser != nullptr; }
    void askComputer(const std::string& extension) override { m_browser->askForFile(extension); }
    void sendToComputer(const std::string& path) override { m_browser->download(path); }

    bool savePicture(const std::string& path, const Dialog* dialog) override
    {
        // The picture is drawn again: what was shown is not to be read.
        show();
        SDL_Rect part{ 0, 0, 0, 0 };
        if (dialog) {
            const Area& place = m_places.at(dialog->serial()).whole;
            const float density = SDL_GetWindowPixelDensity(m_window);
            part = { static_cast<int>(place.from.x * density), static_cast<int>(place.from.y * density),
                     static_cast<int>(place.width() * density), static_cast<int>(place.height() * density) };
        }
        SDL_Surface* picture = SDL_RenderReadPixels(m_renderer, dialog ? &part : nullptr);
        const bool saved = picture && SDL_SavePNG(picture, path.c_str());
        SDL_DestroySurface(picture);
        return saved;
    }

    Rect placeOf(const Control& control) const override
    {
        // From the control outwards to its window's inner corner.
        ImVec2 corner(0, 0);
        const Control* outer = &control;
        for (; outer->parent(); outer = outer->parent()) {
            corner.x += scaled(outer->rect().x);
            corner.y += scaled(outer->rect().y);
        }
        const Area& window = m_places.at(outer->serial()).inside;
        return { static_cast<i32>(window.from.x + corner.x), static_cast<i32>(window.from.y + corner.y),
                 static_cast<i32>(scaled(control.rect().width)), static_cast<i32>(scaled(control.rect().height)) };
    }

private:
    void setUp()
    {
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.ConfigWindowsMoveFromTitleBarOnly = true;
        ImFontConfig font;
        font.FontDataOwnedByAtlas = false;
        // Dear ImGui only reads the font.
        io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(kFont), kFontSize, kFontHeight, &font);

        ImGuiStyle& style = ImGui::GetStyle();
        style = ImGuiStyle();
        ImGui::StyleColorsLight(&style);
        // Of menus and tips; the dialogs and the main window have none.
        style.WindowPadding = { 8, 6 };
        style.WindowRounding = 6;
        style.WindowTitleAlign = { 0.5f, 0.5f };
        style.WindowBorderSize = 1;
        style.PopupRounding = 3;
        style.FrameRounding = 2;
        style.FrameBorderSize = 1;
        style.ItemSpacing = { 8, 4 };
        style.ScrollbarSize = kScrollBar - 2;
        style.ScrollbarRounding = 4;
        style.ScaleAllSizes(g_scale);
        style.FontSizeBase = kFontHeight;
        style.FontScaleMain = g_scale;
        // The painter dims what is disabled itself.
        style.DisabledAlpha = 1;
        const auto set = [&style](ImGuiCol place, ImU32 value) { style.Colors[place] = colorOf(value); };
        set(ImGuiCol_Text, color::Text);
        set(ImGuiCol_TextDisabled, color::TextOff);
        set(ImGuiCol_WindowBg, color::Window);
        set(ImGuiCol_ChildBg, 0);
        set(ImGuiCol_PopupBg, color::Field);
        set(ImGuiCol_Border, color::Border);
        set(ImGuiCol_TitleBg, color::Title);
        set(ImGuiCol_TitleBgActive, color::TitleFront);
        set(ImGuiCol_MenuBarBg, color::Button);
        set(ImGuiCol_Header, color::Row);
        set(ImGuiCol_HeaderHovered, color::Row);
        set(ImGuiCol_HeaderActive, color::ButtonHeld);
        set(ImGuiCol_TextSelectedBg, color::ButtonHeld);
        set(ImGuiCol_InputTextCursor, color::Text);
        set(ImGuiCol_NavCursor, 0);
        set(ImGuiCol_ScrollbarBg, color::Off);
        set(ImGuiCol_ScrollbarGrab, color::Border);
    }

    // --- Pictures ------------------------------------------------------------

    static void beginPicture()
    {
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
    }

    void show()
    {
        const float density = SDL_GetWindowPixelDensity(m_window);
        SDL_SetRenderScale(m_renderer, density, density);
        // The main window fills all of it.
        const ImU32 ground = m_hasMainWindow ? ImU32{ color::Window } : ImU32{ 0xFFA3988E };
        SDL_SetRenderDrawColor(m_renderer, static_cast<Uint8>(ground), static_cast<Uint8>(ground >> 8),
                               static_cast<Uint8>(ground >> 16), 0xFF);
        SDL_RenderClear(m_renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), m_renderer);
    }

    static int toSystem(i32 length) { return static_cast<int>(scaled(length)); }

    void showWindow(const WindowSize& wanted, const Rect& room)
    {
        if (m_browser) {
            // SDL has made it as large as the page.
            SDL_ShowWindow(m_window);
            takeSize();
            return;
        }
        fit(wanted, room);
        if (wanted.maximized)
            SDL_MaximizeWindow(m_window);
        SDL_ShowWindow(m_window);
        // X11 tells the frame only of a window that is shown.
        if (isOnScreen() && !wanted.maximized) {
            SDL_SyncWindow(m_window);
            fit(wanted, room);
        }
    }

    // All of the window is in sight, with the frame that the system draws:
    //
    //     screen +---------------------------+
    //            |  title and frame          |
    //            |   place +---------------+ |
    //            |         | width, height | |
    //            |         +---------------+ |
    //            +---------------------------+
    //
    // The screen is the one that the place is on, or the nearest if that one is
    // gone.
    void fit(const WindowSize& wanted, const Rect& room)
    {
        WindowSize smallest{ room.width + 2 * kFrame, room.height + kTitleHeight + 2 * kFrame };
        m_size = wanted;
        const Point place = wanted.place.value_or(Point{});
        const SDL_Rect whole{ place.x, place.y, toSystem(wanted.width), toSystem(wanted.height) };
        SDL_Rect screen;
        const bool isScreen = isOnScreen()
            && SDL_GetDisplayUsableBounds(wanted.place ? SDL_GetDisplayForRect(&whole) : SDL_GetPrimaryDisplay(), &screen);
        if (isScreen) {
            int top = 0;
            int left = 0;
            int bottom = 0;
            int right = 0;
            SDL_GetWindowBordersSize(m_window, &top, &left, &bottom, &right);
            screen = { screen.x + left, screen.y + top, screen.w - left - right, screen.h - top - bottom };
            const i32 width = static_cast<i32>(static_cast<float>(screen.w) / g_scale);
            const i32 height = static_cast<i32>(static_cast<float>(screen.h) / g_scale);
            smallest = { std::min(smallest.width, width), std::min(smallest.height, height) };
            m_size.width = std::min(m_size.width, width);
            m_size.height = std::min(m_size.height, height);
        }
        m_size.width = std::max(m_size.width, smallest.width);
        m_size.height = std::max(m_size.height, smallest.height);
        SDL_SetWindowMinimumSize(m_window, toSystem(smallest.width), toSystem(smallest.height));
        SDL_SetWindowSize(m_window, toSystem(m_size.width), toSystem(m_size.height));
        if (isScreen) {
            const int roomRight = screen.w - toSystem(m_size.width);
            const int roomBelow = screen.h - toSystem(m_size.height);
            m_size.place = wanted.place ? Point{ std::clamp(place.x, screen.x, screen.x + roomRight),
                                                 std::clamp(place.y, screen.y, screen.y + roomBelow) }
                                        : Point{ screen.x + roomRight / 2, screen.y + roomBelow / 2 };
            SDL_SetWindowPosition(m_window, m_size.place->x, m_size.place->y);
        }
    }

    void takeSize()
    {
        int width = 0;
        int height = 0;
        SDL_GetWindowSize(m_window, &width, &height);
        m_size.width = static_cast<i32>(std::lround(static_cast<float>(width) / g_scale));
        m_size.height = static_cast<i32>(std::lround(static_cast<float>(height) / g_scale));
    }

    // SDL's own drivers show nothing to anybody.
    static bool isOnScreen()
    {
        const std::string driver = SDL_GetCurrentVideoDriver();
        return driver != "dummy" && driver != "offscreen";
    }

    // Dear ImGui needs a few pictures until it has followed an event. After
    // them the window waits for the next, a tenth of a second at most, for
    // the cursor that blinks, or less if the program has work to do.
    void takeEvents(Desktop& desktop, bool wait)
    {
        SDL_Event event;
        bool some = false;
        m_letters.clear();
        if (wait && m_restless == 0 && SDL_WaitEventTimeout(&event, desktop.pause())) {
            take(desktop, event);
            some = true;
        }
        while (SDL_PollEvent(&event)) {
            take(desktop, event);
            some = true;
        }
        const size_t shown = desktop.dialogs().size();
        if (some || shown != m_lastShown)
            m_restless = 4;
        else if (m_restless > 0)
            --m_restless;
        m_lastShown = shown;
    }

    void take(Desktop& desktop, const SDL_Event& event)
    {
        ImGui_ImplSDL3_ProcessEvent(&event);
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            m_controls->act(desktop.front(), [&desktop] { desktop.quit(); });
        const bool maximized = (SDL_GetWindowFlags(m_window) & SDL_WINDOW_MAXIMIZED) != 0;
        if (event.type == SDL_EVENT_WINDOW_RESIZED && !maximized)
            takeSize();
        if (event.type == SDL_EVENT_WINDOW_MOVED && !maximized)
            m_size.place = Point{ event.window.data1, event.window.data2 };
        if (event.type == SDL_EVENT_CLIPBOARD_UPDATE) {
            m_isClipboardOld = true;
            if (m_browser)
                m_browser->copyClipboard();
        }
        if (event.type == SDL_EVENT_DROP_FILE)
            m_controls->act(desktop.front(), [&desktop, path = std::string(event.drop.data)] { desktop.dropFile(path); });
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT)
            m_clicks.push_back(event.button.clicks);
        // Dear ImGui forgets the buttons that are down, and nobody hears of their
        // release. So a canvas loses the pointer, as a window of Windows does.
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            m_clicks.clear();
            m_controls->act(desktop.front(), [&desktop] {
                if (Canvas* canvas = desktop.captured())
                    canvas->releaseCapture();
            });
        }
        // A slow picture sees a key only after Ctrl is up again.
        if (event.type == SDL_EVENT_KEY_DOWN)
            m_keyModifiers = (event.key.mod & SDL_KMOD_SHIFT ? u32{ kShift } : 0)
                | (event.key.mod & controlKeys() ? u32{ kControl } : 0)
                | (event.key.mod & SDL_KMOD_ALT ? u32{ kAlt } : 0);
        // Option on a Mac and AltGr type characters. An accent alone is edited
        // until its letter follows.
        if (event.type == SDL_EVENT_KEY_DOWN)
            m_hasKeyTyped = false;
        if (event.type == SDL_EVENT_TEXT_INPUT || (event.type == SDL_EVENT_TEXT_EDITING && event.edit.text[0] != '\0'))
            m_hasKeyTyped = true;
        // A letter outside an edit. SDL's number of a key is the character it
        // has without Shift.
        if (event.type == SDL_EVENT_KEY_DOWN && !(event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)))
            m_letters.push_back(event.key.key);
    }

    // On a Mac, Command does what Ctrl does elsewhere, as in the edits of Dear
    // ImGui. Ctrl works as well: the system keeps Command+Tab for itself.
    static u32 controlKeys()
    {
        return ImGui::GetIO().ConfigMacOSXBehaviors ? SDL_KMOD_CTRL | SDL_KMOD_GUI : SDL_KMOD_CTRL;
    }

    static std::string shortcutText(std::string text)
    {
        const std::string control = "Ctrl";
        if (ImGui::GetIO().ConfigMacOSXBehaviors && text.compare(0, control.size(), control) == 0)
            text.replace(0, control.size(), "Cmd");
        return text;
    }

    // SDL counts the clicks at a place by the times of its events. Dear ImGui
    // has the times of the pictures, and slow ones would take a double click for
    // two. It gets its clicks one in each picture.
    void countClicks()
    {
        ImGuiIO& io = ImGui::GetIO();
        if (!io.MouseClicked[ImGuiMouseButton_Left] || m_clicks.empty())
            return;
        const bool twice = m_clicks.front() > 0 && m_clicks.front() % 2 == 0;
        m_clicks.pop_front();
        io.MouseDoubleClicked[ImGuiMouseButton_Left] = twice;
        io.MouseClickedCount[ImGuiMouseButton_Left] = twice ? 2 : 1;
        io.MouseClickedLastCount[ImGuiMouseButton_Left] = twice ? 2 : 1;
    }

    // --- Keys ---------------------------------------------------------------------

    // The library decides what a key does; only the typing in an edit is Dear
    // ImGui's, and no key means both.
    void takeKeys(Desktop& desktop)
    {
        const ImGuiIO& io = ImGui::GetIO();
        const u32 modifiers = m_keyModifiers;
        const auto press = [&](Key key) {
            m_controls->act(desktop.front(), [&desktop, key, modifiers] { desktop.pressKey({ key, modifiers }); });
        };
        for (const auto& key : kKeys) {
            const bool closesList = key.to == Key::Enter || key.to == Key::Escape || key.to == Key::Tab;
            if (ImGui::IsKeyPressed(key.from) && !(m_controls->isListOpen() && closesList))
                press(key.to);
        }
        for (i32 number = 0; number < 12; ++number)
            if (ImGui::IsKeyPressed(static_cast<ImGuiKey>(ImGuiKey_F1 + number)))
                press(static_cast<Key>(static_cast<i32>(Key::F1) + number));
        if (modifiers & (kControl | kAlt)) {
            if (m_hasKeyTyped)
                return;
            for (i32 letter = 0; letter < 26; ++letter)
                if (ImGui::IsKeyPressed(static_cast<ImGuiKey>(ImGuiKey_A + letter)))
                    press(static_cast<Key>('A' + letter));
            for (i32 digit = 0; digit < 10; ++digit)
                if (ImGui::IsKeyPressed(static_cast<ImGuiKey>(ImGuiKey_0 + digit)))
                    press(static_cast<Key>('0' + digit));
            return;
        }
        if (io.WantTextInput)
            return;
        for (const u32 letter : m_letters) {
            const i32 byte = platform::byteOfCharacter(desktop.codePage(), letter);
            const Key key = static_cast<Key>(byte ? upperCase(byte, desktop.codePage()) : 0);
            if (isCharacter(key))
                press(key);
        }
    }

    // --- Dialogs ----------------------------------------------------------------------

    void paintDialog(Desktop& desktop, Dialog& dialog, i32 depth)
    {
        const bool front = desktop.front() == &dialog;
        const bool usable = desktop.isUsable(&dialog) && !desktop.contextMenu();
        const i32 title = titleHeight(dialog);
        const ImVec2 screen = ImGui::GetMainViewport()->Size;
        const ImVec2 size(scaled(dialog.rect().width) + 2 * kFrame, scaled(dialog.rect().height + title) + 2 * kFrame);
        // In the middle, each a little lower than the one before it, and all of
        // it in sight if there is room.
        const auto place = [depth](float room, float needed) {
            return std::max(0.0f, std::floor(std::min((room - needed) / 2 + scaled(depth * 16), room - needed)));
        };
        ImGui::SetNextWindowPos({ place(screen.x, size.x), place(screen.y, size.y) }, ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(size);
        if (front && m_lastFront != dialog.serial())
            ImGui::SetNextWindowFocus();
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse
                                 | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar
                                 | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
        if (!usable)
            flags |= ImGuiWindowFlags_NoInputs;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0, 0 });
        ImGui::Begin(("###dialog" + std::to_string(dialog.serial())).c_str(), nullptr, flags);
        ImGui::PopStyleVar();
        const ImVec2 corner = ImGui::GetWindowPos();
        const ImVec2 end(corner.x + size.x, corner.y + size.y);
        const ImVec2 inner(corner.x + kFrame, corner.y + kFrame + scaled(title));
        m_places[dialog.serial()] = { { corner, end }, { inner, end } };
        if (title != 0)
            paintTitle(dialog, { { inner.x, corner.y + kFrame }, { end.x - kFrame, inner.y } }, front);
        ImGui::BeginDisabled(!usable);
        m_controls->paint(dialog, inner, front && usable);
        ImGui::EndDisabled();
        ImGui::End();
    }

    //     |            title            [x]|
    void paintTitle(Dialog& dialog, const Area& bar, bool front)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(bar.from, bar.to, front ? ImU32{ color::TitleFront } : ImU32{ color::Title },
                                                  scaled(5), ImDrawFlags_RoundTop);
        const bool closes = !dialog.has(kNoClose);
        const float side = bar.height();
        drawLine({ { bar.from.x + side, bar.from.y }, { bar.to.x - side, bar.to.y } }, dialog.text(),
                 { front ? ImU32{ color::Text } : ImU32{ color::TextOff }, 0.5f });
        if (closes) {
            const Area box{ { bar.to.x - side, bar.from.y }, bar.to };
            ImGui::SetCursorScreenPos(box.from);
            if (ImGui::InvisibleButton("##close", { side, side }))
                m_controls->act(&dialog, [&dialog] { dialog.cancel(); });
            if (ImGui::IsItemHovered())
                fill(box, color::ButtonHovered, scaled(5));
            const ImVec2 middle((box.from.x + box.to.x) / 2, (box.from.y + box.to.y) / 2);
            const float half = scaled(4);
            ImDrawList* list = ImGui::GetWindowDrawList();
            list->AddLine({ middle.x - half, middle.y - half }, { middle.x + half, middle.y + half }, color::Text, 1.5f * g_scale);
            list->AddLine({ middle.x - half, middle.y + half }, { middle.x + half, middle.y - half }, color::Text, 1.5f * g_scale);
        }
        // The rest of the bar moves the dialog.
        ImGui::SetCursorScreenPos(bar.from);
        ImGui::InvisibleButton("##title", { bar.width() - (closes ? side : 0), side });
        if (ImGui::IsItemActive()) {
            const ImVec2 moved = ImGui::GetIO().MouseDelta;
            const ImVec2 corner = ImGui::GetWindowPos();
            ImGui::SetWindowPos({ corner.x + moved.x, corner.y + moved.y });
        }
    }

    // --- The main window ------------------------------------------------------------------

    void paintMainWindow(Desktop& desktop, MainWindow& main)
    {
        if (main.title() != m_title) {
            m_title = main.title();
            SDL_SetWindowTitle(m_window, toUtf8(m_title).c_str());
        }
        const bool usable = desktop.isUsable(nullptr) && !desktop.contextMenu();
        const ImVec2 size = ImGui::GetMainViewport()->Size;
        ImGui::SetNextWindowPos({ 0, 0 });
        ImGui::SetNextWindowSize(size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0, 0 });
        ImGui::Begin("###main", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove
                         | ImGuiWindowFlags_NoSavedSettings
                         | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoNavInputs
                         | (usable ? 0 : ImGuiWindowFlags_NoInputs));
        ImGui::PopStyleVar(3);
        // While a canvas has the pointer the menu and the toolbars have not.
        ImGui::BeginDisabled(desktop.captured() != nullptr);
        m_pointedCommand = 0;
        m_menuOpen = false;
        if (ImGui::BeginMenuBar()) {
            paintMenu(desktop, main.menu(), &main, true);
            ImGui::EndMenuBar();
        }
        float y = ImGui::GetCursorScreenPos().y;
        for (const std::unique_ptr<Toolbar>& toolbar : main.toolbars()) {
            if (!toolbar->isVisible())
                continue;
            const ImVec2 corner(scaled(4), y);
            ImGui::PushID(static_cast<int>(toolbar->serial()));
            y += m_controls->paintToolbar(*toolbar, corner, size.x - scaled(8));
            ImGui::PopID();
            m_places[toolbar->serial()] = { { corner, { size.x, y } }, { corner, { size.x, y } } };
            fill({ { 0, y }, { size.x, y + g_scale } }, color::Line);
            y += g_scale;
        }
        ImGui::EndDisabled();
        const float bottom = size.y - (main.statusBar().isVisible() ? scaled(kTabHeight) : 0);
        if (Dialog* contents = main.contents())
            paintContents(main, *contents, { { 0, y }, { size.x, bottom } });
        // It names the command that the pointer is on, also on a panel.
        if (main.statusBar().isVisible())
            paintStatusBar(main, { { 0, bottom }, size });
        ImGui::End();
    }

    // The panel in its present size. If the middle has another, the panel
    // hears of it before the next picture.
    void paintContents(MainWindow& main, Dialog& contents, const Area& middle)
    {
        m_places[contents.serial()] = { middle, middle };
        ImGui::PushClipRect(middle.from, middle.to, true);
        m_controls->paintContents(contents, middle.from);
        ImGui::PopClipRect();
        const Rect wanted{ 0, 0, std::max(0, static_cast<i32>(middle.width() / g_scale)),
                           std::max(0, static_cast<i32>(middle.height() / g_scale)) };
        if (!(contents.rect() == wanted))
            m_controls->act(nullptr, [&main, wanted] { main.placeContents(wanted); });
    }

    void paintStatusBar(MainWindow& main, const Area& area)
    {
        fill(area, color::Off);
        fill({ area.from, { area.to.x, area.from.y + g_scale } }, color::Line);
        const std::vector<StatusBar::Pane>& panes = main.statusBar().panes();
        float right = area.to.x;
        for (size_t place = panes.size(); place-- > 1;) {
            const StatusBar::Pane& pane = panes[place];
            if (pane.width == 0)
                continue;
            const float left = right - scaled(pane.width);
            fill({ { left, area.from.y }, { left + g_scale, area.to.y } }, color::Line);
            drawLine({ { left + scaled(kPadding), area.from.y }, { right, area.to.y } }, pane.text, {});
            right = left;
        }
        // The command under the pointer, or else what the program says.
        const i32 pointed = m_pointedCommand ? m_pointedCommand : m_controls->pointed();
        const std::string prompt = pointed ? main.prompt(pointed) : std::string();
        drawLine({ { area.from.x + scaled(2 * kPadding), area.from.y }, { right, area.to.y } },
                 prompt.empty() ? panes.front().text : prompt, {});
    }

    // --- Menus -----------------------------------------------------------------------------

    void paintMenu(Desktop& desktop, Menu& menu, const MainWindow* main, bool isBar)
    {
        for (size_t place = 0; place < menu.items().size(); ++place) {
            MenuItem& item = menu.items()[place];
            if (item.kind == MenuItemKind::Separator) {
                ImGui::Separator();
                continue;
            }
            const CommandState state = main && item.command ? main->state(item.command) : CommandState();
            if (state.hidden)
                continue;
            const std::string& text = state.text.empty() ? item.text : state.text;
            const size_t tab = std::min(text.find('\t'), text.size());
            const Caption caption = captionOf(text.substr(0, tab));
            const std::string label = toUtf8(caption.text) + "###" + std::to_string(place);
            if (item.submenu) {
                // Alt and a letter open a menu of the bar.
                if (isBar && desktop.isUsable(nullptr) && !desktop.captured() && (m_keyModifiers & kAlt) && isMnemonicPressed(text))
                    ImGui::OpenPopup(label.c_str());
                const bool open = ImGui::BeginMenu(label.c_str());
                if (!open)
                    underline(caption, isBar);
                if (open) {
                    m_menuOpen = true;
                    paintMenu(desktop, *item.submenu, main, false);
                    ImGui::EndMenu();
                }
                continue;
            }
            const std::string shortcut = tab < text.size() ? shortcutText(toUtf8(text.substr(tab + 1))) : std::string();
            ImGui::PushStyleColor(ImGuiCol_Text, state.enabled ? ImU32{ color::Text } : ImU32{ color::TextOff });
            if (ImGui::MenuItem(label.c_str(), shortcut.c_str(), state.checked, state.enabled))
                m_controls->act(nullptr, [&desktop, command = item.command] {
                    if (desktop.contextMenu())
                        desktop.chooseFromContextMenu(command);
                    else
                        desktop.mainWindow()->command(command);
                });
            underline(caption, false);
            ImGui::PopStyleColor();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                m_pointedCommand = item.command;
        }
    }

    static bool isMnemonicPressed(const std::string& text)
    {
        const i32 letter = mnemonicOf(text);
        return letter >= 'A' && letter <= 'Z' && ImGui::IsKeyPressed(static_cast<ImGuiKey>(ImGuiKey_A + letter - 'A'), false);
    }

    // The line under the letter of the menu item drawn last.
    static void underline(const Caption& caption, bool isBar)
    {
        if (caption.underlined == -1)
            return;
        const ImVec2 from = ImGui::GetItemRectMin();
        const ImVec2 to = ImGui::GetItemRectMax();
        const size_t place = static_cast<size_t>(caption.underlined);
        // An item has half the spacing on either side of the text, and in the
        // bar all of it.
        const float left = from.x + ImGui::GetStyle().ItemSpacing.x / (isBar ? 1 : 2) + widthOf(toUtf8(caption.text.substr(0, place)));
        const float y = std::floor((from.y + to.y + scaled(kFontHeight)) / 2 - scaled(2));
        ImGui::GetWindowDrawList()->AddLine({ left, y }, { left + widthOf(toUtf8(caption.text.substr(place, 1))), y },
                                            ImGui::GetColorU32(ImGuiCol_Text), g_scale);
    }

    void paintContextMenu(Desktop& desktop)
    {
        Menu* menu = desktop.contextMenu();
        if (!menu) {
            m_contextShown = nullptr;
            return;
        }
        if (m_contextShown != menu) {
            m_contextShown = menu;
            ImGui::OpenPopup("##context");
        }
        if (ImGui::BeginPopup("##context")) {
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
                ImGui::CloseCurrentPopup();
            paintMenu(desktop, *menu, desktop.mainWindow(), false);
            ImGui::EndPopup();
        } else {
            m_controls->act(nullptr, [&desktop] { desktop.chooseFromContextMenu(0); });
        }
    }

    // --- The system's dialog for a file ---------------------------------------------------------

    // The system may answer from a thread of its own, and after the painter is
    // gone.
    struct AskedFile {
        // The filters' texts and extensions, one after the other.
        std::vector<std::string> words;
        std::vector<SDL_DialogFileFilter> filters;
        std::mutex guard;
        std::optional<FileAnswer> answer;
    };

    static void SDLCALL onFile(void* data, const char* const* files, i32)
    {
        const std::unique_ptr<std::shared_ptr<AskedFile>> asked(static_cast<std::shared_ptr<AskedFile>*>(data));
        const std::lock_guard<std::mutex> lock((*asked)->guard);
        if (!files)
            (*asked)->answer = { FileAnswer::Result::NoDialog, {} };
        else if (!*files)
            (*asked)->answer = { FileAnswer::Result::Cancelled, {} };
        else
            (*asked)->answer = { FileAnswer::Result::Chosen, *files };
    }

    void takeFileAnswer(Desktop& desktop)
    {
        if (!m_askedFile)
            return;
        const std::shared_ptr<AskedFile> asked = m_askedFile;
        const std::lock_guard<std::mutex> lock(asked->guard);
        if (!asked->answer)
            return;
        m_askedFile.reset();
        m_controls->act(desktop.front(), [tell = std::move(m_onFile), answer = *asked->answer] { tell(answer); });
    }

    // --- The pointer ------------------------------------------------------------------------

    // Dear ImGui's backend sets the system's cursors and remembers the last.
    // While a canvas shows one of its own the backend keeps still, and then it
    // finds its last one again.
    void showCursor(const Cursor* cursor)
    {
        if (cursor == m_cursor)
            return;
        if (!m_cursor)
            m_cursorBefore = SDL_GetCursor();
        m_cursor = cursor;
        if (cursor)
            ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        else
            ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
        SDL_Cursor* shown = cursor ? made(*cursor) : m_cursorBefore;
        if (shown)
            SDL_SetCursor(shown);
    }

    // nullptr where the system takes none.
    SDL_Cursor* made(const Cursor& cursor)
    {
        const auto known = m_cursors.find(&cursor);
        if (known != m_cursors.end())
            return known->second;
        SDL_Cursor* result = nullptr;
        if (cursor.shape == Cursor::Shape::Picture) {
            std::vector<u32> pixels = cursor.image.pixels;
            SDL_Surface* surface = SDL_CreateSurfaceFrom(cursor.image.width, cursor.image.height, SDL_PIXELFORMAT_ABGR8888,
                                                         pixels.data(), cursor.image.width * 4);
            result = SDL_CreateColorCursor(surface, cursor.hotspot.x, cursor.hotspot.y);
            SDL_DestroySurface(surface);
        } else {
            result = SDL_CreateSystemCursor(cursor.shape == Cursor::Shape::NoEntry ? SDL_SYSTEM_CURSOR_NOT_ALLOWED
                                                                                  : SDL_SYSTEM_CURSOR_DEFAULT);
        }
        m_cursors[&cursor] = result;
        return result;
    }

    // All of a window, and its part for the controls.
    struct Place {
        Area whole;
        Area inside;
    };

    WindowSize m_size{ 0, 0 };
    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    std::unique_ptr<ControlPainter> m_controls;
    // nullptr outside a browser.
    std::unique_ptr<Browser> m_browser;
    std::string m_title;
    // Pictures still to come without waiting.
    i32 m_restless = 4;
    size_t m_lastShown = 0;
    u32 m_lastFront = 0;
    // Where the dialogs, the toolbars and the main window's contents were in
    // the last picture.
    std::map<u32, Place> m_places;
    // The letters pressed since the last picture, as SDL's keys.
    std::vector<u32> m_letters;
    // What SDL counted at each press of the left button that Dear ImGui has not
    // shown yet.
    std::deque<i32> m_clicks;
    // Those of the last key that went down.
    u32 m_keyModifiers = 0;
    // Whether that key typed a character.
    bool m_hasKeyTyped = false;
    bool m_hasMainWindow = false;
    bool m_menuOpen = false;
    i32 m_pointedCommand = 0;
    const Menu* m_contextShown = nullptr;
    // The canvas's cursor on the screen, and the backend's from before it.
    const Cursor* m_cursor = nullptr;
    SDL_Cursor* m_cursorBefore = nullptr;
    bool m_isClipboardOld = true;
    i32 m_clipboardPage = 0;
    // The question that the system's dialog has not answered yet.
    std::shared_ptr<AskedFile> m_askedFile;
    std::function<void(const FileAnswer&)> m_onFile;
    std::map<const Cursor*, SDL_Cursor*> m_cursors;
};

}

std::unique_ptr<WindowPainter> openWindow(const std::string& title, const WindowSize& size, const Rect& room)
{
    return std::make_unique<ImGuiPainter>(title, size, room);
}

}
