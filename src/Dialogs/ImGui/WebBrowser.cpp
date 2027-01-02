// The page in a browser (docs/porting.md). The page's events call the exported
// functions while the program rests in a wait, with its call stack set aside
// (Asyncify), so these must not wait themselves.
#include "Browser.h"

#include <SDL3/SDL.h>
#include <emscripten.h>

namespace {

dialogs::MainWindow* g_window = nullptr;
// SDL's event of a dropped file keeps no copy of the path.
utf8::Text g_chosenFile;

}

extern "C" {

EMSCRIPTEN_KEEPALIVE i32 homm3_page_has_changes()
{
    return g_window && g_window->hasChanges();
}

EMSCRIPTEN_KEEPALIVE void homm3_page_file_chosen(const char* path)
{
    g_chosenFile = utf8::Text::fromBytes(path);
    SDL_Event event{};
    event.type = SDL_EVENT_DROP_FILE;
    event.drop.data = g_chosenFile.c_str();
    SDL_PushEvent(&event);
}

EMSCRIPTEN_KEEPALIVE void homm3_page_paste(const char* text)
{
    SDL_SetClipboardText(text);
}

}

EM_JS_DEPS(homm3_page, "$FS,$UTF8ToString,$stringToNewUTF8,free");

// SDL takes every key before the browser would paste, so Ctrl+V waits here
// until the browser has told its text:
//
//     Ctrl+V --> held back from SDL --> paste: its text to SDL's clipboard
//                                          --> Ctrl+V for SDL
EM_JS(void, homm3_page_begin, (), {
    const over = new AbortController();
    const { signal } = over;
    Module['homm3PageOver'] = over;
    addEventListener('beforeunload', (event) => {
        if (_homm3_page_has_changes()) event.preventDefault();
    }, { signal });
    addEventListener('keydown', (event) => {
        if (event.isTrusted && (event.ctrlKey || event.metaKey) && !event.altKey && event.code === 'KeyV') {
            event.stopImmediatePropagation();
        }
    }, { capture: true, signal });
    addEventListener('paste', (event) => {
        const text = stringToNewUTF8(event.clipboardData.getData('text/plain'));
        _homm3_page_paste(text);
        _free(text);
        dispatchEvent(new KeyboardEvent('keydown', { key: 'v', code: 'KeyV', ctrlKey: true }));
    }, { signal });
});

EM_JS(void, homm3_page_end, (), {
    Module['homm3PageOver'].abort();
});

EM_JS(void, homm3_page_ask_for_file, (const char* extension), {
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = '.' + UTF8ToString(extension);
    input.onchange = async () => {
        const [file] = input.files;
        const path = '/tmp/' + file.name;
        FS.writeFile(path, new Uint8Array(await file.arrayBuffer()));
        const text = stringToNewUTF8(path);
        _homm3_page_file_chosen(text);
        _free(text);
    };
    input.click();
});

EM_JS(void, homm3_page_download, (const char* path), {
    const name = UTF8ToString(path);
    const link = document.createElement('a');
    link.href = URL.createObjectURL(new Blob([FS.readFile(name)]));
    link.download = name.slice(name.lastIndexOf('/') + 1);
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 60000);
});

// Browsers have the clipboard only for pages that came over https or from this
// computer.
EM_JS(void, homm3_page_copy, (const char* text), {
    navigator.clipboard?.writeText(UTF8ToString(text)).catch((error) => console.warn('the clipboard:', error));
});

namespace dialogs {
namespace {

class WebBrowser final : public Browser {
public:
    WebBrowser() { homm3_page_begin(); }
    ~WebBrowser() override
    {
        homm3_page_end();
        g_window = nullptr;
    }

    void show(MainWindow* window) override { g_window = window; }
    void askForFile(const utf8::Text& extension) override { homm3_page_ask_for_file(extension.c_str()); }
    void download(const utf8::Text& path) override { homm3_page_download(path.c_str()); }
    void copyClipboard() override
    {
        char* text = SDL_GetClipboardText();
        homm3_page_copy(text);
        SDL_free(text);
    }
};

}

std::unique_ptr<Browser> Browser::around()
{
    return std::make_unique<WebBrowser>();
}

}
