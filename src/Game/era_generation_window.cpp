// The window "Generation Settings" of the menu "New Game", where the player chooses what may
// stand on a random map. After RMG_CustomizeObjectProperties.era (0x10036BB0).
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "adventureobjecttype.h"
#include "advmgr.h"
#include "advmgr_objects.h"
#include "armygrp.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "font.h"
#include "game.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "resourceptr.h"
#include "slider.h"
#include "soundmgr.h"
#include "struct.h"
#include "textntry.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "era.h"
#include "era_choices.h"
#include "era_none.h"
#include "era_calendar.h"
#include "era_frame.h"
#include "era_dwelling_types.h"
#include "era_generation.h"
#include "era_generation_settings.h"
#include "era_lang.h"
#include "era_profile.h"
#include "era_pixels.h"
#include "era_window.h"

#include <algorithm>
#include <map>
#include <shellapi.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <vector>

namespace Era {

void updateBoxCategory(button& category, bool expanded)
{
    category.SetFrames(expanded ? button::eButtonNormal : button::eButtonSelected, button::eButtonSelected);
    category.set_help_text(modText(expanded ? "RMG.text.dlg.pandora.category.expanded.hint" :
                                            "RMG.text.dlg.pandora.category.collapsed.hint"),NULL,true);
}

namespace {

static const char* unavailablePage(int page)
{
    if (page != PrisonPage) {
        const char* general = findModText("RMG.text.dlg.unavailable");
        return general ? general : "The random map generator cannot place these objects.";
    }
    const char* text = findModText("RMG.text.dlg.prison.unavailable");
    return text ? text : "The random map generator cannot place prisons.";
}

// 0x1000E870, 0x1000ED40. Each panel starts its own blue tiles at
// (0,0). The corners cover the last partial piece of each edge.
class GenerationPanel : public border {
    // The frames of DlgBluBo.def.
    enum Tile { TopLeft, TopRight, BottomLeft, BottomRight, LeftEdge, RightEdge, TopEdge, BottomEdge };

    Bitmap16Bit m_background;

    void tile(const CSprite& frame, int part, int x, int y)
    {
        frame.DrawInterface(part, 0, 0, frame.GetWidth(), frame.GetHeight(), &m_background, x, y, false);
    }

    void blueFrame()
    {
        TResourcePtr<CSprite> frame(ResourceManager::GetSprite("DlgBluBo.def"));
        if (!frame.get())
            return;
        const int edge = frame->GetWidth(), right = width - edge, bottom = height - edge;
        if (edge < 1)
            return;
        for (int x = right - edge; x > 0; x -= edge) {
            tile(*frame.get(), TopEdge, x, 0);
            tile(*frame.get(), BottomEdge, x, bottom);
        }
        for (int y = bottom - edge; y > 0; y -= edge) {
            tile(*frame.get(), LeftEdge, 0, y);
            tile(*frame.get(), RightEdge, right, y);
        }
        tile(*frame.get(), TopLeft, 0, 0);
        tile(*frame.get(), TopRight, right, 0);
        tile(*frame.get(), BottomLeft, 0, bottom);
        tile(*frame.get(), BottomRight, right, bottom);
    }

public:
    enum Style { Selection, Settings };
    GenerationPanel(int x, int w, int h, Style style)
        : border(x, 0, w, h, NO_WIDGET_ID, widget::BORDER), m_background(w, h)
    {
        status &= ~WIDGET_ACTIVE;
        TResourcePtr<Bitmap816> leather(ResourceManager::GetBitmap816("DlgBluBk.pcx"));
        if (leather.get()) {
            for (int y = 0; y < h; y += 256)
                for (int left = 0; left < w; left += 256)
                    leather->Draw(0, 0, min(w - left, 256), min(h - y, 256), &m_background, left, y, false);
        } else
            m_background.FillRect(0, 0, w, h, 0);
        if (style == Settings)
            drawPanelEdge(m_background);
        else
            blueFrame();
    }

    virtual void Draw() const
    {
        m_background.Draw(0, 0, width, height, gpWindowManager->screenBitmap, parentWindow->x + x,
                          parentWindow->y + y, false);
    }
};

enum { Centered = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED };

int lineColor() { return TPalette16::Pixel(232, 212, 120); }

std::string pageText(int page, const char* what)
{
    return modText(format_string("RMG.text.dlg.pages.%d.%s", page, what).c_str());
}

// ---------------------------------------------------------------- the pictures

enum { PictureSide = 44 };

double positiveCube(double x)
{
    return x > 0 ? x * x * x : 0;
}

// 0x1001E07D and 0x1001E16A. The 16-bit scaler truncates each weighted
// colour separately. Even reversing a spline argument or dividing the sum
// by six can change a colour by one when it lands on an integer.
double spline(double distance)
{
    if (distance > 2)
        return 0;
    return (positiveCube(distance + 2) - 4 * positiveCube(distance + 1)
            + 6 * positiveCube(distance) - 4 * positiveCube(distance - 1)) * (1.0 / 6.0);
}

int lowestBit(unsigned mask) { return mask & (0 - mask); }

// One colour of a pixel, from 0 to 255.
int channel(unsigned short pixel, unsigned mask)
{
    const int most = mask / lowestBit(mask);
    return ((pixel & mask) / lowestBit(mask) * 255 + most / 2) / most;
}

enum Channel { Red, Green, Blue, Channels };

struct Area {
    int left, top, width, height;
};

// 0x1001DB50: the area of the picture, larger or smaller. Each new pixel is made of the 16 around
// its place in the old picture.
void drawScaled(const Bitmap16Bit& from, const Area& area, Bitmap16Bit& to, const Area& place)
{
    const unsigned masks[] = { Bitmap16Bit::red_mask, Bitmap16Bit::green_mask, Bitmap16Bit::blue_mask };
    for (int y = 0; y < place.height; ++y) {
        const double down = y * (double(area.height) / place.height) - 0.5;
        const int row = int(down);
        double vertical[4];
        for (int dy = -1; dy <= 2; ++dy)
            vertical[dy + 1] = spline((down - row) - dy);
        for (int x = 0; x < place.width; ++x) {
            const double across = x * (double(area.width) / place.width) - 0.5;
            const int column = int(across);
            double horizontal[4];
            for (int dx = -1; dx <= 2; ++dx)
                horizontal[dx + 1] = spline(dx - (across - column));
            int sums[Channels] = { 0, 0, 0 };
            for (int j = -1; j <= 2; ++j)
                for (int i = -1; i <= 2; ++i) {
                    const unsigned short pixel = *from.GetMap(
                        area.left + limit(0, column + i, area.width - 1),
                        area.top + limit(0, row + j, area.height - 1));
                    const double weight = horizontal[i + 1] * vertical[j + 1];
                    for (int k = 0; k < Channels; ++k)
                        sums[k] += int(channel(pixel, masks[k]) * weight);
                }
            *to.GetMap(place.left + x, place.top + y) = TPalette16::Pixel(
                static_cast<unsigned char>(sums[Red]), static_cast<unsigned char>(sums[Green]),
                static_cast<unsigned char>(sums[Blue]));
        }
    }
}

// The part of the picture that is not empty. The empty pixels in it become black.
Area cutOut(Bitmap16Bit& picture, unsigned short empty)
{
    int left = picture.GetWidth(), top = picture.GetHeight(), right = -1, bottom = -1;
    for (int y = 0; y < picture.GetHeight(); ++y)
        for (int x = 0; x < picture.GetWidth(); ++x) {
            unsigned short& pixel = *picture.GetMap(x, y);
            if (pixel == empty) {
                pixel = 0;
                continue;
            }
            left = min(left, x);
            top = min(top, y);
            right = max(right, x);
            bottom = max(bottom, y);
        }
    const Area nothing = { 0, 0, 1, 1 };
    const Area area = { left, top, right - left + 1, bottom - top + 1 };
    return right < 0 ? nothing : area;
}

// 0x1003C3F0, 0x1003E160: the first frame of a .def, as large as the square allows.
Bitmap16Bit* newThumbnail(const std::string& name)
{
    Bitmap16Bit* thumbnail = new Bitmap16Bit(PictureSide, PictureSide);
    thumbnail->FillRect(0, 0, PictureSide, PictureSide, 0);
    CSprite* sprite = ResourceManager::GetSprite(name.c_str());
    if (!sprite)
        return thumbnail;
    const int width = sprite->GetWidth(), height = sprite->GetHeight();
    if (width > 0 && height > 0) {
        const unsigned short empty = TPalette16::Pixel(0, 255, 255);
        Bitmap16Bit picture(width, height);
        picture.FillRect(0, 0, width, height, empty);
        sprite->Draw(0, 0, 0, 0, width, height, &picture, 0, 0, false, false);
        const Area area = cutOut(picture, empty);
        const double longer = max(area.width, area.height);
        Area place;
        place.width = max(1, int(area.width / longer * PictureSide));
        place.height = max(1, int(area.height / longer * PictureSide));
        place.left = (PictureSide - place.width) / 2;
        place.top = (PictureSide - place.height) / 2;
        drawScaled(picture, area, *thumbnail, place);
    }
    ResourceManager::Dispose(sprite);
    return thumbnail;
}

class Thumbnails {
    std::map<std::string, Bitmap16Bit*> m_made;

public:
    const Bitmap16Bit* get(const std::string& name)
    {
        Bitmap16Bit*& found = m_made[name];
        if (!found)
            found = newThumbnail(name);
        return found;
    }
    ~Thumbnails()
    {
        for (std::map<std::string, Bitmap16Bit*>::iterator i = m_made.begin(); i != m_made.end(); ++i)
            delete i->second;
    }
};

class ObjectPicture : public border {
public:
    const Bitmap16Bit* shown;

    ObjectPicture(int x, int y, int id)
        : border(x, y, PictureSide, PictureSide, id, widget::BITMAP_BORDER), shown(NULL) {}
    virtual void Draw() const
    {
        if (shown)
            shown->Draw(0, 0, width, height, gpWindowManager->screenBitmap, parentWindow->x + x,
                        parentWindow->y + y, false);
    }
};

// ---------------------------------------------------------------- the popup of a kind

void addGrounds(std::string& text, const TTerrainMask& grounds)
{
    enum { PlainFrame = 60, PlainRock = 15 };
    if (grounds.none())
        return;
    text += "\n\n\n";
    for (int i = 0; i < kNumTerrainTypes; ++i) {
        if (!grounds.test(i))
            continue;
        CSprite* tiles = ResourceManager::GetSprite(TerrainFilenames[i]);
        if (!tiles)
            continue;
        const int frame = tiles->GetNumFrames() >= PlainFrame ? PlainFrame : PlainRock;
        ResourceManager::Dispose(tiles);
        text += font::PictureText(TerrainFilenames[i], 0, frame, "valign=bottom");
    }
}

// 0x1001F1C0: the town, and what the dwelling has each week.
void addCreatures(std::string& text, const TCreatureType* creatures, int count)
{
    std::string line;
    for (int i = 0; i < count; ++i) {
        const int creature = creatures[i];
        if (creature < 0)
            continue;
        const TCreatureTypeTraits& traits = akCreatureTypeTraits[creature];
        if (line.empty()) {
            line = "\n\n\n";
            // 0x1001F2F0 omits the town picture for neutral creatures.
            if (traits.townType != eTownNeutral)
                line += font::PictureText("itpa.def", 0, traits.townType * 2 + 2, "valign=bottom") + " ";
        }
        line += format_string("%d ", traits.growthRate);
        line += font::PictureText("cprsmall.def", 0, creature + 2, "valign=bottom");
    }
    text += line;
}

// 0x1003B0E1: the spells of a box, seven in a line. Returns the number of lines.
int addSpells(std::string& text, int variant)
{
    // The variant of the box, as in era_generation_settings.cpp.
    enum { InLine = 7 };
    const int least = variant >> LeastLevelShift & LevelMask, most = variant >> MostLevelShift & LevelMask,
              schools = variant & eSchoolAll;
    int count = 0;
    text += std::string("\n\n") + modText("RMG.text.dlg.pandora.spells.title") + "\n\n";
    for (int i = 0; i < kNumSpells; ++i) {
        const TSpellTraits& traits = akSpellTraits[i];
        if (traits.m_level < least || traits.m_level > most || !(traits.m_school & schools) ||
            (traits.m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT))
            continue;
        if (count && count % InLine == 0)
            text += "\n\n";
        text += font::PictureText("spellint.def", 0, i + 1);
        ++count;
    }
    return (count + InLine - 1) / InLine;
}

// 0x1003A7E0, 0x10029B60
void explain(const GenerationEntry& entry, unsigned int current)
{
    enum { UsualHeight = 200, MoreHeight = 100, SpellLine = 42 };
    const TObjectType& object = entry.pictures[current];
    const std::string& file = object.getImageName();
    int frames = 1;
    if (CSprite* sprite = ResourceManager::GetSprite(file.c_str())) {
        frames = max(1, sprite->GetNumFrames());
        ResourceManager::Dispose(sprite);
    }
    std::string text = font::PictureText(file.c_str(), 0, g_generationRandom.next() % frames, "block") +
        "\n" + entry.objectName() +
        format_string(" (%d/%d): {%s}", entry.kind.m_type, entry.subtype, file.c_str());
    addGrounds(text, object.getRecommendedTerrainMask());
    // 0x10029DF0, 0x10030610. A mod can supply a description even for
    // an ordinary type, before the dwelling or Pandora's Box details.
    const char* description = placeText(entry.kind.m_type, entry.subtype, "description", "");
    if (*description)
        text += std::string("\n\n\n") + richText(description);
    if (entry.kind.m_type == CREATURE_GENERATOR_1 || entry.kind.m_type == CREATURE_GENERATOR_4) {
        const TCreatureType* creatures = dwellingCreatures(entry.kind.m_type, entry.subtype);
        if (creatures)
            addCreatures(text, creatures, entry.kind.m_type == CREATURE_GENERATOR_1 ? 1 : GENERATOR_CREATURE_SLOTS);
    }
    int height = UsualHeight + MoreHeight;
    if (entry.page == BoxPage && boxContent(entry.kind.m_variant) == SpellBox)
        height += SpellLine * addSpells(text, entry.kind.m_variant);
    const TallMessage tall(height);
    NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP);
}

// ---------------------------------------------------------------- the help

// Only pages of the web: what else a text of a mod names, the system would start.
void openLink(const char* address)
{
    if (_strnicmp(address, "https://", 8) && _strnicmp(address, "http://", 7)) {
        report(format_string("The help of the generation settings has a link that the game does not open: %s",
                             address).c_str());
        return;
    }
    const int result = reinterpret_cast<int>(ShellExecuteA(hwndApp, "open", address, NULL, NULL, SW_SHOWNORMAL));
    if (result > HINSTANCE_ERROR)
        return;
    char reason[400] = "";
    FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, result, 0, reason,
                   sizeof(reason), NULL);
    report(format_string("Cannot open %s: %s", address, reason).c_str());
    NormalDialog(reason, NORMAL_DIALOG_DEFAULT);
}

// 0x10037A50
//
// +--------------------------------------+
// | How to use the window             ^  |
// | What is on each page              #  |
// |                                   v  |
// | [ Open Objects Editor ]       [OK]   |
// +--------------------------------------+
class GenerationHelp : public FrameWindow {
    enum { Width = 560, Height = 420, Margin = 20, LinkId = 10, LinkWidth = 292 };

public:
    GenerationHelp(int player, const std::string& text) : FrameWindow(-1, -1, Width, Height)
    {
        frame(player, false);
        const int line = Height - DIALOG_BUTTON_HEIGHT - Margin;
        append(new type_text_scroller(text.c_str(), Margin, Margin, Width - 2 * Margin, line - 22, "medfont.fnt",
                                      font::TColor(0), slider::BROWN));
        outline(Margin - 1, line - 1, LinkWidth + 2, DIALOG_BUTTON_HEIGHT + 2, NO_WIDGET_ID, lineColor());
        Widgets.back()->status &= ~widget::WIDGET_ACTIVE;
        append(new textWidget(Margin, line, LinkWidth, DIALOG_BUTTON_HEIGHT, modText("RMG.text.dlg.buttons.help.name"),
                              "medfont.fnt", font::PRIMARY, LinkId, Centered));
        okay(Width - DIALOG_BUTTON_WIDTH - Margin - 1, line, DIALOG_RETURN_ACCEPT, "iOkay.def", KEYCODE_ENTER);
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_DESELECT && msg.codeY == LinkId) {
            NormalDialog(modText("RMG.text.dlg.buttons.help.question"), NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                openLink(modText("RMG.text.dlg.buttons.help.url"));
            return MESSAGE_DISPATCH_CONSUME;
        }
        return FrameWindow::handle_message(msg);
    }

    void run() { show(); }
};

// ---------------------------------------------------------------- the window

// The numbers by which a list can be sorted, in the order of the columns.
enum Column { TypeColumn, NameColumn, MapColumn, ZoneColumn, ValueColumn, DensityColumn, Columns };
enum { NoColumn = -1 };

int& numberOf(TRmgKindRule& rule, int column)
{
    switch (column) {
    case MapColumn: return rule.m_mapLimit;
    case ZoneColumn: return rule.m_zoneLimit;
    case ValueColumn: return rule.m_value;
    }
    return rule.m_weight;
}

class Before {
    const std::vector<GenerationEntry>& m_entries;
    const std::vector<std::string>& m_names;
    int m_column;

public:
    Before(const std::vector<GenerationEntry>& entries, const std::vector<std::string>& names, int column)
        : m_entries(entries), m_names(names), m_column(column) {}
    bool operator()(int left, int right) const
    {
        const GenerationEntry& one = m_entries[left];
        const GenerationEntry& other = m_entries[right];
        switch (m_column) {
        case TypeColumn:
            return one.kind.m_type != other.kind.m_type ? one.kind.m_type < other.kind.m_type
                                                        : one.number < other.number;
        case NameColumn: return stricmp(m_names[left].c_str(), m_names[right].c_str()) < 0;
        case MapColumn: return one.chosen.m_mapLimit < other.chosen.m_mapLimit;
        case ZoneColumn: return one.chosen.m_zoneLimit < other.chosen.m_zoneLimit;
        case ValueColumn: return one.chosen.m_value < other.chosen.m_value;
        }
        return one.chosen.m_weight < other.chosen.m_weight;
    }
};

// 0x100431B0. The sample is sorted in place, so those exchanges also
// determine the order of kinds with the same value.
void orderThree(int& low, int& middle, int& high, const Before& before)
{
    if (before(middle, low))
        std::swap(low, middle);
    if (before(high, middle)) {
        std::swap(middle, high);
        if (before(middle, low))
            std::swap(low, middle);
    }
}

// ERA's library sorts in place (0x1003FE30). VC6 and newer libraries
// order ties differently, which changes the rows under the mouse.
void orderRows(int* rows, int count, int depth, const Before& before)
{
    if (count <= 32) {
        // 0x100420E0. Insertion leaves equal neighbours alone.
        for (int i = 1; i < count; ++i) {
            const int item = rows[i];
            int j = i;
            while (j > 0 && before(item, rows[j - 1])) {
                rows[j] = rows[j - 1];
                --j;
            }
            rows[j] = item;
        }
        return;
    }
    if (!depth) {
        std::make_heap(rows, rows + count, before);
        std::sort_heap(rows, rows + count, before);
        return;
    }
    // 0x1004051A. Above 41 rows, take the median of three medians.
    const int mid = count / 2, end = count - 1;
    if (end > 40) {
        const int step = count / 8;
        orderThree(rows[0], rows[step], rows[2 * step], before);
        orderThree(rows[mid - step], rows[mid], rows[mid + step], before);
        orderThree(rows[end - 2 * step], rows[end - step], rows[end], before);
        orderThree(rows[step], rows[mid], rows[end - step], before);
    } else
        orderThree(rows[0], rows[mid], rows[end], before);

    // Grow the equal range around the pivot. Scan outwards and trade
    // misplaced rows across the middle. If only one side still has
    // unsorted rows, move the equal range past each misplaced row.
    //
    //   ? ? ? | < < | = = = | > > | ? ? ?
    //        left   low    high  right
    const int pivot = rows[mid];
    int low = mid, high = mid + 1, left = low, right = high;
    for (;;) {
        while (right < count && !before(rows[right], pivot)) {
            if (!before(pivot, rows[right]))
                std::swap(rows[high++], rows[right]);
            ++right;
        }
        while (left > 0 && !before(pivot, rows[left - 1])) {
            --left;
            if (!before(rows[left], pivot))
                std::swap(rows[--low], rows[left]);
        }
        if (!left && right == count)
            break;
        if (!left) {
            if (right != high)
                std::swap(rows[low], rows[high]);
            ++high;
            std::swap(rows[low++], rows[right++]);
        } else if (right == count) {
            std::swap(rows[--left], rows[--low]);
            std::swap(rows[low], rows[--high]);
        } else
            std::swap(rows[--left], rows[right++]);
    }
    depth = depth / 2 + depth / 4;
    orderRows(rows, low, depth, before);
    orderRows(rows + high, count - high, depth, before);
}

// The kinds of a page in the order of its rows.
struct EntryList {
    std::vector<int> order;
    int falling;        // the column that has just put the largest number first
    int rising;         // the one with the mark for the smallest number first
    slider* bar;

    EntryList() : falling(NoColumn), rising(NoColumn), bar(NULL) {}
};

class GenerationWindow;

// A field for a whole number. It keeps every key while it is written in, so that the letters
// that belong to the buttons do nothing.
class NumberField : public textEntryWidget {
public:
    NumberField(int x, int y, int id)
        : textEntryWidget(x, y, 52, 22, 6, "", "medfont.fnt", font::PRIMARY, Centered, "RMG_edit.pcx", 0, id, 0,
                          READ_TYPE_INSET, 1, 1)
    {
        type = 0;
    }
    virtual int OnKeyPress(message& msg)
    {
        const std::string before = Text;
        const unsigned short cursor = cursorIndex;
        const int result = textEntryWidget::OnKeyPress(msg);
        if (Text.find_first_not_of("-0123456789") != std::string::npos) {
            Text = before;
            cursorIndex = cursor;
        }
        return result;
    }
    virtual void OnKillFocus();
};

// +------------------------------------------------------------+
// | [General] [Learning] [Income] [Banks] [Dwellings]      [?] |
// | [Prisons] [WoG]      [Treasures] [Boxes]                   |
// |  Type  Object name     Map   Zone   Value   Density        |
// | +--------------------------------------------------------+ |
// | |[x]| ## |   Tavern   | 32 |  | 1 |  | 100 |  | 20 | [=] |^|
// | +--------------------------------------------------------+ |
// | |[ ]| ## |   Temple   | 32 |  | 1 |  | 100 |  | 20 | [=] |#|
// | +--------------------------------------------------------+ |
// |                         ...                              |v|
// | [dice] [standard]  what is under the mouse   [ok] [cancel] |
// +------------------------------------------------------------+
class GenerationWindow : public FrameWindow {
    enum {
        Width = SCREEN_WIDTH, Height = SCREEN_HEIGHT,
        Rows = 8, BoxRows = 7, RowTop = 100, BoxRowTop = 155, RowPitch = 55, RowHeight = 50,
        TabsInLine = 5, PictureTime = 2500
    };
    enum Arrow { ArrowUp = 0, ArrowDown = 2 };      // frames of SlideBuV.def
    enum Ids {
        HintId = 10, BarId = 100, TitleId = 200, TabId = 300, CategoryId = 400,
        CancelId = 500, OkId, StandardId, DiceId, HelpId,
        FirstRowId = 1000, IdsOfRow = 20
    };
    enum Part { NoPart, CheckPart, PicturePart, NamePart, StandardPart, FieldPart = 10 };

    struct Row {
        std::vector<widget*> items;
        std::vector<widget*> lines;     // the mouse does not see them
        iconWidget* check;
        ObjectPicture* picture;
        textWidget* name;
        NumberField* fields[Columns];
        int top;
        int entry;      // NoRow if it is empty

        Row() : check(NULL), picture(NULL), name(NULL), top(0), entry(NoRow) {}
    };

    GenerationSettings& m_saved;
    GenerationSettings m_work;
    int m_player;
    std::vector<std::string> m_names;
    Thumbnails m_thumbnails;
    EntryList m_lists[GenerationPages];
    bool m_open[BoxContents];
    std::vector<int> m_shown;
    Row m_rows[Rows];
    textWidget* m_titles[Columns];
    iconWidget* m_marks[Columns];
    textButton* m_tabs[GenerationPages];
    textButton* m_categories[BoxContents];
    textWidget* m_hint;
    widget* m_hovered;
    u32 m_lastTurn;
    std::vector<unsigned int> m_pictureIndex;

    static void scrolled(int, heroWindow* window)
    {
        GenerationWindow* const self = static_cast<GenerationWindow*>(window);
        self->SetFocus(NO_WIDGET_ID);
        self->fill();
        self->DrawWindow(true);
    }

    static void show(widget* item, bool shown)
    {
        if (shown)
            item->status |= widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        else
            item->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    }

    widget* last() { return Widgets.back(); }

    // A frame that leaves the mouse to what it surrounds.
    void line(int x, int y, int w, int h)
    {
        outline(x, y, w, h, NO_WIDGET_ID, lineColor());
        last()->status &= ~widget::WIDGET_ACTIVE;
    }

    void picture(int x, int y, int w, int h, int id, const char* name)
    {
        if (widget* item = newPicture(x, y, w, h, id, name))
            append(item);
    }

    void help(widget* item, const std::string& place)
    {
        item->set_help_text(modText((place + ".hint").c_str()), modText((place + ".rmc").c_str()), true);
    }

    // ------------------------------------------------ the parts of the window

    void addTabs()
    {
        int count = 0;
        for (int i = 0; i < GenerationPages; ++i) {
            m_tabs[i] = NULL;
            if (m_lists[i].order.empty())
                continue;
            m_tabs[i] = new textButton(32 + count % TabsInLine * 138, 9 + count / TabsInLine * 21, 128, 20, TabId + i,
                                       "GSPBUT2.DEF", pageText(i, "name").c_str(), "smalfont.fnt",
                                       button::eButtonNormal, button::eButtonSelected, false,
                                       KEYCODE_1 + i, widget::BUTTON, font::HEADING);
            append(m_tabs[i]);
            if (m_work.editable(i))
                help(last(), format_string("RMG.text.dlg.pages.%d", i));
            else
                last()->set_help_text(unavailablePage(i),unavailablePage(i),true);
            ++count;
        }
    }

    void addButton(int x, int y, int w, int h, int id, const char* image, const char* name, int key, int otherKey)
    {
        if (id != HelpId)
            line(x - 1, y - 1, w + 2, h + 2);
        button* item = new button(x, y, w, h, id, image, button::eButtonNormal, button::eButtonSelected, false, key);
        if (otherKey)
            item->set_hotkey(otherKey);
        append(item);
        help(item, std::string("RMG.text.dlg.buttons.") + name);
    }

    // 0x1003BC20
    void addTitles()
    {
        static const short left[Columns] = { 20, 88, 350, 450, 550, 650 };
        static const short wide[Columns] = { 65, 238, 65, 65, 65, 65 };
        static const short inset[Columns] = { 16, 20, 5, 5, 5, 5 };
        picture(24, 55, 752, 38, NO_WIDGET_ID, "RMG_back.pcx");
        line(24, 55, 752, 38);
        for (int i = 0; i < Columns; ++i) {
            const int x = 24 + left[i];
            line(x - 1, 56, wide[i] + 2, 36);
            m_titles[i] = new textWidget(x, 57, wide[i], 34, "", "smalfont.fnt", font::PRIMARY, TitleId + i, Centered);
            append(m_titles[i]);
            help(last(), format_string("RMG.text.dlg.header.%d", i));
            m_marks[i] = new iconWidget(x + wide[i] - inset[i], 70, 16, 16, TitleId + i, "SlideBuV.def", ArrowDown);
            append(m_marks[i]);
            help(last(), format_string("RMG.text.dlg.header.%d", i));
        }
    }

    void addCategories()
    {
        int counts[BoxContents] = { 0, 0, 0, 0 };
        int i;
        const std::vector<int>& boxes = m_lists[BoxPage].order;
        for (i = 0; i < boxes.size(); ++i)
            ++counts[boxContent(m_work.entries[boxes[i]].kind.m_variant)];
        for (i = 0; i < BoxContents; ++i) {
            const std::string name = modText(format_string("RMG.text.dlg.pandora.category.%d.name", i).c_str());
            m_categories[i] = new textButton(24 + 188 * i, 96, 180, 24, CategoryId + i, "ecptsml1.def",
                                             format_string("%s (%d)", name.c_str(), counts[i]).c_str(),
                                             "smalfont.fnt", button::eButtonNormal, button::eButtonSelected, false,
                                             CatalogKeyNone, widget::BUTTON, font::HEADING);
            append(m_categories[i]);
            updateBoxCategory(*m_categories[i], m_open[i]);
        }
    }

    void part(Row& row, widget* item)
    {
        append(item);
        row.items.push_back(item);
    }

    void rowLine(Row& row, int x, int y, int w, int h)
    {
        line(x, y, w, h);
        row.lines.push_back(last());
    }

    // 0x10038F80
    void addRow(Row& row, int first)
    {
        const int y = row.top;
        if (widget* back = newPicture(24, y, 752, RowHeight, NO_WIDGET_ID, "RMG_back.pcx"))
            part(row, back);
        rowLine(row, 24, y, 752, RowHeight);
        row.check = new iconWidget(27, y + 8, 32, 32, first + CheckPart, "rmg_chbx.def");
        part(row, row.check);
        last()->set_help_text(modText("RMG.text.dlg.objectPanel.checkbox.hint"), NULL, true);
        rowLine(row, 62, y + 4, 1, 42);
        row.picture = new ObjectPicture(69, y + 3, first + PicturePart);
        part(row, row.picture);
        row.name = new textWidget(120, y, 216, RowHeight, "", "medfont.fnt", font::PRIMARY, first + NamePart, Centered);
        part(row, row.name);
        rowLine(row, 351, y, 4, RowHeight);
        for (int i = MapColumn; i < Columns; ++i) {
            row.fields[i] = new NumberField(378 + 100 * (i - MapColumn), y + 15, first + FieldPart + i);
            part(row, row.fields[i]);
        }
        part(row, new button(738, y + 15, 30, 22, first + StandardPart, "rmg_dfmn.def"));
        help(last(), "RMG.text.dlg.objectPanel.default");
    }

    // The bar of a page appears when its list is longer than the window.
    void addBar(int page)
    {
        const int rows = page == BoxPage ? BoxRows : Rows;
        const int count = m_lists[page].order.size();
        if (count <= rows)
            return;
        slider* bar = new slider(776, page == BoxPage ? BoxRowTop : RowTop, 16, (rows - 1) * RowPitch + RowHeight,
                                 BarId + page, count - rows + 1, scrolled, slider::BLUE, 1, true);
        append(bar);
        show(bar, false);
        m_lists[page].bar = bar;
    }

    // ------------------------------------------------ what the window shows

    int rowCount() const { return m_work.page == BoxPage ? BoxRows : Rows; }

    void fillRow(Row& row, int index)
    {
        row.entry = index;
        int i;
        for (i = 0; i < row.items.size(); ++i)
            show(row.items[i], index >= 0);
        for (i = 0; i < row.lines.size(); ++i)
            row.lines[i]->status = index >= 0 ? widget::WIDGET_DRAWN : 0;
        if (index < 0)
            return;
        GenerationEntry& entry = m_work.entries[index];
        row.check->SetIconFrame(entry.chosen.m_enabled);
        row.name->SetText(m_names[index].c_str());
        row.name->set_help_text(m_names[index].c_str(), NULL, true);
        row.picture->set_help_text(m_names[index].c_str(), NULL, true);
        row.picture->shown = m_thumbnails.get(entry.pictures[m_pictureIndex[index]].getImageName());
        for (int column = MapColumn; column < Columns; ++column)
            row.fields[column]->SetText(format_string("%d", numberOf(entry.chosen, column)).c_str());
    }

    void fill()
    {
        const EntryList& list = m_lists[m_work.page];
        const int first = list.bar ? list.bar->currentState : 0;
        for (int i = 0; i < Rows; ++i)
            fillRow(m_rows[i], i < rowCount() && first + i < m_shown.size() ? m_shown[first + i] : NoRow);
        for (int k = 0; k < Columns; ++k)
            m_marks[k]->SetIconFrame(list.rising == k ? ArrowUp : ArrowDown);
    }

    // The boxes stand in the order of the categories, without the closed ones.
    void listEntries(bool fromTop)
    {
        const EntryList& list = m_lists[m_work.page];
        if (m_work.page != BoxPage) {
            m_shown = list.order;
        } else {
            m_shown.clear();
            for (int c = 0; c < BoxContents; ++c)
                for (int i = 0; m_open[c] && i < list.order.size(); ++i)
                    if (boxContent(m_work.entries[list.order[i]].kind.m_variant) == c)
                        m_shown.push_back(list.order[i]);
        }
        if (list.bar) {
            const int more = max(int(m_shown.size()) - rowCount(), 0);
            if (fromTop)
                list.bar->SetResolution(more + 1);
            show(list.bar, more > 0);
        }
        fill();
    }

    void openPage(int page)
    {
        SetFocus(NO_WIDGET_ID);
        int i;
        for (i = 0; i < GenerationPages; ++i) {
            if (m_lists[i].bar)
                show(m_lists[i].bar, false);
            if (m_tabs[i])
                m_tabs[i]->send_message(i == page || !m_work.editable(i) ? widget::WIDGET_SET_STATUS : widget::WIDGET_CLEAR_STATUS,
                                        widget::WIDGET_DIMMED_NODRAW);
        }
        m_work.page = page;
        m_lastTurn = GameTime::Get();
        const bool boxes = page == BoxPage;
        for (i = 0; i < BoxContents; ++i)
            if (m_categories[i])
                show(m_categories[i], boxes);
        for (i = 0; i < Rows; ++i)
            moveRow(m_rows[i], (boxes ? BoxRowTop : RowTop) + RowPitch * i);
        for (i = 0; i < Columns; ++i) {
            std::string title = modText(format_string("RMG.text.dlg.header.%d.name", i).c_str());
            if (i == NameColumn)
                title += format_string(" (%d)", m_lists[page].order.size());
            m_titles[i]->SetText(title.c_str());
        }
        listEntries(false);
    }

    void moveRow(Row& row, int top)
    {
        const int way = top - row.top;
        row.top = top;
        int i;
        for (i = 0; i < row.items.size(); ++i)
            row.items[i]->y += way;
        for (i = 0; i < row.lines.size(); ++i)
            row.lines[i]->y += way;
        for (int column = MapColumn; column < Columns; ++column)
            row.fields[column]->textY += way;
    }

    // Each page gets a full 2.5 seconds on opening (0x10039F0E).
    // Only the kinds in view advance their pictures (0x1003B45A).
    void turnPictures()
    {
        const u32 now = GameTime::Get();
        if (now - m_lastTurn <= PictureTime)
            return;
        m_lastTurn = now;
        for (int i = 0; i < Rows; ++i) {
            if (m_rows[i].entry < 0)
                continue;
            const std::vector<TObjectType>& pictures = m_work.entries[m_rows[i].entry].pictures;
            if (pictures.size() < 2)
                continue;
            const int id = m_rows[i].picture->id;
            unsigned int& current = m_pictureIndex[m_rows[i].entry];
            current = (current + 1) % pictures.size();
            m_rows[i].picture->shown = m_thumbnails.get(pictures[current].getImageName());
            DrawWindow(true, id, id);
        }
    }

    // ------------------------------------------------ what the player does

    // 0x1003B3E0. A second click on the same column turns the list around.
    void sort(int column)
    {
        SetFocus(NO_WIDGET_ID);
        EntryList& list = m_lists[m_work.page];
        const bool rising = list.falling == column;
        sortList(list, column, !rising);
        list.falling = rising ? NoColumn : column;
        list.rising = rising ? column : NoColumn;
        listEntries(true);
    }

    void sortList(EntryList& list, int column, bool falling)
    {
        if (list.order.empty())
            return;
        const int count = list.order.size();
        orderRows(&list.order[0], count, count, Before(m_work.entries, m_names, column));
        if (falling)
            std::reverse(list.order.begin(), list.order.end());
    }

    // At 0x1003B743 either modifier applies to the whole page. Alt takes
    // precedence in 0x1003A0E0 when both keys are down.
    void toggle(int index, int keys)
    {
        SetFocus(NO_WIDGET_ID);
        launch_sample("Button.wav");
        const std::vector<int>& order = m_lists[m_work.page].order;
        const bool enabled = !m_work.entries[index].chosen.m_enabled;
        for (int i = 0; i < order.size(); ++i) {
            bool& chosen = m_work.entries[order[i]].chosen.m_enabled;
            if (keys & MESSAGE_MODIFIER_ALT)
                chosen = !chosen;
            else if (order[i] == index || (keys & MESSAGE_MODIFIER_CONTROL))
                chosen = enabled;
        }
        fill();
    }

    void resetPage(bool dice)
    {
        SetFocus(NO_WIDGET_ID);
        EntryList& list = m_lists[m_work.page];
        for (int i = 0; i < list.order.size(); ++i) {
            GenerationEntry& entry = m_work.entries[list.order[i]];
            entry.chosen = dice ? entry.random() : entry.standard;
        }
        list.falling = list.rising = NoColumn;
        fill();
    }

    void showHelp()
    {
        SetFocus(NO_WIDGET_ID);
        std::string text = modText("RMG.text.dlg.buttons.help.help");
        for (int i = 0; i < GenerationPages; ++i)
            if (m_tabs[i])
                text += std::string("\n\n") + (m_work.editable(i) ? pageText(i, "help") : std::string(unavailablePage(i)));
        GenerationHelp window(m_player, richText(text));
        window.run();
    }

    // 0x100387A0
    bool save()
    {
        SetFocus(NO_WIDGET_ID);
        for (int i = 0; i < m_work.entries.size(); ++i)
            m_work.entries[i].chosen = m_work.entries[i].limited(m_work.entries[i].chosen);
        fill();
        if (!m_work.save()) {
            NormalDialog(modText("RMG.text.dlg.iniError"), NORMAL_DIALOG_DEFAULT);
            return false;
        }
        m_saved = m_work;
        return true;
    }

    // 0x10038840: only the page is kept.
    void leave()
    {
        m_saved.page = m_work.page;
        if (!m_saved.savePage())
            NormalDialog(modText("RMG.text.dlg.iniError"), NORMAL_DIALOG_DEFAULT);
    }

    int press(message& msg)
    {
        const int id = msg.codeY;
        if (id == DiceId || id == StandardId)
            resetPage(id == DiceId);
        else if (id == HelpId)
            showHelp();
        else if (id == OkId) {
            if (save())
                return finish(msg, DIALOG_RETURN_OK);
        } else if (id == CancelId) {
            leave();
            return finish(msg, DIALOG_RETURN_CANCEL);
        } else if (id >= TabId && id < TabId + GenerationPages) {
            // 0x1003BB55 keeps the active page and its thumbnail timer.
            if (!m_work.editable(id - TabId) || m_work.page == id - TabId)
                return MESSAGE_DISPATCH_CONSUME;
            openPage(id - TabId);
        } else if (id >= CategoryId && id < CategoryId + BoxContents) {
            const int category = id - CategoryId;
            SetFocus(NO_WIDGET_ID);
            m_open[category] = !m_open[category];
            updateBoxCategory(*m_categories[category],m_open[category]);
            if (m_hovered == m_categories[category])
                m_hint->SetText(m_hovered->get_help_text());
            listEntries(true);
        } else if (partOf(id) == StandardPart) {
            SetFocus(NO_WIDGET_ID);
            GenerationEntry& entry = m_work.entries[rowOf(id).entry];
            entry.chosen = entry.standard;
            fill();
        } else
            return MESSAGE_DISPATCH_CONSUME;
        DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }

    Row& rowOf(int id) { return m_rows[(id - FirstRowId) / IdsOfRow]; }
    static int partOf(int id)
    {
        return id >= FirstRowId && id < FirstRowId + Rows * IdsOfRow ? (id - FirstRowId) % IdsOfRow : NoPart;
    }

public:
    GenerationWindow(GenerationSettings& settings, int initialPage)
        : FrameWindow(-1, -1, Width, Height), m_saved(settings), m_work(settings),
          m_player(running() ? gpGame->GetLocalPlayerGamePos() : CatalogColorRed), m_hovered(NULL), m_lastTurn(0),
          m_pictureIndex(settings.entries.size(), 0)
    {
        int i;
        for (i = 0; i < m_work.entries.size(); ++i) {
            m_names.push_back(m_work.entries[i].name());
            if (m_work.entries[i].page != NoPage)
                m_lists[m_work.entries[i].page].order.push_back(i);
        }
        for (i = 0; i < GenerationPages; ++i) {
            const bool prisons = i == PrisonPage;
            m_lists[i].falling = prisons ? ValueColumn : TypeColumn;
            sortList(m_lists[i], m_lists[i].falling, !prisons);
        }
        for (i = 0; i < BoxContents; ++i) {
            // 0x1003ABD2. Only the creature boxes start collapsed.
            m_open[i] = i != CreatureBox;
            // A custom object table can omit Pandora's Boxes altogether.
            m_categories[i] = NULL;
        }
        append(new GenerationPanel(0, Width, Height, GenerationPanel::Settings));
        picture(25, 6, 750, 45, NO_WIDGET_ID, "RMG_back.pcx");
        addTabs();
        addButton(720, 550, 55, 32, CancelId, "rmg_cncl.def", "cancel", KEYCODE_ESCAPE, KEYCODE_S);
        addButton(657, 550, 55, 32, OkId, "rmg_okay.def", "ok", KEYCODE_ENTER, KEYCODE_SPACE);
        addButton(88, 550, 55, 32, StandardId, "rmg_dflt.def", "default", KEYCODE_D, CatalogKeyNone);
        addButton(25, 550, 55, 32, DiceId, "RanRand.def", "random", KEYCODE_R, CatalogKeyNone);
        addButton(720, 13, 55, 32, HelpId, "rmg_help.def", "help", KEYCODE_H, CatalogKeyNone);
        // The plugin creates the status bar at 0x100374CF without
        // assigning the available RMG.text.dlg.hintBar.rmc translation.
        picture(151, 549, 498, 34, HintId, "rmghntbr.pcx");
        m_hint = new textWidget(151, 549, 498, 34, "", "smalfont.fnt", font::PRIMARY, HintId, Centered);
        append(m_hint);
        addTitles();
        if (!m_lists[BoxPage].order.empty())
            addCategories();
        for (i = 0; i < Rows; ++i) {
            m_rows[i].top = RowTop + RowPitch * i;
            addRow(m_rows[i], FirstRowId + IdsOfRow * i);
        }
        for (i = 0; i < GenerationPages; ++i)
            addBar(i);
        openPage(initialPage);
    }

    // 0x100339D0. Called by the field that loses the focus.
    void take(int id, const std::string& text)
    {
        GenerationEntry& entry = m_work.entries[rowOf(id).entry];
        numberOf(entry.chosen, partOf(id) - FieldPart) = atoi(text.c_str());
        entry.chosen = entry.limited(entry.chosen);
        fillRow(rowOf(id), rowOf(id).entry);
    }

    // 0x10038539..0x100385A2. DoDialog normally sends mouse movement
    // straight to the window. A move queued behind a right press changes
    // the hint only after the popup has closed.
    virtual void handle_widget_hover(widget* item)
    {
        if (!item || item == m_hovered)
            return;
        m_hovered = item;
        const char* hint = item->get_help_text();
        m_hint->SetText(hint ? hint : "");
        DrawWindow(true, HintId, HintId);
    }

    virtual int handle_message(message& msg)
    {
        turnPictures();
        if (msg.id == MESSAGE_MOUSE_MOVE)
            handle_widget_hover(findWidgetPtr(msg.mouseX, msg.mouseY));
        if (msg.id != MESSAGE_WIDGET || msg.codeY == NO_WIDGET_ID)
            return FrameWindow::handle_message(msg);
        const int id = msg.codeY;
        const int rowPart = partOf(id);
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            return press(msg);
        case widget::WIDGET_SELECT:
            if (id >= TitleId && id < TitleId + Columns) {
                sort(id - TitleId);
            } else if (rowPart == CheckPart || rowPart == PicturePart || rowPart == NamePart)
                toggle(rowOf(id).entry, msg.qualifier);
            else if (rowPart < FieldPart)
                break;
            DrawWindow(true);
            return MESSAGE_DISPATCH_CONSUME;
        case widget::WIDGET_RIGHT_SELECT:
            // 0x10038505 reads only RightClick. The checkboxes and box
            // categories have just a rollover (0x100391C3, 0x1003ADDD).
            // Do not fall back to that text for a popup.
            if (rowPart == CheckPart || (id >= CategoryId && id < CategoryId + BoxContents))
                return MESSAGE_DISPATCH_CONSUME;
            if (rowPart == PicturePart || rowPart == NamePart) {
                const int index = rowOf(id).entry;
                explain(m_work.entries[index], m_pictureIndex[index]);
            } else if (widget* item = GetWidget(id)) {
                // 0x10038525 uses the game's normal popup for button help.
                if (const char* text = item->get_rclick_text())
                    NormalDialog(richText(text).c_str(), NORMAL_DIALOG_POPUP);
            }
            return MESSAGE_DISPATCH_CONSUME;
        }
        return FrameWindow::handle_message(msg);
    }

    void run() { FrameWindow::show(); }
};

void NumberField::OnKillFocus()
{
    textEntryWidget::OnKillFocus();
    static_cast<GenerationWindow*>(parentWindow)->take(id, Text);
}

}

widget* selectionPanel(int left, int width, int height)
{
    return new GenerationPanel(left, width, height, GenerationPanel::Selection);
}

void generationSettings()
{
    if (!prepareMenu())
        return;
    GenerationSettings& settings = GenerationSettings::get();
    // Without entries the log says why.
    if (settings.entries.empty())
        return;
    const int page = settings.openingPage();
    if (page == NoPage) {
        NormalDialog(unavailablePage(settings.entries.front().page),NORMAL_DIALOG_DEFAULT);
        return;
    }
    GenerationWindow window(settings,page);
    window.run();
}
}
