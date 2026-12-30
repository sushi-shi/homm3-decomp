#include "platform.h"
#include "includes.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "csprite.h"
#include "era.h"
#include "era_config_export.h"
#include "era_language.h"
#include "era_language_window.h"
#include "era_panels.h"
#include "era_pixels.h"
#include "era_restart.h"
#include "era_translation.h"
#include "era_window.h"
#include "bridge.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "winmgr.h"

#include <shellapi.h>

#include <string>
#include <vector>

namespace Era {
namespace {

// The two looks of the list (0x1000aee0). It has no frame of its own.
struct ListLook {
    int w, h, most;
    const char* leather;
};
const ListLook g_optionsLook = { 200, 23, 7, "diboxbck.pcx" };
const ListLook g_menuLook = { 150, 20, 25, "DlgBluBk.pcx" };

bool ask(const std::string& text)
{
    Box box;
    beginBox(box, BoxQuestion, richText(text).c_str());
    return showBox(box) == CatalogFlagYes;
}

void tell(const std::string& text)
{
    Box box;
    beginBox(box, BoxMessage, richText(text).c_str());
    showBox(box);
}

// ERA_LocaleManager 0x10006ba0. Leave space for a checkbox and the
// largest count even when the current selections give a much smaller one.
//
//   +---------------------------------------------------+
//   |                    Title                          |
//   | Information   | Original | Mods  | Text  | Data   |
//   | Creature banks|  21 [x]  |11 [x] |32 [x] |32 [ ]  |
//   | ...                                               |
//   | <                   1 / 2                       > |
//   | Merge text and data                           [ ] |
//   | Ignore default RMG settings                   [x] |
//   |                    Note                           |
//   | OK                                         Cancel |
//   +---------------------------------------------------+
const char g_exportFont[] = "medfont.fnt";
const char* const g_columns[] = { "original", "mods", "text", "data" };
const char* const g_switches[] = { "options.merge", "options.ignoreDefaults" };

struct ExportLayout {
    enum { Margin = 20, Top = 52, Switches = 2 };
    int w, h, first, cell, row, header, option[Switches], note, shown;
    std::string headings[ExportColumns], items[ExportCategories], switches[Switches], footer;
    ExportCounts available[ExportCategories];

    explicit ExportLayout(const ConfigurationExport& table)
    {
        font* letters = ResourceManager::GetFont(g_exportFont);
        // ExportDlg::Measure, 0x10006310. Size headings and numbers first.
        // The name column can wrap if the four count columns need the space.
        const int line = letters->fs.height;
        cell = 88;
        int i, col;
        for (col = 0; col < ExportColumns; ++col) {
            headings[col] = richText(exportCaption(std::string("columns.") + g_columns[col]));
            cell = max(cell, letters->LineWidth(headings[col].c_str()) + 16);
        }
        first = letters->LineWidth(exportCaption("item")) + 16;
        ExportOptions all(false);
        all.ignoreDefaults = false;
        for (i = 0; i < ExportCategories; ++i) {
            items[i] = richText(exportCaption(std::string("items.") + exportCategory(i)));
            first = max(first, letters->LineWidth(items[i].c_str()) + 16);
            available[i] = table.counts(i, all);
            const int total = available[i].count[ExportOriginal] + available[i].count[ExportMods];
            cell = max(cell, 44 + letters->LineWidth(numberText(total).c_str()));
        }

        const int space = SCREEN_WIDTH - 24;
        const int columns = 2 * Margin + ExportColumns * cell;
        first = min(first, max(140, space - columns));
        w = min(space, first + columns);
        cell = (w - first - 2 * Margin) / ExportColumns;
        header = max(26, line * letters->LineLength(exportCaption("item"), first - 12) + 8);
        for (col = 0; col < ExportColumns; ++col)
            header = max(header, line * letters->LineLength(headings[col].c_str(), cell - 8) + 8);
        row = max(30, line + 12);
        for (i = 0; i < ExportCategories; ++i)
            row = max(row, line * letters->LineLength(items[i].c_str(), first - 12) + 8);
        for (i = 0; i < Switches; ++i) {
            switches[i] = richText(exportCaption(g_switches[i]));
            option[i] = max(30, line * letters->LineLength(switches[i].c_str(), w - 84) + 8);
        }
        footer = richText(exportCaption("note"));
        note = line * max(1, letters->LineLength(footer.c_str(), w - 2 * Margin)) + 8;
        const int fixed = 136 + header + option[0] + option[1] + note;
        shown = max(1, min(int(ExportCategories), (SCREEN_HEIGHT - 52 - fixed) / row));
        h = fixed + shown * row + (shown < ExportCategories ? 28 : 0);
        ResourceManager::Dispose(letters);
    }
};

// ExportDlg::CreateDlgItems puts two-pixel dividers between rows and
// lightens the right edge of each vertical divider in the background.
class ExportGrid : public widget {
    const int m_left, m_top;
    const ExportLayout& m_size;
    const int& m_page;
    Bitmap816* m_stripe;

public:
    ExportGrid(int left, int top, const ExportLayout& size, const int& page)
        : widget(0, 0, 0, 0, NO_WIDGET_ID, widget::BORDER), m_left(left), m_top(top), m_size(size), m_page(page)
    {
        // The released assets lack stripe3d.bmp. The game falls back to
        // default.pcx, reading two overlapping scanlines of its pixel buffer.
        const char* stripe = ResourceManager::PointToBitmapResource("stripe3d.bmp") ? "stripe3d.bmp" : "default.pcx";
        m_stripe = ResourceManager::GetBitmap816(stripe);
    }

    virtual ~ExportGrid()
    {
        if (m_stripe)
            ResourceManager::Dispose(m_stripe);
    }

    virtual int Main(message& msg)
    {
        return msg.id == MESSAGE_WIDGET && msg.codeX == WIDGET_DRAW ? widget::Main(msg) : 0;
    }
    virtual void zBufferDraw(unsigned short*, int) const {}
    virtual void Draw() const
    {
        Bitmap16Bit& screen = *gpWindowManager->screenBitmap;
        const int full = m_size.first + ExportColumns * m_size.cell;
        const int rows = m_size.header + m_size.shown * m_size.row;
        int i;
        for (i = 0; i < ExportColumns; ++i) {
            const int left = m_left + m_size.first + i * m_size.cell;
            shiftLight(screen, left, m_top, 1, rows, -50);
            shiftLight(screen, left + 1, m_top, 1, rows, 50);
        }
        for (i = 0; i <= m_size.shown; ++i) {
            const int top = m_top + m_size.header + i * m_size.row;
            if (m_stripe && full <= m_stripe->GetDataSize() - m_stripe->GetPitch())
                m_stripe->Draw(0, 0, full, 2, &screen, m_left, top, true);
            // 0x10007640 gives unavailable checkboxes WIDGET_DIMMED.
            const int item = m_page * m_size.shown + i;
            if (i < m_size.shown && item < ExportCategories) {
                for (int col = 0; col < ExportColumns; ++col)
                    if (!m_size.available[item].count[col])
                        screen.Darken(m_left + m_size.first + (col + 1) * m_size.cell - 32,
                                      top + (m_size.row - 24) / 2, 32, 24);
            }
        }
    }
};

class ExportWindow : public PanelWindow {
    enum { Toggle = 1, Option, Accept, Cancel, Page, Help };
    const ExportLayout& m_size;
    const ConfigurationExport& m_table;
    const bool m_translations;
    ExportOptions m_options;
    int m_page;

    int pages() const { return (ExportCategories + m_size.shown - 1) / m_size.shown; }

    void save()
    {
        const std::vector<ExportFile> files = m_table.files(m_options);
        if (files.empty()) {
            tell(exportCaption("empty"));
            return;
        }
        std::string failed;
        if (!saveExports(files, failed)) {
            tell(fillText(exportCaption("error"), failed));
            return;
        }
        std::string names;
        for (int i = 0; i < files.size(); ++i)
            names += "\n" + fillText(exportCaption("success"), "Runtime\\Exports\\" + files[i].name);
        // 0x100095dd. Only the player's answer can open the local folder.
        NormalDialog(richText(fillText(exportCaption("completed"), names)).c_str(), NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            const std::string path = exportDirectory();
            if (reinterpret_cast<int>(ShellExecuteA(hwndApp, "open", path.c_str(), NULL, NULL, SW_SHOWNORMAL)) <= HINSTANCE_ERROR)
                report(("Cannot open the export directory " + path).c_str());
        }
        leave(true);
    }

protected:
    virtual void build()
    {
        const int left = ExportLayout::Margin;
        const int full = width - 2 * left;
        const int first = m_size.first;
        const int cell = m_size.cell;
        const int row = m_size.row;
        const unsigned align = font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
        const unsigned center = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
        const unsigned right = font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
        int top = ExportLayout::Top;
        label(left, 20, full, height - 40, "", g_exportFont, font::PRIMARY).does(Help);
        label(left, 20, full, 24, richText(exportCaption(m_translations ? "translationsTitle" : "title")),
              g_exportFont, font::PRIMARY, center);
        label(left + 6, top, first - 12, m_size.header, richText(exportCaption("item")), g_exportFont, font::PRIMARY, align);
        int col;
        for (col = 0; col < ExportColumns; ++col)
            label(left + first + cell * col, top, cell, m_size.header, m_size.headings[col], g_exportFont, font::PRIMARY, center);
        top += m_size.header;
        for (int i = 0; i < m_size.shown; ++i, top += row) {
            const int item = m_page * m_size.shown + i;
            if (item >= ExportCategories)
                continue;
            const ExportCounts counts = m_table.counts(item, m_options);
            label(left + 6, top + 2, first - 12, row - 4, m_size.items[item], g_exportFont, font::PRIMARY, align);
            for (col = 0; col < ExportColumns; ++col) {
                const int x = left + first + cell * col;
                const bool available = m_size.available[item].count[col] != 0;
                icon(x + cell - 32, top + (row - 24) / 2, "sysopchk.def",
                     m_options.selected[item][col] ? CheckOn : CheckOff)
                    .does(available ? Toggle : Help, item * ExportColumns + col);
                label(x + 4, top + 2, cell - 40, row - 4, numberText(counts.count[col]), g_exportFont, font::PRIMARY, right);
            }
        }

        top += 8;
        if (pages() > 1) {
            label(left, top, 32, 24, "<", g_exportFont, font::PRIMARY, center)
                .does(Page, -1).key(KEYCODE_LEFT).key(KEYCODE_PAGE_UP);
            label(60, top, width - 120, 24, numberText(m_page + 1) + " / " + numberText(pages()),
                  g_exportFont, font::PRIMARY, center);
            label(width - 52, top, 32, 24, ">", g_exportFont, font::PRIMARY, center)
                .does(Page, 1).key(KEYCODE_RIGHT).key(KEYCODE_PAGE_DOWN);
            top += 28;
        }
        for (int option = 0; option < ExportLayout::Switches; ++option) {
            const bool checked = option ? m_options.ignoreDefaults : m_options.merge;
            const int h = m_size.option[option];
            icon(width - 52, top + (h - 24) / 2, "sysopchk.def", checked ? CheckOn : CheckOff).does(Option, option);
            label(left + 6, top, width - 84, h, m_size.switches[option], g_exportFont, font::PRIMARY, align)
                .does(Option, option);
            top += h;
        }
        label(left, top + 10, full, m_size.note, m_size.footer, g_exportFont, font::PRIMARY, center);
        top = height - 50;
        plate(24, top - 1, 66, 32, "Box64x30.pcx");
        plate(width - 90, top - 1, 66, 32, "Box64x30.pcx");
        pressable(25, top, 64, 30, "iOkay.def", "", g_exportFont, font::PRIMARY)
            .does(Accept).key(KEYCODE_ENTER);
        pressable(width - 89, top, 64, 30, "iCancel.def", "", g_exportFont, font::PRIMARY)
            .does(Cancel).key(KEYCODE_ESCAPE);
    }

    virtual void explain(int, int)
    {
        NormalDialog(richText(exportCaption("help")).c_str(), NORMAL_DIALOG_POPUP);
    }

    virtual void act(int action, int value)
    {
        switch (action) {
        case Toggle: {
            bool& on = m_options.selected[value / ExportColumns][value % ExportColumns];
            on = !on;
            clickSound();
            break;
        }
        case Option:
            if (value)
                m_options.ignoreDefaults = !m_options.ignoreDefaults;
            else
                m_options.merge = !m_options.merge;
            clickSound();
            break;
        case Page: m_page = (m_page + value + pages()) % pages(); break;
        case Cancel: leave(false); return;
        case Accept: save(); return;
        default: return;
        }
        refresh();
    }

public:
    ExportWindow(const ConfigurationExport& table, const ExportLayout& size, bool translations)
        : PanelWindow(DIALOG_CENTER, DIALOG_CENTER, size.w, size.h, false, BoxFrame), m_size(size), m_table(table),
          m_translations(translations), m_options(translations), m_page(0)
    {
        for (int i = 0; i < ExportCategories; ++i)
            for (int col = 0; col < ExportColumns; ++col)
                if (!size.available[i].count[col])
                    m_options.selected[i][col] = false;
        append(new ExportGrid(x + ExportLayout::Margin, y + ExportLayout::Top, size, m_page));
        ready();
    }
};

void showExports(bool translations)
{
    ConfigurationExport table;
    exportTables(table);
    exportMapObjects(table);
    const ExportLayout size(table);
    ExportWindow window(table, size, translations);
    window.run();
}

//   entry      (x,y)
//   +---------++----------------+--+   beside the entry, on its left if there is no room
//   | English || English (en)   |/\|   rows without a gap, the slider only for more than
//   +---------+| Espanol (es)   |  |   the list shows at once
//              +----------------+--+
class LanguageList : public PanelWindow {
    enum { Choose = 1, Export, List = 1, SpriteBorder = 4, Darker = -50, Lighter = 50 };
    const std::vector<ModLanguage>& m_languages;
    const ListLook& m_look;
    const bool m_export;
    PanelSlider* m_slider;
    Bitmap16Bit m_face;
    Bitmap16Bit m_exportFace;

    static int shown(const std::vector<ModLanguage>& languages, const ListLook& look)
    {
        return min(int(languages.size()), look.most);
    }
    static int heightOf(const LanguageEntry& entry, const std::vector<ModLanguage>& languages, const ListLook& look)
    {
        return (shown(languages, look) + (entry.inMenu ? 1 : 0)) * look.h;
    }
    static int widthOf(const std::vector<ModLanguage>& languages, const ListLook& look)
    {
        return look.w + (languages.size() > look.most ? SLIDER_FRAME_SIZE : 0);
    }
    static int leftOf(const LanguageEntry& entry, int w)
    {
        return entry.x + entry.w + w <= SCREEN_WIDTH ? entry.x + entry.w : max(0, entry.x - w);
    }

    // 0x1000a520, 0x1000a9a0: the picture of the entry without its border, stretched to the
    // row, darker and with an edge of light.
    void makeFace(const char* name)
    {
        // SystemOptionsDlg calls CallLocaleSelectionDlg(x, -1, 0)
        // without an anchor widget. Its rows use the plain leather.
        const CSprite* entry = name ? sprite(name) : NULL;
        const bool pictured = entry && entry->HasFrame(0, 0);
        const int border = pictured ? SpriteBorder : 0;
        const int w = pictured ? entry->GetWidth() : m_look.w, h = pictured ? entry->GetHeight() : m_look.h;
        Bitmap16Bit source(w, h);
        Bitmap816* leather = ResourceManager::GetBitmap816(m_look.leather);
        if (!leather)
            source.FillRect(0, 0, w, h, 0);
        for (int top = 0; leather && top < h; top += leather->GetHeight())
            for (int left = 0; left < w; left += leather->GetWidth())
                leather->Draw(0, 0, min(leather->GetWidth(), w - left), min(leather->GetHeight(), h - top), &source, left, top, false);
        ResourceManager::Dispose(leather);
        if (pictured)
            entry->Draw(0, 0, 0, 0, w, h, &source, 0, 0, false, true);
        for (int y = 0; y < m_look.h; ++y)
            for (int x = 0; x < m_look.w; ++x)
                *m_face.GetMap(x, y) = *source.GetMap((w - 2 * border) * x / m_look.w + border, (h - 2 * border) * y / m_look.h + border);
        shiftLight(m_face, 0, 0, m_look.w, m_look.h, Darker);
        shiftLight(m_face, 1, 1, m_look.w - 2, 1, Lighter);
        shiftLight(m_face, 1, 2, 1, m_look.h - 4, Lighter);
        shiftLight(m_face, 2, m_look.h - 2, m_look.w - 3, 1, Darker);
        shiftLight(m_face, m_look.w - 1, 2, 1, m_look.h - 4, Darker);
    }

    void makeExportFace()
    {
        m_face.Draw(0, 0, m_look.w, m_look.h, &m_exportFace, 0, 0, false);
        drawPanelEdge(m_exportFace);
    }

    void choose(const ModLanguage& chosen)
    {
        const std::string unreadable = chosen.legible() ? std::string() : fillText(modText("era.locale.error.name"), chosen.code);
        if (chosen.code == modLanguage()) {
            tell(fillText(modText("era.locale.dlg.sameLocale"), chosen.code, chosen.name, unreadable));
            return;
        }
        if (!ask(fillText(modText("era.locale.dlg.question"), chosen.code, chosen.name, unreadable)))
            return;
        if (!setModLanguage(chosen)) {
            tell("Could not apply or save the selected language.");
            return;
        }
        translateNames();
        leave(true);
    }

protected:
    virtual void build()
    {
        const int count = shown(m_languages, m_look);
        for (int i = 0; i < count; ++i) {
            const int row = m_slider->currentState + i;
            Part& face = canvas(0, i * m_look.h, m_face);
            face.text = m_languages[row].name + " (" + m_languages[row].code + ")";
            face.letters = "medfont.fnt";
            face.glows = face.atOnce = true;
            face.does(Choose, row);
        }
        // 0x1000aee0. Only the menu list has the extra, fixed last row.
        if (m_export) {
            Part& face = canvas(0, count * m_look.h, m_exportFace);
            face.text = richText(exportCaption("name"));
            face.letters = "medfont.fnt";
            face.atOnce = true;
            face.does(Export);
        }
    }
    virtual void act(int action, int row)
    {
        clickSound();
        if (action == Export)
            showExports(true);
        else
            choose(m_languages[row]);
    }
    virtual void clicked(int px, int py)
    {
        if (px < 0 || py < 0 || px >= width || py >= height)
            leave(false);
    }
    virtual bool typed(int code, int)
    {
        if (code != KEYCODE_ESCAPE && code != KEYCODE_SPACE && code != KEYCODE_ENTER)
            return false;
        leave(false);
        return true;
    }

public:
    LanguageList(const LanguageEntry& entry, const std::vector<ModLanguage>& languages, const ListLook& look)
        : PanelWindow(leftOf(entry, widthOf(languages, look)),
                      entry.inMenu ? max(0, min(entry.y, SCREEN_HEIGHT - heightOf(entry, languages, look)))
                                   : DIALOG_CENTER,
                      widthOf(languages, look), heightOf(entry, languages, look), false, Bare),
          m_languages(languages), m_look(look), m_export(entry.inMenu), m_face(look.w, look.h), m_exportFace(look.w, look.h)
    {
        makeFace(entry.inMenu ? entry.sprite : NULL);
        if (m_export)
            makeExportFace();
        append(m_slider = new PanelSlider(*this, List, false));
        ready();
        m_slider->place(look.w, 0, shown(languages, look) * look.h, languages.size(), shown(languages, look));
        if (languages.size() <= look.most)
            m_slider->set_visible(false);
    }
    virtual int handle_message(message& msg)
    {
        if (msg.id == MESSAGE_RIGHT_BUTTON_DOWN)
            leave(false);
        return PanelWindow::handle_message(msg);
    }
};
}

std::string languageCaption() { return fillText(modText("era.locale.dlg.buttonName"), modLanguage()); }

bool chooseLanguage(const LanguageEntry& entry)
{
    if (!installed())
        return false;
    const std::vector<ModLanguage> languages = modLanguages();
    if (languages.empty()) {
        tell("ERROR:\nNo locales");
        return false;
    }
    LanguageList list(entry, languages, entry.inMenu ? g_menuLook : g_optionsLook);
    return list.run() == CatalogFlagYes;
}

void offerLanguageRestart()
{
    if (ask(modText("era.locale.dlg.restart")))
        restartGame();
}
}
