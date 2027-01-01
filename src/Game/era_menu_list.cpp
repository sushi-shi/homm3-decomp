#include "platform.h"
#include "includes.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "button.h"
#include "era.h"
#include "era_frame.h"
#include "era_generation.h"
#include "era_help.h"
#include "era_language.h"
#include "era_language_window.h"
#include "era_menu_list.h"
#include "era_options_window.h"
#include "era_panels.h"
#include "era_pixels.h"
#include "era_system_options.h"
#include "era_wallpaper.h"
#include "era_window.h"
#include "bridge.h"
#include "expansion.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "smackmgr.h"
#include "textscroller.h"
#include "textwdgt.h"

#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

// Interface_MainMenuAPI.era: the list of buttons in the menus and the notifications of
// the mods below it.
//
//   (0,0)
//     +------------------+                 ground 182 x (28 * entries + 6), a frame of
//     | [ Hide        ]  |                 two lines and the leather of the windows
//     | [ ...         ]  |                 buttons 174 x 26 from (4,4), one each 28
//     +------------------+
//       +-------------+----+-------+----+-+
//       | title       | <  | 1 / 2 |  > | |    panel 500 x 390 from (20,178)
//       +-------------+----+-------+----+ |
//       |   +---------------------------+ |
//       |   |    name of the message    | |
//       |   | ------------------------- | |
//       |   | text                      | |
//       |   +---------------------------+ |
//       |   [ Hide All  ]   [   Hide    ] |
//       +---------------------------------+
//
// The original has a picture as the background of its menus. Here a video plays below the
// list, and it copies only the points that changed. So the list keeps the part of the video
// that it covers, gives it back before the next frame and takes it again after it.
namespace Era {
namespace {

enum {
    FirstId = 9300, ListGroundId = FirstId, PanelGroundId, PreviousId, NextId, HideOneId, HideAllId,
    CounterId, NameId, UnderlineId, PanelPartId, FirstEntryId = 9320, LastId = 9399,
    ListWidth = 182, Pitch = 28, Border = 4, EntryWidth = 174, EntryHeight = 26,
    PanelX = 20, PanelY = 178, PanelWidth = 500, PanelHeight = 390,
    TextX = PanelX + 25, TextY = PanelY + 56, TextWidth = PanelWidth - 50, TextHeight = PanelHeight - 118
};

int gold() { return screenColor(232, 212, 120); }
int dullGold() { return screenColor(165, 142, 66); }

const char EntrySprite[] = "ecptsml0.def";

// 0x10014c40: one point of each 6 x 6, the mean of seven of them in both directions, drawn
// large again with 42 percent of its light.
void blur(const Bitmap16Bit& from, Bitmap16Bit& to)
{
    enum { Step = 6, Reach = 3 };
    const int w = to.GetWidth(), h = to.GetHeight();
    const int columns = (w + Step - 1) / Step, rows = (h + Step - 1) / Step;
    std::vector<Rgb> points(columns * rows), across(columns * rows), means(columns * rows);
    int x, y, k;
    for (y = 0; y < rows; ++y)
        for (x = 0; x < columns; ++x)
            points[y * columns + x] = splitColor(*from.GetMap(min(x * Step + Reach, w - 1), min(y * Step + Reach, h - 1)));
    for (int pass = 0; pass < 2; ++pass) {
        const std::vector<Rgb>& source = pass ? across : points;
        std::vector<Rgb>& target = pass ? means : across;
        for (y = 0; y < rows; ++y)
            for (x = 0; x < columns; ++x) {
                Rgb sum = { 0, 0, 0 };
                for (k = -Reach; k <= Reach; ++k) {
                    const int column = pass ? x : max(0, min(columns - 1, x + k));
                    const int row = pass ? max(0, min(rows - 1, y + k)) : y;
                    const Rgb& c = source[row * columns + column];
                    sum.red += c.red;
                    sum.green += c.green;
                    sum.blue += c.blue;
                }
                sum.red /= 2 * Reach + 1;
                sum.green /= 2 * Reach + 1;
                sum.blue /= 2 * Reach + 1;
                target[y * columns + x] = sum;
            }
    }
    for (y = 0; y < h; ++y)
        for (x = 0; x < w; ++x) {
            const int down = y * (rows - 1) * 256 / max(1, h - 1), right = x * (columns - 1) * 256 / max(1, w - 1);
            const int row = down >> 8, column = right >> 8, v = down & 255, u = right & 255;
            const int below = min(row + 1, rows - 1), beside = min(column + 1, columns - 1);
            const Rgb& a = means[row * columns + column];
            const Rgb& b = means[row * columns + beside];
            const Rgb& c = means[below * columns + column];
            const Rgb& d = means[below * columns + beside];
#define MIX(part) ((((a.part * (256 - u) + b.part * u) * (256 - v) + (c.part * (256 - u) + d.part * u) * v) >> 16) * 42 / 100 + 6)
            *to.GetMap(x, y) = static_cast<unsigned short>(screenColor(MIX(red), MIX(green), MIX(blue)));
#undef MIX
        }
}

// A part of the menu that lies over the video.
class Ground : public widget {
    // The video below. It is there from the first drawing until the next frame.
    mutable Bitmap16Bit m_below;
    mutable bool m_held;

protected:
    const Bitmap16Bit& below() const { return m_below; }
    virtual void paint() const = 0;

public:
    Ground(int x, int y, int w, int h, int id)
        : widget(x, y, w, h, id, widget::BORDER), m_below(w, h), m_held(false) {}
    virtual ~Ground() { lift(); }
    // Gives the video its part of the screen back.
    void lift()
    {
        if (m_held)
            m_below.Draw(0, 0, width, height, gpWindowManager->screenBitmap, x, y, false);
        m_held = false;
    }
    virtual void Draw() const
    {
        if (!m_held) {
            // The notification panel samples the bare wallpaper on its
            // first appearance as well as when reopened. Its top cuts off
            // the shadow of the logo. Keep that same backdrop for lift().
            if (id == PanelGroundId)
                drawMenuBack(x, y, width, height);
            m_below.Grab(gpWindowManager->screenBitmap, x, y);
        }
        m_held = true;
        paint();
    }
    virtual int Main(message& msg) { return widget::Main(msg); }
    virtual void zBufferDraw(unsigned short*, int) const {}
};

class ListGround : public Ground {
    Bitmap16Bit m_background;
    virtual void paint() const
    {
        m_background.Draw(0, 0, width, height, gpWindowManager->screenBitmap, x, y, false);
    }

public:
    ListGround(int h)
        : Ground(0, 0, ListWidth, h, ListGroundId), m_background(ListWidth, h)
    {
        Bitmap816* leather = ResourceManager::GetBitmap816("diboxbck.pcx");
        leather->Draw(0, 0, width, height, &m_background, 0, 0, false);
        ResourceManager::Dispose(leather);

        drawPanelEdge(m_background);    // Interface_MainMenuAPI.era 0x100043E0
    }
};

class PanelGround : public Ground {
    mutable Bitmap16Bit m_shade;
    mutable bool m_shaded;
    type_text_scroller* m_text;
    virtual void paint() const
    {
        if (!m_shaded)
            shadeAgain();
        m_shade.Draw(0, 0, width, height, gpWindowManager->screenBitmap, x, y, false);
    }
    void shadeAgain() const
    {
        m_shaded = true;
        blur(below(), m_shade);
        shiftLight(m_shade, TextX - x, TextY - y, TextWidth, TextHeight, -35);
        m_shade.FrameRect(TextX - x, TextY - y, TextWidth, TextHeight, gold());
        // The text takes its background from the screen when it is drawn first, which may be
        // while the panel is hidden.
        delete m_text->m_background;
        m_text->m_background = new Bitmap16Bit(m_text->width, m_text->height);
        m_text->m_background->Grab(&m_shade, m_text->x - x, m_text->y - y);
    }

public:
    PanelGround(type_text_scroller* text)
        : Ground(PanelX, PanelY, PanelWidth, PanelHeight, PanelGroundId), m_shade(PanelWidth, PanelHeight),
          m_shaded(false), m_text(text) {}
    // The panel takes its picture from what lies below it when it opens.
    void renew() { m_shaded = false; }
    const Bitmap16Bit& shade() const { return m_shade; }
};

// A button without a picture: the panel below it, darker while it is pressed or useless.
class ShadeButton : public button {
    const PanelGround& m_ground;
    std::string m_caption;
    font* m_font;

public:
    ShadeButton(int x, int y, int w, int h, int id, const char* sprite, const PanelGround& ground, const char* caption)
        : button(x, y, w, h, id, sprite), m_ground(ground), m_caption(richText(caption)),
          m_font(ResourceManager::GetFont(id == PreviousId || id == NextId ? "bigfont.fnt" : "medfont.fnt")) {}
    virtual ~ShadeButton() { ResourceManager::Dispose(m_font); }
    void caption(const char* line) { m_caption = richText(line); }
    virtual void Draw() const
    {
        if (!(status & WIDGET_DRAWN))
            return;
        const bool pressed = (status & WIDGET_SELECTED) != 0, useless = (status & WIDGET_DISABLED) != 0;
        const bool arrow = id == PreviousId || id == NextId;
        Bitmap16Bit face(width, height);
        face.Grab(&m_ground.shade(), x - m_ground.x, y - m_ground.y);
        if (pressed || useless)
            shiftLight(face, 0, 0, width, height, pressed ? -20 : -45);
        shiftLight(face, 1, 1, width - 2, 1, 50);
        shiftLight(face, 1, 2, 1, height - 4, 50);
        // The original shades only the bottom edge. At the right the
        // unshaded face reaches the gold frame.
        shiftLight(face, 2, height - 2, width - 3, 1, -50);
        face.FrameRect(0, 0, width, height, gold());
        m_font->DrawBoundedString(m_caption.c_str(), &face, pressed, pressed, width, height - 1,
                                  arrow && !useless ? font::HEADING : font::PRIMARY,
                                  font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        face.Draw(0, 0, width, height, gpWindowManager->screenBitmap, parentWindow->x + x, parentWindow->y + y, false);
    }
};

struct Note {
    std::string mod, place;
    std::string name, text, link;
    char key[40];
    bool hidden;

    // ReloadDescription keeps the current page and visibility but records future
    // dismissals against the text of the new language.
    void translate(const char* description)
    {
        text = description;
        const char* title = findModText(place + ".name");
        const char* url = findModText(place + ".url");
        name = title && *title ? title : mod.c_str();
        link = url ? url : "";
        unsigned hash = 0x811c9dc5;
        for (int c = 0; c < text.size(); ++c)
            hash = (hash ^ static_cast<unsigned char>(text[c])) * 0x1000193;
        sprintf(key, "MainMenu.Notification.%08X", hash);
    }
};

struct Entry {
    int places;
    const char* text;     // its place in the texts of the mods
    void (*open)();
    const char* help;     // for the right button. Without it that one opens the entry too
};

void hideList();
void openLanguages();
void switchPanel();

// In the order of the original: "main_menu_api_widget_hide" is the first, the notifications
// have the flag for the end (0x20), the others stand as their plugins register them.
const Entry g_entries[] = {
    { MainMenuPlace | NewGamePlace | LoadGamePlace | CampaignPlace, "era.main_menu.widgets.visibility_toggle.text", hideList, NULL },
    { MainMenuPlace | NewGamePlace | LoadGamePlace | CampaignPlace, "era.locale.dlg.buttonName", openLanguages, NULL },
    { MainMenuPlace | NewGamePlace | LoadGamePlace | CampaignPlace, "era.opt.mainMenuButton.name", menuOptions,
      "era.opt.mainMenuButton.hint" },
    { MainMenuPlace | NewGamePlace | LoadGamePlace | CampaignPlace, "help.ui.menu_button", helpWindow, NULL },
    { MainMenuPlace | NewGamePlace | LoadGamePlace | CampaignPlace, NULL, showRuleBook, NULL },
    // RMG_CustomizeObjectProperties.era 0x1003E69B registers this last in New Game (0x22).
    { NewGamePlace, "RMG.text.title", generationSettings, NULL },
    { MainMenuPlace, "era.notifications.panel.button", switchPanel, NULL }
};

class MenuList {
    heroWindow* m_window;
    std::vector<widget*> m_parts, m_panelParts;
    std::vector<const Entry*> m_entries;
    std::vector<Note> m_notes;
    ListGround* m_list;
    PanelGround* m_panel;
    textWidget* m_title;
    textWidget* m_name;
    textWidget* m_counter;
    coloredBorderFrame* m_underline;
    type_text_scroller* m_text;
    ShadeButton* m_previous;
    ShadeButton* m_next;
    ShadeButton* m_hideOne;
    ShadeButton* m_hideAll;
    unsigned m_note;      // the one on the panel
    bool m_listShown, m_panelShown, m_linkPointer;

    void add(widget* item, bool panel)
    {
        m_window->Widgets.push_back(item);
        m_window->AddWidget(item, APPEND_PRIORITY);
        (panel ? m_panelParts : m_parts).push_back(item);
    }

    void outline(const widget& around)
    {
        add(new coloredBorderFrame(around.x - 1, around.y - 1, around.width + 2, around.height + 2, PanelPartId, gold(),
                                   widget::COLORED_BORDER), true);
    }

    static void show(const std::vector<widget*>& parts, bool shown)
    {
        for (int i = 0; i < parts.size(); ++i)
            parts[i]->send_message(shown ? widget::WIDGET_SET_STATUS : widget::WIDGET_CLEAR_STATUS,
                                   widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    }

    void readNotes();
    void translate();
    void addPanel();
    std::string caption(const Entry& entry) const
    {
        if (entry.open == showRuleBook)
            return ruleBookTitle();
        return richText(entry.open == openLanguages ? languageCaption() : fillText(modText(entry.text), numberText(m_notes.size())));
    }
    std::vector<unsigned> waiting() const
    {
        std::vector<unsigned> result;
        for (unsigned i = 0; i < m_notes.size(); ++i)
            if (!m_notes[i].hidden)
                result.push_back(i);
        return result;
    }
    void setNote(unsigned place);
    void turn(int step);
    void hideNote(bool all);
    bool overLink(const message& msg) const;
    void linkPointer(bool on);
    void draw();

public:
    MenuList(heroWindow* window, int place);
    ~MenuList() { linkPointer(false); }
    heroWindow* window() const { return m_window; }
    void lift()
    {
        if (m_panel)
            m_panel->lift();
        m_list->lift();
    }
    void lower() { draw(); }
    void dismiss()
    {
        lift();
        // Closing the game-type menu clears the list to its wallpaper.
        // The next popup (Multiplayer) covers only part of that rectangle.
        // Hiding the list with key 1 instead leaves the logo underneath.
        if (m_listShown)
            drawMenuBack(m_list->x, m_list->y, m_list->width, m_list->height);
    }
    void hide();
    void showPanel(bool shown, bool all);
    bool panelShown() const { return m_panelShown; }
    void listLanguages();
    bool input(const message& msg);
};

// The list of the window that opened last. Its first part deletes it.
MenuList* g_list;
bool g_lifted;

void MenuList::readNotes()
{
    enum { MostNotes = 5 };
    std::vector<std::string> mods = installedMods();
    for (int m = 0; m < mods.size(); ++m) {
        std::string mod = mods[m];
        _strlwr(&mod[0]);
        for (int i = -1; i < MostNotes; ++i) {
            char number[12] = "";
            if (i >= 0)
                sprintf(number, ".%d", i);
            const std::string place = "era." + mod + ".notification" + number;
            const char* text = findModText(place + ".text");
            if (!text && i >= 0)
                break;
            if (!text || !*text)
                continue;
            Note note;
            note.place = place;
            note.mod = mod;
            note.translate(text);
            note.hidden = keptNumber(note.key, false) != 0;
            m_notes.push_back(note);
            if (i < 0)
                break;
        }
    }
}

void MenuList::addPanel()
{
    m_text = new type_text_scroller("", TextX + 20, TextY + 46, TextWidth - 36, TextHeight - 61, "medfont.fnt",
                                    font::PRIMARY, slider::BROWN);
    m_panel = new PanelGround(m_text);
    add(m_panel, true);
    add(new coloredBorderFrame(PanelX, PanelY, PanelWidth, PanelHeight, PanelPartId, dullGold(), widget::COLORED_BORDER), true);
    // The panel's inner border is brighter than those of the controls (0x10016304).
    add(new coloredBorderFrame(PanelX + 1, PanelY + 1, PanelWidth - 2, PanelHeight - 2, PanelPartId, screenColor(0xf6ef),
                               widget::COLORED_BORDER), true);
    m_title = new textWidget(PanelX + 2, PanelY + 2, PanelWidth - 172, 40,
                             richText(modText("era.notifications.panel.title")).c_str(), "bigfont.fnt",
                             font::PRIMARY, PanelPartId, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    outline(*m_title);
    add(m_title, true);
    m_previous = new ShadeButton(PanelX + 339, PanelY + 6, 34, 32, PreviousId, "ntf_left.def", *m_panel, "<");
    outline(*m_previous);
    add(m_previous, true);
    m_next = new ShadeButton(PanelX + 439, PanelY + 6, 34, 32, NextId, "ntf_rght.def", *m_panel, ">");
    outline(*m_next);
    add(m_next, true);
    m_counter = new textWidget(PanelX + 376, PanelY + 2, 60, 40, "", "bigfont.fnt", font::PRIMARY, CounterId,
                               font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    add(m_counter, true);
    m_hideOne = new ShadeButton(PanelX + 265, PanelY + 338, 208, 39, HideOneId, "ntf_hide.def", *m_panel,
                                modText("era.notifications.panel.hide_one"));
    outline(*m_hideOne);
    add(m_hideOne, true);
    m_hideAll = new ShadeButton(PanelX + 27, PanelY + 338, 208, 39, HideAllId, "ntf_hdal.def", *m_panel,
                                modText("era.notifications.panel.hide_all"));
    outline(*m_hideAll);
    add(m_hideAll, true);
    m_name = new textWidget(TextX + 10, TextY + 12, TextWidth - 20, 20, "", "medfont.fnt", font::PRIMARY, NameId,
                            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    add(m_name, true);
    m_underline = new coloredBorderFrame(TextX + 10, TextY + 30, 1, 1, UnderlineId, screenColor(0, 170, 255), widget::COLORED_BORDER);
    add(m_underline, true);
    add(new coloredBorderFrame(TextX + 20, TextY + 36, TextWidth - 36, 1, PanelPartId, gold(), widget::COLORED_BORDER), true);
    add(m_text, true);
}

MenuList::MenuList(heroWindow* window, int place)
    : m_window(window), m_list(NULL), m_panel(NULL), m_title(NULL), m_name(NULL), m_counter(NULL), m_underline(NULL), m_text(NULL),
      m_previous(NULL), m_next(NULL), m_hideOne(NULL), m_hideAll(NULL), m_note(0), m_listShown(true), m_panelShown(false),
      m_linkPointer(false)
{
    int i;
    for (i = 0; i < sizeof(g_entries) / sizeof(g_entries[0]); ++i)
        if ((g_entries[i].places & place) && (g_entries[i].open != generationSettings ||
            (generationEnabled() && ResourceManager::PointToSpriteResource("RMG_chbx.def"))))
            m_entries.push_back(&g_entries[i]);
    m_list = new ListGround(m_entries.size() * Pitch + 2 * Border - (Pitch - EntryHeight));
    add(m_list, false);
    if (place == MainMenuPlace)
        readNotes();
    for (i = 0; i < m_entries.size(); ++i) {
        // The first ten have the keys 1 to 0.
        textButton* item = new textButton(Border, Border + i * Pitch, EntryWidth, EntryHeight, FirstEntryId + i,
                                          EntrySprite, caption(*m_entries[i]).c_str(), "medfont.fnt", button::eButtonNormal,
                                          button::eButtonSelected, false, i < 10 ? KEYCODE_1 + i : CatalogKeyNone,
                                          widget::BUTTON,
                                          font::PRIMARY);
        // The menus mark the button under the mouse and know only their own when they take the mark away.
        item->set_highlighted_frame(button::eButtonNormal);
        add(item, false);
    }
    if (m_notes.empty())
        return;
    addPanel();
    show(m_panelParts, false);
    showPanel(true, false);
}

void MenuList::draw()
{
    message msg;
    memset(&msg, 0, sizeof(msg));
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_DRAW;
    for (widget* part = m_list; part; part = part->nextWidget) {
        message copy = msg;
        part->Main(copy);
    }
}

// The list is there again when the menu opens the next time.
void MenuList::hide()
{
    m_list->lift();
    m_listShown = false;
    show(m_parts, false);
    gpWindowManager->UpdateScreen(m_list->x, m_list->y, m_list->width, m_list->height);
}

void MenuList::setNote(unsigned place)
{
    const std::vector<unsigned> notes = waiting();
    if (notes.empty())
        return;
    place = min(int(place), notes.size() - 1);
    m_note = notes[place];
    const Note& note = m_notes[m_note];
    char counter[40];
    sprintf(counter, "%d / %d", place + 1, notes.size());
    m_counter->SetText(counter);
    const std::string name = richText(note.name);
    m_name->SetText(name.c_str());
    font* letters = ResourceManager::GetFont("medfont.fnt");
    // 0x10017442 leaves a pixel at each end of the clickable underline.
    const int w = min(letters->LineWidth(name.c_str()) + 2, TextWidth - 20);
    ResourceManager::Dispose(letters);
    m_underline->x = TextX + 10 + (TextWidth - 20 - w) / 2;
    m_underline->width = w;
    m_text->set_text(richText(note.text).c_str());
    m_previous->enable(place > 0);
    m_next->enable(place + 1 < notes.size());
}

// "all" brings the hidden ones back until the menu opens again.
void MenuList::showPanel(bool shown, bool all)
{
    if (m_notes.empty() || shown == m_panelShown)
        return;
    if (shown && all)
        for (int i = 0; i < m_notes.size(); ++i)
            m_notes[i].hidden = false;
    if (shown && waiting().empty())
        return;
    m_panelShown = shown;
    if (!shown) {
        linkPointer(false);
        m_panel->lift();
        show(m_panelParts, false);
    } else {
        m_panel->renew();
        show(m_panelParts, true);
        setNote(all ? m_note : 0);
    }
}

void MenuList::turn(int step)
{
    const std::vector<unsigned> notes = waiting();
    for (unsigned i = 0; i < notes.size(); ++i)
        if (notes[i] == m_note && i + step < notes.size()) {
            setNote(i + step);
            return;
        }
}

// A hidden one stays hidden until its text changes: its number comes from the text.
void MenuList::hideNote(bool all)
{
    unsigned place = 0;
    for (unsigned i = 0; i < m_notes.size(); ++i) {
        if (i < m_note && !m_notes[i].hidden)
            ++place;
        if (all || i == m_note) {
            m_notes[i].hidden = true;
            keepNumber(m_notes[i].key, true);
        }
    }
    if (waiting().empty()) {
        // ProcessPanel (0x10017eb0) forgets the current page only
        // for Hide All. The last individual dismissal keeps its place.
        if (all)
            m_note = 0;
        showPanel(false, false);
    } else
        setNote(place);
}

// IsLinkHovered (0x10017e00) uses the name's widget, which in the original
// is as wide as the underline, with the height of the whole name.
bool MenuList::overLink(const message& msg) const
{
    if (!m_panelShown || m_notes[m_note].link.empty())
        return false;
    const int left = m_window->x + m_underline->x;
    const int top = m_window->y + m_name->y;
    return msg.mouseX >= left && msg.mouseX < left + m_underline->width &&
           msg.mouseY >= top && msg.mouseY < top + m_name->height;
}

void MenuList::linkPointer(bool on)
{
    // DlgMainMenu_Proc (0x10003610) requests the fourth pointer from
    // era_InterfaceAssets.pac. Complete's crdeflt.DEF has only three.
    enum { Link = 3 };
    if (!gpMouseManager || on == m_linkPointer)
        return;
    if (on) {
        CSprite* pointers = ResourceManager::GetSprite("crdeflt.def");
        const bool available = pointers && pointers->HasFrame(0, Link);
        ResourceManager::Dispose(pointers);
        if (!available)
            return;
        gpMouseManager->SetPointer(Link, mouseManager::DEFAULT_SET);
    } else if (gpMouseManager->GetSet() == mouseManager::DEFAULT_SET && gpMouseManager->GetFrame() == Link)
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
    m_linkPointer = on;
}

bool MenuList::input(const message& msg)
{
    if (msg.id == MESSAGE_MOUSE_MOVE)
        linkPointer(overLink(msg));
    if (msg.id != MESSAGE_WIDGET || msg.codeY < FirstId || msg.codeY > LastId)
        return false;
    // textWidget turns the press into WIDGET_SELECT before the menu sees it.
    if (msg.codeY == NameId && msg.codeX == widget::WIDGET_SELECT) {
        if (overLink(msg)) {
            clickSound();
            followLink(m_notes[m_note].link, "The notification \"" + m_notes[m_note].name + "\"");
        }
        return true;
    }
    const unsigned entry = msg.codeY - FirstEntryId;
    const bool left = msg.codeX == widget::WIDGET_DESELECT;
    if (entry < m_entries.size()) {
        // Notifications and the rule book open only on a left click.
        const Entry& chosen = *m_entries[entry];
        const bool right = msg.codeX == widget::WIDGET_RIGHT_SELECT;
        if (right && chosen.help)
            showPopup(modText(chosen.help));
        else if (left || (right && chosen.open != switchPanel && chosen.open != showRuleBook)) {
            const std::string language = modLanguage();
            chosen.open();
            if (modLanguage() != language) {
                translate();
                if (chosen.open == openLanguages) {
                    draw();
                    offerLanguageRestart();
                }
            }
        }
    } else if (left) {
        switch (msg.codeY) {
        case PreviousId: turn(-1); break;
        case NextId: turn(1); break;
        case HideOneId: hideNote(false); break;
        case HideAllId: hideNote(true); break;
        }
    }
    return true;
}

void MenuList::listLanguages()
{
    unsigned i = 0;
    while (m_entries[i]->open != openLanguages)
        ++i;
    LanguageEntry entry = { m_window->x + Border, m_window->y + Border + int(i) * Pitch, EntryWidth, EntryHeight, EntrySprite, true };
    chooseLanguage(entry);
}

// Both Language and System Options can change the language while the menu is open.
void MenuList::translate()
{
    unsigned i;
    for (i = 0; i < m_entries.size(); ++i)
        static_cast<textButton*>(m_window->GetWidget(FirstEntryId + i))->SetText(caption(*m_entries[i]).c_str());
    if (!m_panel)
        return;
    m_title->SetText(richText(modText("era.notifications.panel.title")).c_str());
    m_hideOne->caption(modText("era.notifications.panel.hide_one"));
    m_hideAll->caption(modText("era.notifications.panel.hide_all"));
    for (i = 0; i < m_notes.size(); ++i) {
        const char* description = findModText(m_notes[i].place + ".text");
        if (description && *description)
            m_notes[i].translate(description);
    }
    if (m_panelShown)
        turn(0);
}

void hideList() { g_list->hide(); }
void openLanguages() { g_list->listLanguages(); }
void switchPanel() { g_list->showPanel(!g_list->panelShown(), true); }

}

static int openWithSystem(const char* target)
{
    return reinterpret_cast<int>(ShellExecuteA(hwndApp, "open", target, NULL, NULL, SW_SHOWNORMAL));
}
LinkOpener linkOpener = openWithSystem;

// The path below a folder "Mods", with nothing in it that leads out again.
static bool insideMods(const std::string& path)
{
    char mods[MAX_PATH];
    char* name;
    const char* roots[] = { ".", ResourceManager::ExpansionDirectory() };
    for (int i = 0; i < 2; ++i) {
        if (!roots[i])
            continue;
        const DWORD size = GetFullPathNameA((std::string(roots[i]) + "\\Mods\\").c_str(), sizeof(mods), mods, &name);
        if (size && size < sizeof(mods) && !_strnicmp(path.c_str(), mods, size))
            return true;
    }
    return false;
}

LinkKind linkTarget(const std::string& link, std::string& target)
{
    // The question shows the address as it is: a brace would be a colour, and a character
    // outside of ASCII may look like another.
    for (unsigned i = 0; i < link.size(); ++i)
        if (link[i] < ' ' || link[i] > '~' || strchr("{}\"<>|", link[i]))
            return RefusedLink;
    if (!_strnicmp(link.c_str(), "https://", 8) || !_strnicmp(link.c_str(), "http://", 7)) {
        target = link;
        return link.find(' ') == std::string::npos ? PageLink : RefusedLink;
    }
    static const char* const kinds[] = { ".txt", ".json", ".ini", ".md", ".rtf", ".pdf", ".png", ".jpg", ".jpeg", ".gif", ".bmp" };
    const std::string::size_type dot = link.rfind('.');
    bool document = false;
    for (int k = 0; k < sizeof(kinds) / sizeof(kinds[0]); ++k)
        document = document || (dot != std::string::npos && !_stricmp(link.c_str() + dot, kinds[k]));
    if (!document)
        return RefusedLink;
    const char* roots[] = { ".", ResourceManager::ExpansionDirectory() };
    for (int r = 0; r < 2; ++r) {
        char path[MAX_PATH];
        char* name;
        const DWORD size = roots[r] ? GetFullPathNameA((std::string(roots[r]) + "\\" + link).c_str(), sizeof(path), path, &name) : 0;
        if (!size || size >= sizeof(path) || !insideMods(path) || strpbrk(path, "{}"))
            continue;
        const DWORD attributes = GetFileAttributesA(path);
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
            continue;
        target = path;
        return FileLink;
    }
    return RefusedLink;
}

void followLink(const std::string& link, const std::string& owner)
{
    std::string target;
    const LinkKind kind = linkTarget(link, target);
    if (kind == RefusedLink) {
        report((owner + " has a link that the game does not open: " + link).c_str());
        return;
    }
    Box box;
    std::string text = modText(kind == PageLink ? "era.notifications.user.open_web_page"
                                                : "era.notifications.user.open_external_file");
    const std::string::size_type gap = text.find("%s");
    if (gap == std::string::npos || text.size() + target.size() >= sizeof(box.text)) {
        report(("The question before the link cannot show the whole address " + target).c_str());
        return;
    }
    text.replace(gap, 2, target);
    beginBox(box, BoxQuestion, text.c_str());
    if (showBox(box) != CatalogFlagYes)
        return;
    const int result = linkOpener(target.c_str());
    if (result > HINSTANCE_ERROR)
        return;
    char reason[400] = "";
    FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, result, 0, reason, sizeof(reason), NULL);
    report(("Cannot open " + target + ": " + reason).c_str());
    beginBox(box, BoxMessage, reason);
    showBox(box);
}

void addMenuList(heroWindow* window, MenuPlace place)
{
    addMenuPictures(window, place);
    if (!installed() || !ResourceManager::ExpansionOpen() ||
        !havePicture("The list of the menu", EntrySprite, true) ||
        !havePicture("The list of the menu", "ntf_left.def", true))
        return;
    delete g_list;
    g_list = new MenuList(window, place);
}

void dropMenuList(heroWindow* window)
{
    dropMenuPictures(window);
    if (!g_list || g_list->window() != window)
        return;
    g_list->dismiss();
    delete g_list;
    g_list = NULL;
}

void liftMenuList()
{
    // Below another window the video goes on without the list: that window lies over both.
    if (!g_list || g_lifted || gpWindowManager->TopWindow() != g_list->window())
        return;
    g_list->lift();
    g_lifted = true;
}

void lowerMenuList()
{
    if (!g_lifted)
        return;
    g_lifted = false;
    if (g_list)
        g_list->lower();
}

void menuListInput(message& msg)
{
    if (!g_list || msg.window != g_list->window())
        return;
    VideoPause();
    const bool mine = g_list->input(msg);
    if (mine) {
        g_list->lift();
        g_list->lower();
        gpWindowManager->UpdateScreen(0, 0, ListWidth, SCREEN_HEIGHT);
        gpWindowManager->UpdateScreen(PanelX, PanelY, PanelWidth, PanelHeight);
        memset(&msg, 0, sizeof(msg));
        msg.window = g_list->window();
    }
    VideoResume();
}

}
