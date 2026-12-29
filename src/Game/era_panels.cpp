#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "border.h"
#include "csprite.h"
#include "era.h"
#include "era_input.h"
#include "era_language.h"
#include "era_panels.h"
#include "era_pixels.h"
#include "era_profile.h"
#include "era_sounds.h"
#include "era_window.h"
#include "game.h"
#include "inputmgr.h"

#include <algorithm>

namespace Era {
int screenColor(int red, int green, int blue)
{
    const Rgb color = { red, green, blue };
    return joinColor(color);
}

int screenColor(int rgb565)
{
    return screenColor((rgb565 >> 11 & 31) * 255 / 31, (rgb565 >> 5 & 63) * 255 / 63, (rgb565 & 31) * 255 / 31);
}

// H3RGB888::Darken and Lighten round the hue and saturation to bytes
// before H3HSV::ConvertToRgb888 (ERA_HelpDialog.era 0x10022050).
// The six sectors are 43 hue steps apart, with the last one wrapping.
static unsigned short shiftedColor(unsigned short pixel, int step)
{
    const Rgb c = splitColor(pixel);
    const int most = max(c.red, max(c.green, c.blue));
    const int range = most - min(c.red, min(c.green, c.blue));
    const int value = max(0, min(255, most + step));
    if (!range)
        return static_cast<unsigned short>(screenColor(value, value, value));
    const int saturation = range * 255 / most;
    const unsigned char hue = static_cast<unsigned char>(
        most == c.red ? 43 * (c.green - c.blue) / range :
        most == c.green ? 85 + 43 * (c.blue - c.red) / range : 171 + 43 * (c.red - c.green) / range);
    const int sector = hue / 43, fraction = (hue % 43) * 6;
    const int low = value * (255 - saturation) >> 8;
    const int falling = value * (255 - (fraction * saturation >> 8)) >> 8;
    const int rising = value * (255 - ((255 - fraction) * saturation >> 8)) >> 8;
    Rgb result;
    switch (sector) {
    case 0: result.red = value; result.green = rising; result.blue = low; break;
    case 1: result.red = falling; result.green = value; result.blue = low; break;
    case 2: result.red = low; result.green = value; result.blue = rising; break;
    case 3: result.red = low; result.green = falling; result.blue = value; break;
    case 4: result.red = rising; result.green = low; result.blue = value; break;
    default: result.red = value; result.green = low; result.blue = falling; break;
    }
    return joinColor(result);
}

void shiftLight(Bitmap16Bit& picture, int left, int top, int w, int h, int step)
{
    for (int y = max(top, 0); y < min(top + h, picture.GetHeight()); ++y)
        for (int x = max(left, 0); x < min(left + w, picture.GetWidth()); ++x) {
            unsigned short& pixel = *picture.GetMap(x, y);
            pixel = shiftedColor(pixel, step);
        }
}

// ERA_HelpDialog.era CreateSelectorBackground rescales the original
// 24-bit palette before converting it for the screen. Each strip starts
// at the origin of the leather, with the darkest and lightest colors
// actually used in that tile along its edges.
static void selectorBackground(Bitmap16Bit& screen, int left, int top, int w, int h, int percent, bool bevel)
{
    if (left < 0 || top < 0 || left + w > screen.GetWidth() || top + h > screen.GetHeight())
        return;
    Bitmap816* leather = ResourceManager::GetBitmap816("diboxbck.pcx");
    const unsigned char* source = leather->GetPalette24().Palette;
    unsigned short colors[PALETTE_COLOR_COUNT];
    bool used[PALETTE_COLOR_COUNT] = { false };
    int light[PALETTE_COLOR_COUNT];
    int i, x, y;
    for (i = 0; i < PALETTE_COLOR_COUNT; ++i, source += 3) {
        const Rgb color = { source[0] * percent / 100, source[1] * percent / 100, source[2] * percent / 100 };
        colors[i] = joinColor(color);
        light[i] = color.red + color.green + color.blue;
    }
    for (y = 0; y < h; ++y) {
        const unsigned char* row = leather->GetMap(0, y % leather->GetHeight());
        unsigned short* out = screen.GetMap(left, top + y);
        for (x = 0; x < w; ++x) {
            const int index = row[x % leather->GetWidth()];
            used[index] = true;
            out[x] = colors[index];
        }
    }
    ResourceManager::Dispose(leather);
    // At 0x1000cd98 the dropdown passes false for the bevel. It
    // shares a single outline across the rows, even between two tiles.
    if (!bevel || w < 3 || h < 3)
        return;
    int dark = -1, bright = -1;
    for (i = 0; i < PALETTE_COLOR_COUNT; ++i)
        if (used[i]) {
            if (dark < 0 || light[i] < light[dark])
                dark = i;
            if (bright < 0 || light[i] > light[bright])
                bright = i;
        }
    screen.FillRect(left, top, w, 1, colors[dark]);
    screen.FillRect(left, top + 1, 1, h - 2, colors[dark]);
    screen.FillRect(left, top + h - 1, w, 1, colors[bright]);
    screen.FillRect(left + w - 1, top + 1, 1, h - 2, colors[bright]);
}

// Draws the parts. It stands between the frame of the window and its sliders and fields.
class PanelPainter : public widget {
    PanelWindow& m_window;
    mutable Bitmap16Bit* m_ground;

    // The library and its cards use the same eight 4x4 pieces as the
    // menu. A card chooses its final height after placing its text.
    void drawGround() const
    {
        const int w = m_window.width, h = m_window.height;
        if (!m_ground || m_ground->GetWidth() != w || m_ground->GetHeight() != h) {
            Bitmap16Bit* ground = new Bitmap16Bit(w, h);
            delete m_ground;
            m_ground = ground;
            Bitmap816* leather = ResourceManager::GetBitmap816("diboxbck.pcx");
            for (int down = 0; down < h; down += leather->GetHeight())
                for (int right = 0; right < w; right += leather->GetWidth())
                    leather->Draw(0, 0, min(w - right, leather->GetWidth()), min(h - down, leather->GetHeight()),
                                  m_ground, right, down, false);
            ResourceManager::Dispose(leather);
            if (m_window.m_border == PanelWindow::PlainFrame)
                drawPanelEdge(*m_ground);
        }
        m_ground->Draw(0, 0, w, h, gpWindowManager->screenBitmap, m_window.x, m_window.y, false);
    }

public:
    PanelPainter(PanelWindow& window)
        : widget(0, 0, 0, 0, NO_WIDGET_ID, widget::BORDER), m_window(window), m_ground(NULL) {}
    virtual ~PanelPainter() { delete m_ground; }
    virtual int Main(message& msg)
    {
        return msg.id == MESSAGE_WIDGET && msg.codeX == WIDGET_DRAW ? widget::Main(msg) : 0;
    }
    virtual void zBufferDraw(unsigned short*, int) const {}
    virtual void Draw() const
    {
        if (m_window.m_border == PanelWindow::PlainFrame || m_window.m_border == PanelWindow::ListFrame)
            drawGround();
        for (int i = 0; i < m_window.m_parts.size(); ++i)
            m_window.paint(m_window.m_parts[i], i == m_window.m_pressed &&
                           (m_window.m_pressedKey || i == m_window.m_over));
    }
};

// The last widget: it gets the input before the others, except for a field with the focus.
class PanelListener : public widget {
    PanelWindow& m_window;

public:
    PanelListener(PanelWindow& window) : widget(0, 0, 0, 0, NO_WIDGET_ID, widget::BORDER), m_window(window) {}
    virtual int Main(message& msg)
    {
        return msg.id == MESSAGE_WIDGET ? 0 : m_window.listen(msg);
    }
    virtual void zBufferDraw(unsigned short*, int) const {}
    virtual void Draw() const {}
};

PanelSlider::PanelSlider(PanelWindow& window, int number, bool keys)
    : slider(0, 0, SLIDER_FRAME_SIZE, 4 * SLIDER_FRAME_SIZE, NO_WIDGET_ID, 1, NULL, slider::BROWN, 1, keys),
      m_window(window), name(number) {}

void PanelSlider::place(int left, int top, int h, int rows, int shown)
{
    x = static_cast<short>(left);
    y = static_cast<short>(top);
    height = static_cast<short>(h);
    length = h;
    knobRange = length - knob_start * 3;
    pageSize = max(1, shown);
    numStates = max(1, rows - shown + 1);
    put(currentState);
    enable(numStates > 1);
    // WIDGET_SET_STATUS draws dimmed widgets immediately. While the panel
    // is being built that would paint a disabled slider onto the screen
    // which heroWindow::Open is about to save as the background.
    status |= WIDGET_DRAWN;
}

void PanelSlider::on_state_change() { m_window.scrolled(*this); }

void PanelSlider::dress(const char* picture, const char* track)
{
    if (!havePicture("of a plugin", picture, true))
        return;
    ResourceManager::Dispose(sliderSprite);
    sliderSprite = ResourceManager::GetSprite(picture);
    if (havePicture("of a plugin", track, false))
        m_track = track;
}

void PanelSlider::Draw() const
{
    slider::Draw();
    const ModPicture* track = m_track.empty() ? NULL : ResourceManager::GetModPicture(m_track.c_str());
    if (!track)
        return;
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    track->Draw(screen, parentWindow->x + x, parentWindow->y + y + knob_start, width, length - 2 * knob_start);
    sliderSprite->DrawInterface(SLIDER_KNOB_FRAME, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(), screen,
                                parentWindow->x + x, parentWindow->y + y + knobPos, false);
}

PanelField::PanelField(int x, int y, int w, int h, int length, int color, int id)
    : textEntryWidget(x, y, w, h, length, "", "smalfont.fnt", color, font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                      NULL, 0, id, 0, READ_TYPE_INSET, 0, 0)
{
    type = DISPLAY_TYPE_SCROLLED;
}

bool PanelField::IgnoreKey(message& msg)
{
    if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS)
        return true;
    switch (msg.codeX) {
    case KEYCODE_UP:
    case KEYCODE_DOWN:
    case KEYCODE_PAGE_UP:
    case KEYCODE_PAGE_DOWN:
        // WoG 0x1001727E checks the navigation keys by virtual key.
        // Leave the keypad digits with these scan codes to the edit.
        return textEntryScanCode(msg.codeX) == msg.codeX;
    case KEYCODE_F1:
        return true;
    }
    return textEntryWidget::IgnoreKey(msg);
}

PanelWindow::PanelWindow(int left, int top, int w, int h, bool shadow, Border border)
    : FrameWindow(left, top, w, h, shadow), m_pressed(-1), m_pressedKey(0), m_mouseX(-1), m_mouseY(-1), m_over(-1),
      m_leaving(false), m_result(-1), m_border(border)
{
    if (border == BoxFrame) {
        // ERA_SystemOptionsExtension.era FrameRegion (0x10006430).
        // The edges meet the far corners exactly. The near corners
        // cover the partial tiles, 33 and 39 pixels in System Options.
        leather();
        int pos;
        for (pos = width - 2 * Edge; pos > 0; pos -= Edge) {
            piece(pos, 0, NO_WIDGET_ID, 6);
            piece(pos, height - Edge, NO_WIDGET_ID, 7);
        }
        for (pos = height - 2 * Edge; pos > 0; pos -= Edge) {
            piece(0, pos, NO_WIDGET_ID, 4);
            piece(width - Edge, pos, NO_WIDGET_ID, 5);
        }
        corners(false);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS, FrameWidget,
                         running() ? gpGame->GetLocalPlayerGamePos() : 0);
    }
    append(new PanelPainter(*this));
}

PanelWindow::~PanelWindow()
{
    for (std::map<std::string, CSprite*>::iterator s = m_sprites.begin(); s != m_sprites.end(); ++s)
        ResourceManager::Dispose(s->second);
    for (std::map<std::string, font*>::iterator f = m_fonts.begin(); f != m_fonts.end(); ++f)
        ResourceManager::Dispose(f->second);
}

void PanelWindow::ready() { append(new PanelListener(*this)); }

CSprite* PanelWindow::sprite(const char* name)
{
    const std::map<std::string, CSprite*>::const_iterator found = m_sprites.find(name);
    if (found != m_sprites.end())
        return found->second;
    return m_sprites[name] = havePicture("of a plugin", name, true) ? ResourceManager::GetSprite(name) : NULL;
}

font* PanelWindow::letters(const char* name)
{
    font*& found = m_fonts[name];
    if (!found)
        found = ResourceManager::GetFont(name);
    return found;
}

int PanelWindow::textWidth(const char* name, const std::string& text) { return letters(name)->LineWidth(text.c_str()); }

int PanelWindow::textHeight(const char* name, const std::string& text, int w)
{
    font* used = letters(name);
    return max(1, text.empty() ? 1 : used->LineLength(text.c_str(), max(1, w))) * (used->fs.height + 1);
}

Part& PanelWindow::part(Part::Kind kind, int x, int y, int w, int h)
{
    Part made;
    made.kind = kind;
    made.x = x;
    made.y = y;
    made.w = w;
    made.h = h;
    made.color = font::PRIMARY;
    made.justify = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
    made.letters = "smalfont.fnt";
    made.canvas = NULL;
    made.group = made.frame = made.light = 0;
    made.down = 1;
    made.dim = 2;
    made.glows = made.marked = made.useless = made.atOnce = made.keepHover = false;
    made.action = made.value = 0;
    m_parts.push_back(made);
    return m_parts.back();
}

Part& PanelWindow::outline(int x, int y, int w, int h, int color)
{
    Part& made = part(Part::Outline, x, y, w, h);
    made.color = screenColor(color);
    return made;
}

Part& PanelWindow::strip(int x, int y, int w, int h, const std::string& text, int light)
{
    Part& made = part(Part::Strip, x, y, w, h);
    made.text = text;
    made.light = light;
    return made;
}

Part& PanelWindow::shade(int x, int y, int w, int h, const std::string& text, const char* letters, int color)
{
    Part& made = part(Part::Shade, x, y, w, h);
    made.text = text;
    made.letters = letters;
    made.color = color;
    return made;
}

Part& PanelWindow::label(int x, int y, int w, int h, const std::string& text, const char* letters, int color, unsigned justify)
{
    Part& made = part(Part::Label, x, y, w, h);
    made.text = text;
    made.letters = letters;
    made.color = color;
    made.justify = justify;
    return made;
}

Part& PanelWindow::icon(int x, int y, const char* name, int frame, int group)
{
    const CSprite* used = sprite(name);
    Part& made = part(Part::Icon, x, y, used ? used->GetWidth() : 0, used ? used->GetHeight() : 0);
    made.picture = name;
    made.frame = frame;
    made.group = group;
    return made;
}

Part& PanelWindow::plate(int x, int y, int w, int h, const char* picture)
{
    Part& made = part(Part::Plate, x, y, w, h);
    made.picture = picture;
    return made;
}

Part& PanelWindow::pressable(int x, int y, int w, int h, const char* name, const std::string& text, const char* letters, int color)
{
    Part& made = part(Part::Press, x, y, w, h);
    made.picture = name;
    made.text = text;
    made.letters = letters;
    made.color = color;
    return made;
}

Part& PanelWindow::canvas(int x, int y, const Bitmap16Bit& picture)
{
    Part& made = part(Part::Canvas, x, y, picture.GetWidth(), picture.GetHeight());
    made.canvas = &picture;
    return made;
}

void PanelWindow::paint(const Part& part, bool pressed)
{
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    const int left = x + part.x, top = y + part.y;
    int color = part.color;
    int textX = left, textY = top, textW = part.w, textH = part.h;
    switch (part.kind) {
    case Part::Outline:
        screen->FrameRect(left, top, part.w, part.h, static_cast<unsigned short>(part.color));
        return;
    case Part::Plate:
        if (const ModPicture* picture = ResourceManager::GetModPicture(part.picture.c_str())) {
            picture->Draw(screen, left, top, part.w, part.h);
        } else if (havePicture("of a plugin", part.picture.c_str(), false)) {
            Bitmap816* bitmap = ResourceManager::GetBitmap816(part.picture.c_str());
            bitmap->Draw(0, 0, min(part.w, bitmap->GetWidth()), min(part.h, bitmap->GetHeight()), screen, left, top, false);
            ResourceManager::Dispose(bitmap);
        }
        return;
    case Part::Icon:
    case Part::Press: {
        const CSprite* used = sprite(part.picture.c_str());
        int frame = part.frame;
        if (part.kind == Part::Press) {
            frame = part.useless ? part.dim : pressed ? part.down : part.frame;
            if (used && !used->HasFrame(part.group, frame))
                frame = 0;
        }
        if (used && used->HasFrame(part.group, frame))
            used->Draw(part.group, frame, 0, 0, min(part.w, used->GetWidth()), min(part.h, used->GetHeight()), screen, left,
                       top, false, true);
        // Disabled checks and radio buttons are ordinary dimmed icon widgets in the plugin.
        if (part.kind == Part::Icon && part.useless)
            screen->Darken(left, top, part.w, part.h);
        if (part.useless)
            color += font::DIM_COLOR_OFFSET;
        // As on the buttons of the game: one point to the right while pressed, else one up.
        textX += pressed;
        textY -= !pressed;
        break;
    }
    case Part::Strip:
        if (part.light) {
            selectorBackground(*screen, left, top, part.w, part.h, part.light, m_border != ListFrame);
        } else {
            // CatalogueSection::Redraw shades the inside and the four
            // edges separately. Only the name has a two-pixel margin.
            shiftLight(*screen, left + 1, top + 1, part.w - 2, part.h - 2, -30);
            shiftLight(*screen, left, top, part.w - 1, 1, -50);
            shiftLight(*screen, left, top + 1, 1, part.h - 2, -50);
            shiftLight(*screen, left + 1, top + part.h - 1, part.w - 1, 1, 50);
            shiftLight(*screen, left + part.w - 1, top + 1, 1, part.h - 2, 50);
            textX += 2;
            textW -= 4;
        }
        break;
    case Part::Shade: {
        // CreateTitle (ERA_SystemOptionsExtension.era) uses a fresh
        // piece from the top left of DIBOXBCK for every heading.
        Bitmap816* leather = ResourceManager::GetBitmap816("diboxbck.pcx");
        leather->Draw(0, 0, part.w, part.h, screen, left, top, false);
        ResourceManager::Dispose(leather);
        shiftLight(*screen, left, top, part.w, part.h, -25);
        break;
    }
    case Part::Canvas:
        part.canvas->Draw(0, 0, part.w, part.h, screen, left, top, false);
        break;
    case Part::Label:
        break;
    }
    if (!part.text.empty())
        letters(part.letters)->DrawBoundedString(part.text.c_str(), screen, textX, textY, textW, textH, font::TColor(color),
                                                 part.justify);
    const bool over = m_over >= 0 && &part == &m_parts[m_over];
    const int around = part.kind != Part::Canvas;
    if (part.marked || (part.glows && over))
        screen->FrameRect(left - around, top - around, part.w + 2 * around, part.h + 2 * around,
                          static_cast<unsigned short>(screenColor(FrameColor)));
}

int PanelWindow::partAt(int px, int py) const
{
    for (int i = m_parts.size(); --i >= 0;)
        if ((m_parts[i].action || !m_parts[i].hint.empty()) && m_parts[i].holds(px - x, py - y))
            return i;
    return -1;
}

// DoDialog sends movement straight to the window by default. A press goes to
// the widgets first and can be the first event after a new window opens.
void PanelWindow::pointAt(const message& msg)
{
    m_mouseX = msg.mouseX;
    m_mouseY = msg.mouseY;
    const int over = partAt(m_mouseX, m_mouseY);
    if (over == m_over)
        return;
    // As with a game button, leaving it releases it and entering it presses it again.
    if (!m_pressedKey && m_pressed >= 0 && m_parts[m_pressed].kind == Part::Press) {
        if (m_over == m_pressed)
            releaseSound();
        else if (over == m_pressed)
            clickSound();
    }
    m_over = over;
    hinted(over < 0 ? std::string() : m_parts[over].hint);
    if (status & VISIBLE)
        DrawWindow(true);
}

void PanelWindow::press(int chosen)
{
    if (chosen < 0 || chosen >= m_parts.size() || m_parts[chosen].useless || !m_parts[chosen].action)
        return;
    // The window may write its parts anew while it acts.
    const int action = m_parts[chosen].action, value = m_parts[chosen].value;
    act(action, value);
}

int PanelWindow::listen(message& msg)
{
    int i;
    switch (msg.id) {
    case MESSAGE_NONE: {
        const int steps = takeWheel();
        if (steps)
            turned(steps);
        waited();
        return m_leaving ? finish(msg, m_result) : 0;
    }
    case MESSAGE_LEFT_BUTTON_DOWN: {
        const int hit = partAt(msg.mouseX, msg.mouseY);
        const bool keepHover = hit >= 0 && m_parts[hit].keepHover;
        if (!keepHover)
            pointAt(msg);
        clicked(msg.mouseX - x, msg.mouseY - y);
        // Changing focus in clicked() can rebuild the list of parts.
        const int chosen = keepHover ? partAt(msg.mouseX, msg.mouseY) : m_over;
        if (chosen < 0 || m_parts[chosen].useless || !m_parts[chosen].action)
            return m_leaving ? finish(msg, m_result) : 0;
        if (m_parts[chosen].kind == Part::Press)
            clickSound();
        if (m_parts[chosen].atOnce) {
            press(chosen);
        } else {
            m_pressed = chosen;
            m_pressedKey = 0;
            DrawWindow(true);
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_UP: {
        const int chosen = m_pressedKey ? -1 : m_pressed;
        if (chosen < 0)
            return 0;
        pointAt(msg);
        m_pressed = -1;
        DrawWindow(true);
        if (m_over == chosen && m_parts[chosen].kind == Part::Press)
            releaseSound();
        if (m_over == chosen)
            press(chosen);
        break;
    }
    case MESSAGE_RIGHT_BUTTON_DOWN: {
        const int chosen = partAt(msg.mouseX, msg.mouseY);
        if (chosen < 0 || !m_parts[chosen].action)
            return 0;
        // A popup saves the previous status line behind it. Give the
        // right click its target now, and paint the new hint afterwards
        // unless the window changed its selection while explaining it.
        const int before = m_over;
        m_over = chosen;
        explain(m_parts[chosen].action, m_parts[chosen].value);
        if (m_over == chosen) {
            m_over = before;
            pointAt(msg);
        }
        break;
    }
    case MESSAGE_KEY_DOWN:
        if (typed(msg.codeX, msg.qualifier))
            break;
        for (i = 0; i < m_parts.size(); ++i) {
            const std::vector<int>& keys = m_parts[i].keys;
            if (m_parts[i].useless || m_pressed >= 0 || std::find(keys.begin(), keys.end(), msg.codeX) == keys.end())
                continue;
            m_pressed = i;
            m_pressedKey = msg.codeX;
            clickSound();
            DrawWindow(true);
            return MESSAGE_DISPATCH_CONSUME;
        }
        return 0;
    case MESSAGE_KEY_UP: {
        if (!m_pressedKey || msg.codeX != m_pressedKey)
            return 0;
        const int chosen = m_pressed;
        m_pressed = -1;
        m_pressedKey = 0;
        DrawWindow(true);
        releaseSound();
        press(chosen);
        break;
    }
    default:
        return 0;
    }
    return m_leaving ? finish(msg, m_result) : MESSAGE_DISPATCH_CONSUME;
}

int PanelWindow::handle_message(message& msg)
{
    if (msg.id == MESSAGE_MOUSE_MOVE && !m_leaving)
        pointAt(msg);
    if (msg.id == MESSAGE_WIDGET && !m_leaving)
        told(msg);
    return m_leaving ? finish(msg, m_result) : FrameWindow::handle_message(msg);
}

void PanelWindow::rebuild()
{
    m_parts.clear();
    m_pressed = -1;
    m_pressedKey = 0;
    build();
    m_over = partAt(m_mouseX, m_mouseY);
    hinted(m_over < 0 ? std::string() : m_parts[m_over].hint);
}

void PanelWindow::refresh()
{
    rebuild();
    if (status & VISIBLE)
        DrawWindow(true);
}

void PanelWindow::leave(int result)
{
    m_leaving = true;
    m_result = result;
}

int PanelWindow::run()
{
    m_leaving = false;
    m_result = -1;
    takeWheel();
    refresh();
    show();
    return m_result;
}

void PanelWindow::hold()
{
    refresh();
    gpWindowManager->DoQuickView(this);
}

namespace {
//   (x,y) +-----------------+--+   rows of "rowHeight", one each "pitch"; the frame is
//         | [ row         ] |/\|   around the one under the mouse or chosen with the keys
//         | [ row         ] |  |   a slider only if there are more than ten
//         +-----------------+--+
class ListWindow : public PanelWindow {
    enum { Choose = 1, List = 1, Most = 10 };
    const RowList& m_list;
    PanelSlider* m_slider;
    int m_row;          // what Enter will choose
    int m_framed;       // under the pointer or selected with the keyboard

    static int shown(const RowList& list) { return min(int(Most), list.rows.size()); }
    static int heightOf(const RowList& list) { return (shown(list) - 1) * list.pitch() + list.rowHeight(); }
    static int topOf(const RowList& list)
    {
        const int h = heightOf(list);
        return list.y + h <= SCREEN_HEIGHT ? list.y : max(0, list.above - h);
    }

protected:
    virtual void build()
    {
        const int count = shown(m_list);
        const bool scrolls = m_list.rows.size() > count;
        const int w = width - (scrolls ? SLIDER_FRAME_SIZE : 0);
        if (scrolls)
            m_slider->place(w, 0, height, m_list.rows.size(), count);
        else
            m_slider->set_visible(false);
        for (int i = 0; i < count; ++i) {
            const int row = m_slider->currentState + i;
            Part& item = strip(0, i * m_list.pitch(), w, m_list.rowHeight(), m_list.rows[row], 50);
            item.useless = row == m_list.disabled;
            item.does(Choose, row).atOnce = true;
        }
        if (m_framed >= 0 && m_framed + m_slider->currentState != m_list.disabled)
            outline(0, m_framed * m_list.pitch(), w, m_list.rowHeight());
    }
    virtual void act(int, int row)
    {
        if (row != m_list.disabled)
            leave(row);
    }
    virtual void clicked(int px, int py)
    {
        const int rowWidth = width - (m_list.rows.size() > Most ? SLIDER_FRAME_SIZE : 0);
        if (px < 0 || py < 0 || px >= width || py >= height ||
            (px < rowWidth && py % m_list.pitch() >= m_list.rowHeight()))
            leave(-1);
    }
    // The scrollbar hears the release first. ModListDlg::DialogProc
    // (0x1003a390) and ChoiceListDlg::DialogProc (0x10025990) then
    // keep the newly selected row in the scrolled part of the list.
    void keyUp(int code)
    {
        const int last = m_list.rows.size() - 1;
        const int before = m_row;
        switch (code) {
        case KEYCODE_ESCAPE: leave(-1); return;
        case KEYCODE_ENTER: act(Choose, m_row); return;
        case KEYCODE_UP: m_row = max(0, m_row - 1); break;
        case KEYCODE_DOWN: m_row = min(last, m_row + 1); break;
        case KEYCODE_HOME:
        case KEYCODE_END:
            if (m_list.kind != RowList::Mods)
                return;
            m_row = code == KEYCODE_HOME ? 0 : last;
            break;
        default: return;
        }
        // ModListDlg::DialogProc skips the open document in either direction.
        if (m_row == m_list.disabled) {
            m_row += code == KEYCODE_HOME || code == KEYCODE_DOWN ? 1 : -1;
            if (m_row < 0 || m_row > last)
                m_row = before;
        }
        const int count = shown(m_list);
        if (m_row < m_slider->currentState)
            m_slider->put(m_row);
        else if (m_row >= m_slider->currentState + count)
            m_slider->put(m_row - count + 1);
        m_framed = m_row == m_list.disabled ? -1 : m_row - m_slider->currentState;
        refresh();
    }

public:
    ListWindow(const RowList& list)
        : PanelWindow(max(0, min(list.x, SCREEN_WIDTH - list.w)), topOf(list), list.w, heightOf(list), false, ListFrame),
          m_list(list), m_row(max(0, list.current)), m_framed(-1)
    {
        append(m_slider = new PanelSlider(*this, List, true));
        append(new coloredBorderFrame(0, 0, width, height, NO_WIDGET_ID, screenColor(FrameColor), widget::COLORED_BORDER));
        ready();
        const int count = shown(list);
        m_slider->place(0, 0, height, list.rows.size(), count);
        m_slider->put(m_row - count + 1);
    }
    virtual int handle_message(message& msg)
    {
        if (msg.id == MESSAGE_KEY_UP)
            keyUp(msg.codeX);
        // A right press outside the rows dismisses the dropdown.
        if (msg.id == MESSAGE_RIGHT_BUTTON_DOWN)
            leave(-1);
        const int result = PanelWindow::handle_message(msg);
        if (msg.id == MESSAGE_MOUSE_MOVE) {
            const Part* item = partUnderMouse();
            const int framed = item && !item->useless ? item->value - m_slider->currentState : -1;
            if (framed != m_framed) {
                m_framed = framed;
                if (framed >= 0)
                    m_row = item->value;
                refresh();
            }
        }
        return result;
    }
};
}

int chooseRow(const RowList& list)
{
    if (list.rows.empty())
        return -1;
    ListWindow window(list);
    return window.run();
}
}
