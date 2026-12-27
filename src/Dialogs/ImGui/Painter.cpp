// The window of the dialogs over SDL3: its pictures, the keys, the dialogs'
// frames and the main window with its menus.
#include "Dialogs/WindowPainter.h"

#include "Canvas.h"
#include "ControlPainter.h"
#include "Dialogs/FileDialog.h"
#include "Dialogs/Layout.h"
#include "Dialogs/Unicode.h"
#include "Font.h"
#include "Platform/CodePages.h"

#include <SDL3/SDL.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <future>
#include <stdexcept>

namespace dialogs {
namespace {

using namespace paint;

enum { kTitleHeight = 28 };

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

// SDL may call this from a thread of the system's dialog.
void SDLCALL onFileAnswer(void* promise, const char* const* paths, int)
{
    FileAnswer answer;
    if (paths)
        answer = *paths ? FileAnswer{ FileAnswer::Kind::Chosen, *paths } : FileAnswer{ FileAnswer::Kind::GivenUp, "" };
    static_cast<std::promise<FileAnswer>*>(promise)->set_value(answer);
}

ImVec4 colorOf(ImU32 value)
{
    return ImGui::ColorConvertU32ToFloat4(value);
}

class ImGuiPainter final : public WindowPainter {
public:
    ImGuiPainter(const std::string& title, i32 width, i32 height)
    {
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
            throw failure("no video");
        const float density = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
        g_scale = density > 0 ? density : 1;
        m_window = SDL_CreateWindow(title.c_str(), static_cast<int>(scaled(width)), static_cast<int>(scaled(height)),
                                    SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        m_renderer = m_window ? SDL_CreateRenderer(m_window, nullptr) : nullptr;
        if (!m_renderer)
            throw failure("no window");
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
        m_controls.reset();
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        SDL_DestroyRenderer(m_renderer);
        SDL_DestroyWindow(m_window);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }

    std::vector<Action> paint(Desktop& desktop, bool wait) override
    {
        g_codePage = desktop.codePage();
        takeEvents(desktop, wait);
        // In an open menu the arrow keys and Enter are Dear ImGui's.
        if (m_menuOpen || desktop.contextMenu())
            ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        else
            ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
        beginPicture();
        m_controls->beginFrame();
        m_places.clear();
        if (desktop.mainWindow())
            paintMainWindow(desktop, *desktop.mainWindow());
        for (size_t place = 0; place < desktop.dialogs().size(); ++place)
            paintDialog(desktop, *desktop.dialogs()[place], static_cast<i32>(place));
        paintContextMenu(desktop);
        m_lastFront = desktop.front() ? desktop.front()->serial() : 0;
        if (!desktop.contextMenu() && !m_menuOpen)
            takeKeys(desktop);
        ImGui::Render();
        show();
        SDL_RenderPresent(m_renderer);
        return m_controls->takeActions();
    }

    i32 textWidth(const std::string& text) override
    {
        return static_cast<i32>(std::ceil(widthOf(toUtf8(text)) / g_scale));
    }

    FileAnswer askSystem(Desktop& desktop, const FileQuestion& question) override
    {
        // SDL's screen that nobody sees has no dialogs to show either.
        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "dummy") == 0)
            return {};
        std::vector<std::string> words;
        for (const FileFilter& filter : question.filters) {
            words.push_back(dialogs::toUtf8(filter.text, desktop.codePage()));
            words.push_back(filter.extension.empty() ? "*" : filter.extension);
        }
        std::vector<SDL_DialogFileFilter> filters;
        for (size_t place = 0; place < words.size(); place += 2)
            filters.push_back({ words[place].c_str(), words[place + 1].c_str() });
        const std::string title = dialogs::toUtf8(question.title, desktop.codePage());
        // Without a name the path ends with a separator: SDL takes the last
        // part for the name of the file. Windows wants its own separators.
        const std::string place = (std::filesystem::u8path(question.folder)
                                   / std::filesystem::u8path(dialogs::toUtf8(question.name, desktop.codePage())))
                                      .make_preferred().u8string();
        std::promise<FileAnswer> promise;
        std::future<FileAnswer> answer = promise.get_future();
        const SDL_PropertiesID properties = SDL_CreateProperties();
        SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, filters.data());
        SDL_SetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, static_cast<Sint64>(filters.size()));
        SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, m_window);
        SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING, place.c_str());
        SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING, title.c_str());
        SDL_ShowFileDialogWithProperties(question.purpose == FileQuestion::Purpose::Open ? SDL_FILEDIALOG_OPENFILE
                                                                                         : SDL_FILEDIALOG_SAVEFILE,
                                         onFileAnswer, &promise, properties);
        SDL_DestroyProperties(properties);
        // The window stays in sight, and nothing in it can be used.
        m_asking = true;
        while (answer.wait_for(std::chrono::milliseconds(10)) != std::future_status::ready)
            desktop.refresh();
        m_asking = false;
        return answer.get();
    }

    void setIcon(const Image& icon) override
    {
        SDL_Surface* surface = SDL_CreateSurfaceFrom(icon.width, icon.height, SDL_PIXELFORMAT_ABGR8888,
                                                     const_cast<u32*>(icon.pixels.data()), icon.width * 4);
        SDL_SetWindowIcon(m_window, surface);
        SDL_DestroySurface(surface);
    }

    bool savePicture(const std::string& path, const Dialog* dialog) override
    {
        // The picture is drawn again: what was shown is not to be read.
        show();
        SDL_Rect part{ 0, 0, 0, 0 };
        if (dialog) {
            const Area& place = m_places.at(dialog->serial());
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
        if (control.kind() == Kind::View)
            return m_controls->placeOfView();
        // From the control outwards to its window's inner corner.
        ImVec2 corner(0, 0);
        const Control* outer = &control;
        for (; outer->parent(); outer = outer->parent()) {
            corner.x += scaled(outer->rect().x);
            corner.y += scaled(outer->rect().y);
        }
        const Area& window = m_places.at(outer->serial());
        return { static_cast<i32>(window.from.x + 1 + corner.x),
                 static_cast<i32>(window.from.y + 1 + scaled(titleHeight(*outer)) + corner.y),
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
        SDL_SetRenderDrawColor(m_renderer, 0x8E, 0x98, 0xA3, 0xFF);
        SDL_RenderClear(m_renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), m_renderer);
    }

    // Dear ImGui needs a few pictures until it has followed an event. After
    // them the window waits for the next, a tenth of a second at most, for
    // the cursor that blinks.
    void takeEvents(Desktop& desktop, bool wait)
    {
        SDL_Event event;
        bool some = false;
        m_letters.clear();
        if (wait && m_restless == 0 && SDL_WaitEventTimeout(&event, 100)) {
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
        if (event.type == SDL_EVENT_DROP_FILE && desktop.mainWindow())
            m_controls->act(nullptr, [&desktop, path = std::string(event.drop.data)] {
                desktop.mainWindow()->onFileDropped(path);
            });
        // A letter outside an edit. SDL's number of a key is the character it
        // has without Shift.
        if (event.type == SDL_EVENT_KEY_DOWN && !(event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT)))
            m_letters.push_back(event.key.key);
    }

    // --- Keys ---------------------------------------------------------------------

    // The library decides what a key does; only the typing in an edit is Dear
    // ImGui's, and no key means both.
    void takeKeys(Desktop& desktop)
    {
        const ImGuiIO& io = ImGui::GetIO();
        // Shift, Ctrl and Alt as of now.
        const u32 modifiers = (io.KeyShift ? u32{ kShift } : 0) | (io.KeyCtrl ? u32{ kControl } : 0) | (io.KeyAlt ? u32{ kAlt } : 0);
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
        const bool usable = desktop.isUsable(&dialog) && !desktop.contextMenu() && !m_asking;
        const i32 title = titleHeight(dialog);
        const ImVec2 screen = ImGui::GetMainViewport()->Size;
        const ImVec2 size(scaled(dialog.rect().width) + 2, scaled(dialog.rect().height + title) + 2);
        // In the middle, each a little lower than the one before it.
        ImGui::SetNextWindowPos({ std::max(0.0f, std::floor((screen.x - size.x) / 2 + scaled(depth * 16))),
                                  std::max(0.0f, std::floor((screen.y - size.y) / 2 + scaled(depth * 16))) },
                                ImGuiCond_Appearing);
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
        m_places[dialog.serial()] = { corner, { corner.x + size.x, corner.y + size.y } };
        if (title != 0)
            paintTitle(dialog, { { corner.x + 1, corner.y + 1 }, { corner.x + size.x - 1, corner.y + 1 + scaled(title) } }, front);
        ImGui::BeginDisabled(!usable);
        m_controls->paint(dialog, { corner.x + 1, corner.y + 1 + scaled(title) }, front && usable);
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
        const bool usable = desktop.isUsable(nullptr) && !desktop.contextMenu() && !m_asking;
        const ImVec2 size = ImGui::GetMainViewport()->Size;
        ImGui::SetNextWindowPos({ 0, 0 });
        ImGui::SetNextWindowSize(size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0, 0 });
        ImGui::Begin("###main", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                         | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoNavInputs
                         | (usable ? 0 : ImGuiWindowFlags_NoInputs));
        ImGui::PopStyleVar(3);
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
            ImGui::PushID(static_cast<int>(toolbar->serial()));
            y += m_controls->paintToolbar(*toolbar, { scaled(4), y }, size.x - scaled(8));
            ImGui::PopID();
            fill({ { 0, y }, { size.x, y + g_scale } }, color::Line);
            y += g_scale;
        }
        const float bottom = size.y - scaled(kTabHeight);
        if (main.view())
            m_controls->paintView(*main.view(), { { 0, y }, { size.x, bottom } }, usable);
        paintStatusBar(main, { { 0, bottom }, size });
        ImGui::End();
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
                if (isBar && desktop.isUsable(nullptr) && ImGui::GetIO().KeyAlt && isMnemonicPressed(text))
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
            const std::string shortcut = tab < text.size() ? toUtf8(text.substr(tab + 1)) : std::string();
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

    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    std::unique_ptr<ControlPainter> m_controls;
    std::string m_title;
    // Pictures still to come without waiting.
    i32 m_restless = 4;
    size_t m_lastShown = 0;
    u32 m_lastFront = 0;
    // Where the dialogs were in the last picture.
    std::map<u32, Area> m_places;
    // The letters pressed since the last picture, as SDL's keys.
    std::vector<u32> m_letters;
    bool m_menuOpen = false;
    // A dialog of the system is open.
    bool m_asking = false;
    i32 m_pointedCommand = 0;
    const Menu* m_contextShown = nullptr;
};

}

std::unique_ptr<WindowPainter> openWindow(const std::string& title, i32 width, i32 height)
{
    return std::make_unique<ImGuiPainter>(title, width, height);
}

}
