#include "platform.h"
#include "includes.h"
#include "bitmap16.h"
#include "era_display.h"
#include "window.h"
#include "winmgr.h"

namespace Era {
static int s_popupDepth;
MarginPopup::MarginPopup() { ++s_popupDepth; }
MarginPopup::~MarginPopup() { --s_popupDepth; }
bool marginPopup() { return s_popupDepth && battleDisplay(); }

//       physical 1280 x 720
//     +-------------------------+
//     |     +-------------+     |
//     |   +------+        |     |   A saved background can include the panel and
//     |   |popup | field  |     |   part of the battlefield. Both parts have to
//     |   +------+        |     |   survive drawing the next ordinary dialog.
//     |     +-------------+     |
//     +-------------------------+
MarginDrawing::MarginDrawing(heroWindow& window, bool& update) : m_window(NULL)
{
    if (marginPopup() && (window.type & heroWindow::SAVEBACK)) {
        const int shadow = (window.type & heroWindow::DROP_SHADOW) ? 8 : 0;
        start(window, 0, 0, window.width + shadow, window.height + shadow, update);
    }
}

MarginDrawing::MarginDrawing(heroWindow& parent, int x, int y, int width, int height, bool& update)
    : m_window(NULL)
{
    if (x < 0 || x >= SCREEN_WIDTH)
        start(parent, x, y, width, height, update);
}

void MarginDrawing::start(heroWindow& window, int x, int y, int width, int height, bool& update)
{
    Bitmap16Bit* display = battleDisplay();
    if (!display || gpWindowManager->screenBitmap == display)
        return; // Open calls DrawWindow while the screen already covers the margins.
    m_left = window.x + x;
    m_top = window.y + y;
    m_width = width;
    m_height = height;
    if (m_left >= 0 && m_top >= 0 && m_left + width <= SCREEN_WIDTH && m_top + height <= SCREEN_HEIGHT)
        return;
    m_window = &window;
    m_field = gpWindowManager->screenBitmap;
    m_update = update;
    update = false;
    window.x += fieldLeft();
    window.y += fieldTop();
    gpWindowManager->screenBitmap = display;
}

MarginDrawing::~MarginDrawing()
{
    if (!m_window)
        return;
    Bitmap16Bit* display = gpWindowManager->screenBitmap;
    gpWindowManager->screenBitmap = m_field;
    m_window->x -= fieldLeft();
    m_window->y -= fieldTop();
    // Bitmap16Bit clips the copy to the intersection with the central field.
    display->Draw(m_left + fieldLeft(), m_top + fieldTop(), m_width, m_height,
                  m_field, m_left, m_top, false);
    if (m_update)
        updateMargin(m_left, m_top, m_width, m_height);
}
}
