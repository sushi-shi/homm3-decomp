// The starting town and hero in RMG_CustomizeObjectProperties.era.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "advmgr.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "font.h"
#include "game.h"
#include "gamecontext.h"
#include "global.h"
#include "herotraits.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "singleselectionpopups.h"
#include "singleselectionwindow.h"
#include "era.h"
#include "era_generation.h"
#include "bridge.h"
#include "era_map_selection.h"
#include "era_panels.h"
#include "era_profile.h"
#include "era_window.h"

#include <algorithm>
#include <stdio.h>

namespace Era {
CNetPlayerHandlerPlayer& MapSelection::seat(int pos)
{
    CNetPlayerHandlerPlayer* human = m_players.GetPlayerInPos(pos);
    return human ? *human : *m_players.GetCompPlayerInPos(pos);
}

THeroID MapSelection::selected(int pos)
{
    const CNetPlayerHandlerPlayer& player = seat(pos);
    int index = player.m_heroIndex;
    if (index < 0 || index >= player.m_availableHeroesCount || index >= MAX_AVAILABLE_HEROES)
        return eHeroNone;
    THeroID id = player.m_availableHeroes[index];
    return id >= 0 && id < kNumHeroes ? id : eHeroNone;
}

void MapSelection::clear(int pos)
{
    CNetPlayerHandlerPlayer& player = seat(pos);
    player.m_availableHeroesCount = 0;
    player.m_heroIndex = DEFAULT_HERO_INDEX;
    m_candidates[pos].clear();
}

void MapSelection::add(int pos, THeroID id)
{
    CNetPlayerHandlerPlayer& player = seat(pos);
    m_candidates[pos].push_back(id);
    if (player.m_availableHeroesCount < MAX_AVAILABLE_HEROES)
        player.m_availableHeroes[player.m_availableHeroesCount++] = id;
}

void MapSelection::rebuild(TSingleSelectionWindow& window, const THeroID* remembered)
{
    GenerationSelection input = {0};
    input.generated = window.m_randomMapSelected;
    int pos;
    for (pos = 0; pos < kNumPlayers; ++pos) {
        input.towns[pos] = gpGame->sSetup.playerPos[pos] < 0 ? eTownNeutral : window.GetDisplayTown(pos);
        input.chosen[pos] = selected(pos);
        input.remembered[pos] = remembered ? remembered[pos] : eHeroNone;
        clear(pos);
    }
    if (!menuRevision() && !prepareMenu())
        return;

    std::bitset<kNumHeroes> roster;
    if (input.generated && !generationHeroes(window.m_commonInstallLevel == GAME_CONTEXT_ROE, roster))
        return;
    const std::bitset<kNumHeroes>& allowed = window.m_localHeader.m_header.m_availableHeroes;
    const bool restricted = input.generated && allowed.any();
    typedef std::map<THeroID, CMapHeaderData::t_hero_customization> Setups;
    const Setups& setups = gpGame->sMapHeader.m_heroPlayerSetups;
    int id;
    for (id = 0; id < kNumHeroes; ++id) {
        input.classes[id] = akHeroTraits[id].m_class;
        input.roster[id] = roster[id];
        input.preview[id] = !restricted || allowed[id];
        if (gpGame->heroAllocInfo[id] != hero::HERO_AVAILABILITY_FREE)
            continue;
        Setups::const_iterator it = setups.find(THeroID(id));
        input.players[id] = it == setups.end() ? 255 : int(it->second.m_players.to_ulong());
    }
    GenerationSelectionResult result = {{0}};
    if (!queryMenu(input, result))
        return;

    // Unavailable heroes and per-color bans are hard constraints of
    // the map. A custom class assignment cannot lift those constraints.
    for (id = 0; id < kNumHeroes; ++id)
        if (result.players[id] & ~input.players[id]) {
            report("GenerationSelection requested a reserved hero");
            return;
        }
    for (pos = 0; pos < kNumPlayers; ++pos) {
        if (input.towns[pos] == eTownNeutral)
            continue;
        for (id = 0; id < kNumHeroes; ++id)
            if (result.players[id] & (1 << pos))
                add(pos, THeroID(id));
        select(pos, THeroID(result.chosen[pos]));
    }
}

bool MapSelection::taken(int pos, THeroID id)
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (i != pos && gpGame->sSetup.playerPos[i] >= 0 && selected(i) == id)
            return true;
    return false;
}

// The last slot doubles as a window into the rest of the list. Rebuilding
// the list therefore has to preserve a choice by hero ID, not by index.
bool MapSelection::select(int pos, THeroID id)
{
    CNetPlayerHandlerPlayer& player = seat(pos);
    if (id == eHeroNone) {
        player.m_heroIndex = DEFAULT_HERO_INDEX;
        return true;
    }
    const std::vector<THeroID>& heroes = m_candidates[pos];
    if (std::find(heroes.begin(), heroes.end(), id) == heroes.end() || taken(pos, id))
        return false;
    for (int i = 0; i < player.m_availableHeroesCount && i < MAX_AVAILABLE_HEROES; ++i) {
        if (player.m_availableHeroes[i] == id) {
            player.m_heroIndex = i;
            return true;
        }
    }
    if (player.m_availableHeroesCount != MAX_AVAILABLE_HEROES)
        return false;
    player.m_availableHeroes[MAX_AVAILABLE_HEROES - 1] = id;
    player.m_heroIndex = MAX_AVAILABLE_HEROES - 1;
    return true;
}

void MapSelection::advance(int pos, int step)
{
    const std::vector<THeroID>& heroes = m_candidates[pos];
    const THeroID id = selected(pos);
    int index = std::find(heroes.begin(), heroes.end(), id) - heroes.begin();
    if (index == heroes.size() && step > 0)
        index = -1;
    for (index += step; index >= 0 && index < heroes.size(); index += step)
        if (select(pos, heroes[index]))
            return;
    select(pos, eHeroNone);
}

// 0x10014900. Exclude the other seats' choices before dividing into pages.
int MapSelection::page(int pos, int requested, THeroID (&shown)[PageSize])
{
    const std::vector<THeroID>& choices = m_candidates[pos];
    std::vector<THeroID> available;
    for (unsigned int i = 0; i < choices.size(); ++i)
        if (!taken(pos, choices[i]))
            available.push_back(choices[i]);
    const int last = (int(available.size()) - 1) / PageSize;
    const int page = max(0, min(requested, last));
    for (int index = 0; index < PageSize; ++index) {
        const int offset = page * PageSize + index;
        shown[index] = offset < available.size() ? available[offset] : eHeroNone;
    }
    return page;
}

static bool seatChoice(int pos, bool original, const CNetPlayerHandlerPlayer& player,
                       GenerationSeat& input, GenerationSeatResult& result)
{
    input.player = pos;
    input.original = original;
    input.legal = gpGame->sMapHeader.PlayerSlotAttributes[pos].legal_alignments;
    input.town = player.m_townType;
    input.bonus = player.m_startBonusIndex;
    if ((!menuRevision() && !prepareMenu()) || !queryMenu(input, result))
        return false;
    if ((result.legal & ~input.legal) ||
        (result.town != input.town && result.town >= 0 && !(result.legal & (1 << result.town)))) {
        report("GenerationSeat selected a town outside the map's allowed alignments");
        return false;
    }
    return true;
}

namespace {
// 0x10014630 and 0x10015690. Both panels have six rows. The random
// picture occupies the top left corner above the list in each panel.
//
//     +---------+  +------------+
//     | ?       |  | ?          |
//     | 0  1  2 |  | 0  1  2  3 |
//     | 3  4  5 |  | 4  5  6  7 |
//     | 6  7  8 |  |    ...     |
//     |         |  | 16 ...  19 |
//     +---------+  +------------+
enum {
    PortraitWidth = SMALL_HERO_PORTRAIT_WIDTH, PortraitHeight = SMALL_HERO_PORTRAIT_HEIGHT,
    HorizontalStep = PortraitWidth + 3, VerticalStep = PortraitHeight + 3,
    Inset = 18, TownPanel = 3 * HorizontalStep + 2 * Inset - 3,
    HeroPanel = 4 * HorizontalStep + 2 * Inset - 3, HeroLeft = TownPanel + 8,
    PanelHeight = 6 * VerticalStep + 2 * Inset - 3
};

class PortraitSlots : public border {
    int m_columns;
public:
    PortraitSlots(int left, int columns)
        : border(left, 0, columns * HorizontalStep, PanelHeight, NO_WIDGET_ID, widget::BORDER),
          m_columns(columns)
    {
        status &= ~WIDGET_ACTIVE;
    }

    virtual void Draw() const
    {
        Bitmap16Bit& picture = *gpWindowManager->screenBitmap;
        for (int row = 0; row < 6; ++row) {
            for (int column = 0; column < m_columns; ++column) {
                int left = parentWindow->x + x + Inset + column * HorizontalStep;
                int top = parentWindow->y + Inset + row * VerticalStep;
                shiftLight(picture, left, top, PortraitWidth - 1, 1, -50);
                shiftLight(picture, left, top + 1, 1, PortraitHeight - 2, -50);
                shiftLight(picture, left + 1, top + PortraitHeight - 1, PortraitWidth - 1, 1, 50);
                shiftLight(picture, left + PortraitWidth - 1, top + 1, 1, PortraitHeight - 2, 50);
            }
        }
    }
};

class SelectionWindow : public FrameWindow {
    enum { RandomTown = 100, FirstTown, RandomHero = 300, FirstHero = 400 };
    TSingleSelectionWindow& m_window;
    MapSelection& m_selection;
    int m_pos;
    bool m_heroes;
    int m_page;
    int m_closeOnRelease;
    THeroID m_shown[MapSelection::PageSize];
    widget* m_townMark[kNumTownTypes + 1];
    widget* m_heroMark[MapSelection::PageSize + 1];
    bitmapBorder* m_portraits[MapSelection::PageSize];

    widget* mark(int left, int top)
    {
        outline(left - 1, top - 1, PortraitWidth + 2, PortraitHeight + 2, NO_WIDGET_ID, screenColor(FrameColor));
        widget* item = Widgets.back();
        item->hide();
        return item;
    }

    void towns()
    {
        const bool change = m_window.CanChooseTown(m_pos);
        GenerationSeat input = {0};
        GenerationSeatResult result = {0};
        const int legal = seatChoice(m_pos, m_window.m_commonInstallLevel == GAME_CONTEXT_ROE,
                                     m_selection.seat(m_pos), input, result) ? result.legal : 0;
        m_townMark[0] = NULL;
        if (change) {
            append(new bitmapBorder(Inset, Inset, PortraitWidth, PortraitHeight, RandomTown,
                                    "HPSRAND0.PCX", widget::BITMAP_BORDER));
            m_townMark[0] = mark(Inset, Inset);
        }
        int next = change ? 3 : 0;
        for (int i = 0; i < kNumTownTypes; ++i) {
            m_townMark[i + 1] = NULL;
            if (!(legal & (1 << i)))
                continue;
            const int left = Inset + next % 3 * HorizontalStep;
            const int top = Inset + next / 3 * VerticalStep;
            ++next;
            iconWidget* town = new iconWidget(left, top, PortraitWidth, PortraitHeight,
                                              FirstTown + i, "ITPA.def", i * 2 + 2);
            append(town);
            town->enable(change);
            m_townMark[i + 1] = mark(left, top);
        }
    }

    void heroes()
    {
        append(new bitmapBorder(HeroLeft + Inset, Inset, PortraitWidth, PortraitHeight,
                                RandomHero, "HPSRAND1.PCX", widget::BITMAP_BORDER));
        m_heroMark[0] = mark(HeroLeft + Inset, Inset);
        for (int i = 0; i < MapSelection::PageSize; ++i) {
            const int left = HeroLeft + Inset + i % 4 * HorizontalStep;
            const int top = Inset + (1 + i / 4) * VerticalStep;
            m_portraits[i] = new bitmapBorder(left, top, PortraitWidth, PortraitHeight,
                                              FirstHero + i, "HPSRAND1.PCX", widget::BITMAP_BORDER);
            append(m_portraits[i]);
            m_heroMark[i + 1] = mark(left, top);
        }
    }

    void refresh(int page)
    {
        const TTownType town = m_window.GetDisplayTown(m_pos);
        int i;
        for (i = -1; i < kNumTownTypes; ++i)
            if (m_townMark[i + 1])
                m_townMark[i + 1]->set_visible(town == i);
        if (!m_heroes)
            return;
        const THeroID current = m_selection.selected(m_pos);
        m_heroMark[0]->set_visible(current == eHeroNone);
        m_page = m_selection.page(m_pos, page, m_shown);
        for (i = 0; i < MapSelection::PageSize; ++i) {
            const THeroID id = m_shown[i];
            if (id == eHeroNone)
                m_portraits[i]->hide();
            else {
                m_portraits[i]->SetImage(akHeroTraits[id].m_small_portrait_name);
                m_portraits[i]->show();
            }
            m_heroMark[i + 1]->set_visible(id != eHeroNone && id == current);
        }
    }

    // Apply on press. A town stays open for the choice of hero, and a
    // hero (or a town without a hero) closes the window on release.
    bool pick(int id)
    {
        if (id >= RandomTown && id < FirstTown + kNumTownTypes && m_window.CanChooseTown(m_pos)) {
            m_window.UpdateTown(m_pos, TTownType(id - FirstTown), true);
            m_page = 0;
            if (!m_heroes)
                m_closeOnRelease = id;
        } else if (m_heroes && (id == RandomHero ||
                   (id >= FirstHero && id < FirstHero + MapSelection::PageSize))) {
            if (m_selection.select(m_pos, id == RandomHero ? eHeroNone : m_shown[id - FirstHero]))
                m_closeOnRelease = id;
        } else {
            return false;
        }
        refresh(m_page);
        DrawWindow(true);
        return true;
    }

public:
    SelectionWindow(TSingleSelectionWindow& window, int pos, bool showHeroes)
        : FrameWindow(window.x + 48, -1, showHeroes ? HeroLeft + HeroPanel : TownPanel, PanelHeight, false),
          m_window(window), m_selection(window.m_selection), m_pos(pos), m_heroes(showHeroes),
          m_page(0), m_closeOnRelease(NO_WIDGET_ID)
    {
        append(selectionPanel(0, TownPanel, PanelHeight));
        append(new PortraitSlots(0, 3));
        if (m_heroes) {
            append(selectionPanel(HeroLeft, HeroPanel, PanelHeight));
            append(new PortraitSlots(HeroLeft, 4));
            heroes();
        }
        towns();
        refresh(0);
    }

    virtual int handle_message(message& msg)
    {
        int steps = takeWheel();
        if (msg.id == MESSAGE_KEY_DOWN) {
            if (msg.codeX == KEYCODE_ESCAPE)
                return finish(msg, DIALOG_RETURN_CANCEL);
            if (msg.codeX == KEYCODE_LEFT || msg.codeX == KEYCODE_PAGE_UP)
                steps = 1;
            if (msg.codeX == KEYCODE_RIGHT || msg.codeX == KEYCODE_PAGE_DOWN)
                steps = -1;
        }
        if (steps && m_heroes) {
            refresh(m_page - steps);
            DrawWindow(true);
        }
        if (msg.id == MESSAGE_LEFT_BUTTON_DOWN &&
                (msg.mouseX < x || msg.mouseX >= x + width || msg.mouseY < y || msg.mouseY >= y + height))
            return finish(msg, DIALOG_RETURN_CANCEL);
        if (msg.id == MESSAGE_WIDGET && msg.codeY != NO_WIDGET_ID) {
            const int id = msg.codeY;
            if (msg.codeX == widget::WIDGET_SELECT && pick(id))
                return MESSAGE_DISPATCH_CONSUME;
            if (msg.codeX == widget::WIDGET_DESELECT && id == m_closeOnRelease)
                return finish(msg, DIALOG_RETURN_ACCEPT);
            if (msg.codeX == widget::WIDGET_RIGHT_SELECT && id >= FirstTown && id < FirstTown + kNumTownTypes) {
                const TTownType town = TTownType(id - FirstTown);
                CTownDlg detail(true);
                if (detail.CreateWin(m_window.TownPix, town * 2 + 2, town))
                    detail.DoModal(false);
                return MESSAGE_DISPATCH_CONSUME;
            }
        }
        return FrameWindow::handle_message(msg);
    }
    void run() { show(); }
};
}

void MapSelection::choose(TSingleSelectionWindow& window, int pos, bool heroes)
{
    SelectionWindow dialog(window, pos, heroes);
    dialog.run();
}

// 0x10018350, 0x100185D0 and 0x10019280. As with the generation settings,
// the launcher's profile takes the place of Runtime\PluginSettings.
static std::string selectionFile()
{
    return std::string(profileDirectory() ? profileDirectory() : ".") + "\\MapSelection.ini";
}

static int number(const std::string& path, const char* section, const char* key, int fallback)
{
    char text[64];
    int value;
    GetPrivateProfileStringA(section, key, "", text, sizeof(text), path.c_str());
    return sscanf(text, "%d", &value) == 1 ? value : fallback;
}

bool MapSelection::remember()
{
    const std::string path = selectionFile();
    const int enabled = number(path, "XXL", "RememberSettings", -1);
    if (enabled == -1)
        setRemember(false);
    return enabled != 0 && enabled != -1;
}

bool MapSelection::setRemember(bool on)
{
    const std::string path = selectionFile();
    return WritePrivateProfileStringA("XXL", "RememberSettings", on ? "1" : "0", path.c_str()) != 0;
}

// A change of map size or a visit to another pane must not restore the
// saved choices again. Restore towns before constructing hero lists and
// resolve the saved IDs only once every list has been rebuilt.
bool MapSelection::restore(bool conflux, THeroID (&heroes)[kNumPlayers])
{
    if (!m_firstRandomMap)
        return false;
    m_firstRandomMap = false;
    if (!remember())
        return false;
    const std::string path = selectionFile();
    const bool saved = number(path, "XXL", "Version", 0) == 1;
    for (int i = 0; i < kNumPlayers; ++i) {
        heroes[i] = eHeroNone;
        if (!saved || gpGame->sSetup.playerPos[i] < 0)
            continue;
        char section[16];
        sprintf(section, "Player%d", i);
        CNetPlayerHandlerPlayer& player = seat(i);
        GenerationSeat input = {0};
        input.saved = true;
        input.savedTown = number(path, section, "Town", -1);
        input.savedHero = number(path, section, "Hero", -1);
        input.savedBonus = number(path, section, "Bonus", -1);
        GenerationSeatResult result = {0};
        if (seatChoice(i, !conflux, player, input, result)) {
            player.m_townType = TTownType(result.town);
            player.m_startBonusIndex = result.bonus;
            heroes[i] = THeroID(result.hero);
        }
    }
    return true;
}

bool MapSelection::save()
{
    const std::string path = selectionFile();
    std::string text = "[XXL]\r\nRememberSettings=1\r\nVersion=1\r\n";
    for (int i = 0; i < kNumPlayers; ++i) {
        const CNetPlayerHandlerPlayer& player = seat(i);
        char row[100];
        sprintf(row, "[Player%d]\r\nTown=%d\r\nHero=%d\r\nBonus=%d\r\n",
                i, int(player.m_townType), int(selected(i)), player.m_startBonusIndex);
        text += row;
    }
    return replaceFile(path.c_str(), text);
}
}
