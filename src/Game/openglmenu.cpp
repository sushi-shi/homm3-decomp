#include "platform.h"

#include "openglmenu.h"

#include "kb.h"
#include "kbwin.h"
#include "openglrenderer.h"

static const char* const g_filterNames[OPENGL_FILTER_COUNT] = {
    "None", "Linear", "Linear + Sharpen", "Hermite", "Cubic", "Lanczos", "BSA + Sharpen",
    "BSA + RCAS", "FSR", "FSR Heroic", "Custom"
};

const char* OpenGlFilterName(i32 filter)
{
    return g_filterNames[filter];
}

// The command of a line between the items, and of an item that opens a menu.
static const UINT NO_COMMAND = 0;

static void AddItem(HMENU menu, i32 command, const char* text)
{
    AppendMenuA(menu, MF_STRING, command, text);
}

static void AddLine(HMENU menu)
{
    AppendMenuA(menu, MF_SEPARATOR, NO_COMMAND, NULL);
}

static void AddMenu(HMENU menu, HMENU added, const char* text)
{
    AppendMenuA(menu, MF_POPUP, reinterpret_cast<UINT>(added), text);
}

static void AddFilter(HMENU menu, i32 filter)
{
    AddItem(menu, OPENGL_COMMAND_FILTER + filter, OpenGlFilterName(filter));
}

static bool HasCommand(HMENU menu, i32 command)
{
    const UINT noSuchItem = 0xffffffff;
    return GetMenuState(menu, command, MF_BYCOMMAND) != noSuchItem;
}

void AddOpenGlMenus(HMENU menu)
{
    if (HasCommand(menu, OPENGL_COMMAND_VSYNC))
        return;
    // The game's own File, Display and Help go, wherever they stand.
    for (i32 position = GetMenuItemCount(menu) - 1; position >= 0; --position) {
        const HMENU gameMenu = GetSubMenu(menu, position);
        const u32 first = gameMenu ? GetMenuItemID(gameMenu, 0) : NO_COMMAND;
        if (first == APP_MENU_EXIT || first == KBWIN_MENU_FULLSCREEN || first == KBWIN_MENU_HELP
            || first == KBWIN_MENU_ABOUT)
            DeleteMenu(menu, position, MF_BYPOSITION);
    }

    const HMENU file = CreatePopupMenu();
    AddItem(file, APP_MENU_EXIT, "&Quit");
    AddMenu(menu, file, "&File");

    const HMENU renderer = CreatePopupMenu();
    AddItem(renderer, OPENGL_COMMAND_RENDERER + OPENGL_RENDERER_AUTO, "Auto");
    AddLine(renderer);
    AddItem(renderer, OPENGL_COMMAND_RENDERER + OPENGL_RENDERER_1, "OpenGL 1");
    AddItem(renderer, OPENGL_COMMAND_RENDERER + OPENGL_RENDERER_2, "OpenGL 2");
    AddItem(renderer, OPENGL_COMMAND_RENDERER + OPENGL_RENDERER_3, "OpenGL 3");
    const HMENU display = CreatePopupMenu();
    AddMenu(display, renderer, "&Renderer");
    AddLine(display);
    AddItem(display, KBWIN_MENU_FULLSCREEN, "Full &Screen\tF4");
    AddItem(display, OPENGL_COMMAND_VSYNC, "Enable &VSync");
    AddLine(display);
    AddItem(display, OPENGL_COMMAND_BENCHMARK, "&Benchmark");
    AddItem(display, OPENGL_COMMAND_SHOW_FPS, "Show &FPS");
    AddMenu(menu, display, "&Display");

    const HMENU scaling = CreatePopupMenu();
    AddFilter(scaling, OPENGL_FILTER_NONE);
    AddLine(scaling);
    AddFilter(scaling, OPENGL_FILTER_LINEAR);
    AddFilter(scaling, OPENGL_FILTER_LINEAR_SHARPEN);
    AddFilter(scaling, OPENGL_FILTER_HERMITE);
    AddFilter(scaling, OPENGL_FILTER_CUBIC);
    AddFilter(scaling, OPENGL_FILTER_LANCZOS);
    AddLine(scaling);
    AddFilter(scaling, OPENGL_FILTER_BSA_SHARPEN);
    AddFilter(scaling, OPENGL_FILTER_BSA_RCAS);
    AddFilter(scaling, OPENGL_FILTER_FSR);
    AddFilter(scaling, OPENGL_FILTER_FSR_HEROIC);
    AddLine(scaling);
    AddFilter(scaling, OPENGL_FILTER_CUSTOM);
    const HMENU image = CreatePopupMenu();
    AddMenu(image, scaling, "&Scaling");
    AddLine(image);
    AddItem(image, OPENGL_COMMAND_COLORS, "&Color Adjustment...");
    AddLine(image);
    AddItem(image, OPENGL_COMMAND_ASPECT, "Keep &Aspect Ratio");
    AddMenu(menu, image, "&Image");

    const HMENU help = CreatePopupMenu();
    AddItem(help, KBWIN_MENU_HELP, "&Manual");
    AddLine(help);
    AddItem(help, KBWIN_MENU_ABOUT, "&About");
    AddItem(help, OPENGL_COMMAND_ABOUT, "About &OpenGL...");
    AddMenu(menu, help, "&Help");
}

static void Mark(HMENU menu, i32 command, bool possible, bool chosen)
{
    EnableMenuItem(menu, command, MF_BYCOMMAND | (possible ? MF_ENABLED : MF_GRAYED));
    CheckMenuItem(menu, command, MF_BYCOMMAND | (possible && chosen ? MF_CHECKED : MF_UNCHECKED));
}

void MarkOpenGlMenus(HMENU menu, const TOpenGlOptions& options, const TOpenGlRenderer& renderer)
{
    // The renderer after a change is chosen from what the driver has, not
    // from what draws now.
    for (i32 version = OPENGL_RENDERER_AUTO; version <= OPENGL_RENDERER_3; ++version) {
        const bool possible = version <= OPENGL_RENDERER_1 || renderer.DriverVersion() >= OPENGL_VERSION_2_0;
        Mark(menu, OPENGL_COMMAND_RENDERER + version, possible, options.renderer == version);
    }
    const EOpenGlFilter shown = renderer.UsableFilter(options.filter);
    for (i32 filter = 0; filter < OPENGL_FILTER_COUNT; ++filter) {
        const bool possible = renderer.UsableFilter(filter) == filter;
        Mark(menu, OPENGL_COMMAND_FILTER + filter, possible, shown == filter);
    }
    Mark(menu, OPENGL_COMMAND_VSYNC, renderer.HasVSync(), options.vSync != OPENGL_VSYNC_OFF);
    Mark(menu, OPENGL_COMMAND_BENCHMARK, true, options.benchmark);
    Mark(menu, OPENGL_COMMAND_SHOW_FPS, true, options.showFps);
    Mark(menu, OPENGL_COMMAND_ASPECT, true, options.keepAspect);
    Mark(menu, OPENGL_COMMAND_COLORS, renderer.Version() >= OPENGL_VERSION_2_0, false);
}
