#include <stdio.h>

#include "struct.h"
#include "drawfix.h"
#include "textresource.h"
#include "includes.h"
#include "window.h"
#include "widget.h"
#include "button.h"
#include "terrain.h"
#include "adventuremapwindow.h"

#include "advmgr.h"
#include "border.h"
#include "bottomviewsubwindow.h"
#include "forcefeedback.h"
#include "customcampaign.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "prefs.h"
#include "puzzlewindow.h"
#include "quest.h"
#include "remote.h"
#include "seerhut.h"
#include "resourcedisplay.h"
#include "resourcemanager.h"
#include "systemoptionswindow.h"
#include "text.h"
#include "textntry.h"
#include "textwdgt.h"
#include "town.h"
#include "townmgr_globals.h"
#include "winmgr.h"

// The hero strip has a movement bar on the left and a mana bar on the right.
// The town strip contains only the portraits.
enum ELocatorLayout {
    // The panel stands at the right of the right margin, which each x adds.
    HERO_STRIP_LEFT = 609,
    TOWN_STRIP_LEFT = 747,
    BUTTONS_LEFT = 679,
    BUTTONS_MIDDLE = BUTTONS_LEFT + 32,
    LOCATOR_TOP = 212,
    LOCATOR_ROW_HEIGHT = 32,
    LOCATOR_PORTRAIT_WIDTH = 48,
    LOCATOR_BAR_WIDTH = 8,
    HERO_PORTRAIT_LEFT = HERO_STRIP_LEFT + LOCATOR_BAR_WIDTH,
    HERO_STRIP_WIDTH = LOCATOR_PORTRAIT_WIDTH + 2 * LOCATOR_BAR_WIDTH,
    SELECTION_PANEL_LEFT = 605
};

// GoSolo remembers the local player's position while the computer plays.
bool gbGoSoloTest = false;
bool gbGoSolo = false;
i32 giSoloPos = 0;

// Cheat codes use the second alphabet for ROT13.
const char* TCheatCode::a = "abcdefghijklmnopqrstuvwxyz";
const char* TCheatCode::b = "nopqrstuvwxyzabcdefghijklm";

i32 TAdventureMapWindow::Open(i32 zOrder, bool update)
{
    // Windows adds a mouse enclosure for force feedback.
    i32 result = heroWindow::Open(zOrder, update);
    if (result == 0) {
        RECT area;
        area.left = -screenMargin();
        area.top = 0;
        area.right = SCREEN_WIDTH + screenMargin();
        area.bottom = SCREEN_HEIGHT;
        try {
            m_immersion = new force_feedback::t_enclosure(area, 10000, 16, 10000, true, false);
            m_immersion->start();
        }
        catch (const force_feedback::t_enclosure::t_create_failure&) {
        }
    }
    return result;
}

void TAdventureMapWindow::Close(bool update)
{
    delete m_immersion;
    m_immersion = NULL;
    heroWindow::Close(update);
}

// Never called.
// The executive uses heroWindow::Sleep, which counts nested sleeps.
void TAdventureMapWindow::SleepAllWidgets(bool put_to_sleep)
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        (*it)->sleep(put_to_sleep);
}

static void CheckAdvCheatCode(std::string& chatString)
{
    static const char trinityCode[] = "ajpgevavgl";
    static const char agentsCode[] = "ajpntragf";
    static const char lotsOfGunsCode[] = "ajpybgfbsthaf";
    static const char neoCode[] = "ajparb";
    static const char followTheWhiteRabbitCode[] = "ajpsbyybjgurjuvgrenoovg";
    static const char nebuchadnezzarCode[] = "ajparohpunqarmmne";
    static const char morpheusCode[] = "ajpzbecurhf";
    static const char oracleCode[] = "ajpbenpyr";
    static const char whatIsTheMatrixCode[] = "ajpjungvfgurzngevk";
    static const char ignoranceIsBlissCode[] = "ajpvtabenaprvfoyvff";
    static const char theConstructCode[] = "ajpgurpbafgehpg";
    static const char bluePillCode[] = "ajpoyhrcvyy";
    static const char redPillCode[] = "ajperqcvyy";
    static const char thereIsNoSpoonCode[] = "ajpgurervfabfcbba";
    static const char zionCode[] = "ajpmvba";
    static const char phisherPriceCode[] = "ajpcuvfurecevpr";
    hero* currentHero = gpGame->GetCurrHero();
    i32 i;
    bool cheatUsed = false;
    TCheatCode code(chatString.c_str());

    if (code.compare(trinityCode)
        && currentHero) {
        cheatUsed = true;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (currentHero->heroArmy.armies[i] == eCreatureNone)
                currentHero->heroArmy.Add(eCreatureArchangel, 5, i);
        }
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(agentsCode)
               && currentHero) {
        cheatUsed = true;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (currentHero->heroArmy.armies[i] == eCreatureNone)
                currentHero->heroArmy.Add(eCreatureBlackKnight, 10, i);
        }
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(lotsOfGunsCode)
               && currentHero) {
        cheatUsed = true;
        if (!currentHero->HasArtifact(eArtifactAmmoCart)) {
            currentHero->GiveArtifact(eArtifactAmmoCart, false, false);
        }
        if (!currentHero->HasArtifact(eArtifactBallista)) {
            currentHero->GiveArtifact(eArtifactBallista, false, false);
        }
        if (!currentHero->HasArtifact(eArtifactFirstAidTent)) {
            currentHero->GiveArtifact(eArtifactFirstAidTent, false, false);
        }
    } else if (code.compare(neoCode)
               && currentHero) {
        cheatUsed = true;
        i32 increment = currentHero->GetExperienceIncrement();
        currentHero->GiveExperience(increment);
    } else if (code.compare(followTheWhiteRabbitCode)
               && currentHero) {
        cheatUsed = true;
        currentHero->flags |= hero::HERO_FLAG_CHEAT_LUCK;
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(nebuchadnezzarCode)
               && currentHero) {
        cheatUsed = true;
        // Retail bug: this cheat doesn't redraw the hero's movement bar or
        // the route arrows. They show the old movement until something else
        // refreshes them. The level cheat above leaves the hero's old skills
        // in the info box in the same way.
        currentHero->flags |= hero::HERO_FLAG_CHEAT_MOVEMENT;
        currentHero->currMobility = currentHero->GetMobility();
        currentHero->maxMobility = currentHero->currMobility;
    } else if (code.compare(morpheusCode)
               && currentHero) {
        cheatUsed = true;
        currentHero->flags |= hero::HERO_FLAG_CHEAT_MORALE;
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(oracleCode)) {
        cheatUsed = true;
        gpCurPlayer->extraPuzzlePieces = TPuzzleWindow::PUZZLE_PIECE_COUNT;
        gpAdvManager->ViewPuzzle();
    } else if (code.compare(whatIsTheMatrixCode)) {
        cheatUsed = true;
        for (i32 level = 0; level < gpGame->GetNumMapLevels(); level++)
            // Retail bug: the radius is too short for the largest map. Six
            // tiles in the bottom right corner of each level stay hidden.
            gpGame->SetVisibility(0, 0, level, giCurPlayer, CHEAT_VISIBILITY_RADIUS, false);
        if (currentHero)
            gpAdvManager->Reseed();
        gpAdvManager->RedrawAdvScreen();
    } else if (code.compare(ignoranceIsBlissCode)) {
        cheatUsed = true;
        for (i32 level = 0; level < gpGame->GetNumMapLevels(); level++)
            gpGame->ResetVisibility(0, 0, level, NO_PLAYER,
                                    CHEAT_VISIBILITY_RADIUS);
        gpGame->ResetAllPlayerVisibility();
        if (currentHero)
            gpAdvManager->Reseed();
        gpAdvManager->RedrawAdvScreen();
    } else if (code.compare(theConstructCode)) {
        cheatUsed = true;
        for (i = 0; i < NUM_RESOURCES; i++)
            gpCurPlayer->resources[i] +=
                i == GOLD ? CHEAT_GOLD_BONUS : CHEAT_RESOURCE_BONUS;
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
    } else if (code.compare(bluePillCode)) {
        cheatUsed = true;
        CheckEndGame(END_GAME_FORCE_DEFEAT);
    } else if (code.compare(redPillCode)) {
        cheatUsed = true;
        CheckEndGame(END_GAME_FORCE_VICTORY);
    } else if (code.compare(thereIsNoSpoonCode)
               && currentHero) {
        cheatUsed = true;
        // Retail bug: this lowers the points of a hero who has more.
        currentHero->mana = CHEAT_SPELL_POINTS;
        if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
            currentHero->GiveArtifact(type_artifact(eArtifactSpellbook));
        }
        for (i = 0; i < kNumSpells; i++)
            currentHero->AddSpell(i);
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(zionCode)) {
        cheatUsed = true;
        townCheat = !townCheat;
    } else if (code.compare(phisherPriceCode)) {
        ResourceManager::SaturatedGraphicsEasterEgg = !ResourceManager::SaturatedGraphicsEasterEgg;
        if (!ResourceManager::SaturatedGraphicsEasterEgg)
            ResourceManager::RemapGraphics();
        else
            ResourceManager::SaturateGraphics();
        gpAdvManager->RedrawAdvScreen();
    }

    if (cheatUsed) {
#if HOMM3_FIX_DRAWING
        // The original draws the hero's new spell points and movement in
        // memory only.
        gpAdvManager->advWindow->UpdateHeroLocator(-1, true, true);
#endif
        chatString = (*GameText)[GENERAL_TEXT_CHEATER];
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
    }
}

class CAdventurMapChatEdit : public CGameChatEdit {
public:
    CAdventurMapChatEdit(
        i32 textWidgetX, i32 textWidgetY, i32 textWidgetWidth,
        i32 textWidgetHeight, i32 textStringSize, const char* textString,
        const char* textFontName, i32 colorIndex, font::EJustify justification,
        const char* backgroundIconName, i32 backgroundFrame, i32 textWidgetId,
        i32 textWidgetStyle, i32 iReadType, i32 textInsetX, i32 textInsetY)
        : CGameChatEdit(textWidgetX, textWidgetY, textWidgetWidth,
                        textWidgetHeight, textStringSize, textString,
                        textFontName, colorIndex, justification,
                        backgroundIconName, backgroundFrame, textWidgetId,
                        textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }

    // "gosolo" enables automatic combat and saves the local player's position.
    virtual void SendChat(const char* sChat, i32 toWho)
    {
        std::string chatString = sChat;

        if (!gpGame->IsMultiplayer())
            CheckAdvCheatCode(chatString);

        if (chatString == "gosolo") {
            if (!gbRemoteOn)
                giCurWatchPlayerBit = ALL_PLAYERS_MASK;
            gbGoSolo = true;
            giSoloPos = gpGame->GetLocalPlayerGamePos();
            gConfig.AutoBallista = 1;
            gConfig.AutoCatapult = 1;
            gConfig.AutoCreatures = 1;
            gConfig.AutoFirstAidTent = 1;
            gConfig.AutoSpells = 1;
            gConfig.iCombatSpeed = COMBAT_SPEED_FAST;
            gConfig.walkSpeed[0] = TSystemOptionsWindow::HERO_SPEED_JUMP;
            gConfig.walkSpeed[1] = TSystemOptionsWindow::HERO_SPEED_JUMP;
        }

        ::SendChat(chatString.c_str(), toWho);
        SendChatCleanup();
    }
};

TAdventureMapWindow::TAdventureMapWindow()
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, BACKDROP | WIDE_MAP),
      topHero(0),
      topTown(0),
      m_immersion(NULL)
{
    animate_in_background = false;
    ChatTextWidget = NULL;

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new border(
        mapViewLeft(), ADVENTURE_VIEW_TOP,
        mapViewWidth(), ADVENTURE_VIEW_HEIGHT, MAP_ID, widget::BORDER));
    MapWidget = Widgets.back();
    Widgets.push_back(new border(
        ADVENTURE_RADAR_LEFT + screenMargin(), ADVENTURE_RADAR_TOP,
        ADVENTURE_RADAR_SIZE, ADVENTURE_RADAR_SIZE, RADAR_ID, widget::BORDER));
    RadarWidget = Widgets.back();
    Widgets.push_back(new border((SELECTION_PANEL_LEFT + screenMargin()), 389, 188, 182,
                                 SELECTION_WINDOW_ID, widget::BORDER));

    button* newButton = new button(
        (BUTTONS_LEFT + screenMargin()), 196, 32, 32, KINGDOM_OVERVIEW_ID,
        "iam002.def");
    newButton->set_hotkey(KEYCODE_K);
    Widgets.push_back(newButton);

    newButton = new button(
        (BUTTONS_MIDDLE + screenMargin()), 196, 32, 32, ELEVATION_TOGGLE_ID,
        "iam010.def");
    newButton->set_hotkey(KEYCODE_U);
    Widgets.push_back(newButton);

    newButton = new button(
        (BUTTONS_LEFT + screenMargin()), 228, 32, 32, QUEST_LOG_ID,
        "iam004.def");
    newButton->set_hotkey(KEYCODE_Q);
    Widgets.push_back(newButton);

    newButton = new button(
        (BUTTONS_MIDDLE + screenMargin()), 228, 32, 32, SLEEP_ID,
        "iam005.def");
    newButton->set_hotkey(KEYCODE_Z);
    Widgets.push_back(newButton);

    newButton = new button(
        (BUTTONS_LEFT + screenMargin()), 260, 32, 32, MOVE_ID,
        "iam006.def");
    newButton->set_hotkey(KEYCODE_M);
    Widgets.push_back(newButton);

    newButton = new button(
        (BUTTONS_MIDDLE + screenMargin()), 260, 32, 32, CAST_SPELL_ID,
        "iam007.def");
    newButton->set_hotkey(KEYCODE_C);
    Widgets.push_back(newButton);

    newButton = new button(
        (BUTTONS_LEFT + screenMargin()), 292, 32, 32, ADVENTURE_OPTIONS_ID,
        "iam008.def");
    newButton->set_hotkey(KEYCODE_A);
    Widgets.push_back(newButton);

    newButton = new button(
        (BUTTONS_MIDDLE + screenMargin()), 292, 32, 32, SYSTEM_OPTIONS_ID,
        "iam009.def");
    newButton->set_hotkey(KEYCODE_O);
    Widgets.push_back(newButton);

    newButton = new button(
        (BUTTONS_LEFT + screenMargin()), 324, 64, 32, NEXT_HERO_ID,
        "iam000.def");
    newButton->set_hotkey(KEYCODE_H);
    Widgets.push_back(newButton);

    newButton = new button(
        (BUTTONS_LEFT + screenMargin()), 356, 64, 32, END_TURN_ID,
        "iam001.def");
    newButton->set_hotkey(KEYCODE_E);
    Widgets.push_back(newButton);

    Widgets.push_back(new button(
        (HERO_STRIP_LEFT + screenMargin()), 196, HERO_STRIP_WIDTH, 16, HERO_UP_ID,
        "iam012.def"));
    Widgets.push_back(new button(
        (HERO_STRIP_LEFT + screenMargin()), 372, HERO_STRIP_WIDTH, 16, HERO_DOWN_ID,
        "iam013.def"));

    // Portraits and selection markers share the same button positions.
    i32 buttonWidth;
    i32 buttonHeight;
    i32 rowHeight;
    i32 i;
    i32 buttonX;
    i32 buttonY;
    i32 widgetId;
    // Never read.
    // This string lives through widget creation but stays empty.
    std::string unusedText;

    buttonX = (HERO_PORTRAIT_LEFT + screenMargin());
    buttonY = LOCATOR_TOP;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_PORTRAIT_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = HERO_0_ID;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        m_heroPortraits[i] = new bitmapBorder(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId, NULL, widget::BITMAP_BORDER);
        Widgets.push_back(m_heroPortraits[i]);
        ++widgetId;
        buttonY += rowHeight;
    }

    buttonY = LOCATOR_TOP;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        m_heroLocators[i] = new bitmapBorder(
            buttonX, buttonY, buttonWidth, buttonHeight,
            HERO_LOCATOR_0_ID + i, NULL, widget::BITMAP_BORDER);
        Widgets.push_back(m_heroLocators[i]);
        buttonY += rowHeight;
    }

    buttonX = (HERO_STRIP_LEFT + screenMargin()) + 1;
    buttonY = LOCATOR_TOP + 1;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_BAR_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = HERO_MOVEMENT_0_ID;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            "imobil.def"));
        ++widgetId;
        buttonY += rowHeight;
    }

    buttonX = (HERO_PORTRAIT_LEFT + screenMargin()) + LOCATOR_PORTRAIT_WIDTH + 1;
    buttonY = LOCATOR_TOP + 1;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_BAR_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = HERO_MANA_0_ID;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            "imana.def"));
        ++widgetId;
        buttonY += rowHeight;
    }

    Widgets.push_back(new button(
        (TOWN_STRIP_LEFT + screenMargin()), 196, LOCATOR_PORTRAIT_WIDTH, 16, TOWN_UP_ID,
        "iam014.def"));
    Widgets.push_back(new button(
        (TOWN_STRIP_LEFT + screenMargin()), 372, LOCATOR_PORTRAIT_WIDTH, 16, TOWN_DOWN_ID,
        "iam015.def"));

    buttonX = (TOWN_STRIP_LEFT + screenMargin());
    buttonY = LOCATOR_TOP;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_PORTRAIT_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = TOWN_0_ID;
    for (i = 0; i < NUM_TOWN_BUTTONS; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            "itpa.def"));
        ++widgetId;
        buttonY += rowHeight;
    }

    RolloverWidget = new bitmapBackedTextWidget(
        mapViewLeft(), 556, mapViewWidth(), 18, NULL,
        "smalfont.fnt",
        ResourceManager::ScreenWideName("AdRollvr.pcx").c_str(),
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, widget::TEXT_WIDGET);
    Widgets.push_back(RolloverWidget);

    ChatTextWidget = new textWidget(
        54 - screenMargin(), 100, 520 + 2 * screenMargin(), 440, NULL,
        "medfont.fnt",
        font::CHAT, CHAT_TEXT_ID, font::BOTTOM_JUSTIFIED);
    Widgets.push_back(ChatTextWidget);

    chatEdit = new CAdventurMapChatEdit(
        mapViewLeft(), 556, mapViewWidth(), 18, CHAT_LINE_LIMIT,
        "",
        "smalfont.fnt",
        font::WHITE, font::LEFT_JUSTIFIED,
        ResourceManager::ScreenWideName("AdRollvr.pcx").c_str(),
        0, CHAT_EDIT_ID, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
    Widgets.push_back(chatEdit);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    bottom_view = NULL;
    ResourceDisplay = new TResourceDisplay(this, false, true);
}

// The map and the strips under it grow on both sides, and the panel goes along
// with the right edge.
void TAdventureMapWindow::FitScreen(i32 wider)
{
    ResourceDisplay->LeaveWindow();
    delete ResourceDisplay;
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        widget* const item = *it;
        if (item == MapWidget || item == RolloverWidget || item == ChatTextWidget
            || item == chatEdit) {
            item->x -= wider;
            item->width += 2 * wider;
        } else {
            item->x += wider;
        }
    }
    const std::string strip = ResourceManager::ScreenWideName("AdRollvr.pcx");
    RolloverWidget->SetBackground(strip.c_str());
    chatEdit->SetBackground(strip.c_str(), 2 * wider);
    if (bottom_view)
        bottom_view->MoveBy(wider);
    ResourceDisplay = new TResourceDisplay(this, false, true);
    ResourceDisplay->Update(false, false);
}

TAdventureMapWindow::~TAdventureMapWindow()
{
    if (ResourceDisplay)
        delete ResourceDisplay;
    ClearBottomView();
    delete_widgets();
}

void TAdventureMapWindow::animate_bottom_view(bool in_background)
{
    if (in_background && !animate_in_background)
        return;
    if (bottom_view)
        bottom_view->animate();
}

void TAdventureMapWindow::draw_bottom_view(bool update)
{
    if (!bottom_view)
        return;
    bottom_view->Draw(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (update)
        gpWindowManager->UpdateScreen(bottom_view->X, bottom_view->Y,
            bottom_view->Width, bottom_view->Height);
}

void TAdventureMapWindow::set_bottom_view(type_bottom_view_window* new_view)
{
    ClearBottomView();
    bottom_view = new_view;
}

// A portrait and its highlight open the same quick view. The movement
// and mana bars share the hero's rollover and help, but open no preview.
static i32 heroPortraitSlot(i32 id)
{
    typedef TAdventureMapWindow Window;
    if (id >= Window::HERO_0_ID && id <= Window::HERO_4_ID)
        return id - Window::HERO_0_ID;
    if (id >= Window::HERO_LOCATOR_0_ID && id <= Window::HERO_LOCATOR_4_ID)
        return id - Window::HERO_LOCATOR_0_ID;
    return -1;
}

static i32 heroRolloverSlot(i32 id)
{
    typedef TAdventureMapWindow Window;
    if (id >= Window::HERO_MOVEMENT_0_ID && id <= Window::HERO_MOVEMENT_4_ID)
        return id - Window::HERO_MOVEMENT_0_ID;
    if (id >= Window::HERO_MANA_0_ID && id <= Window::HERO_MANA_4_ID)
        return id - Window::HERO_MANA_0_ID;
    return heroPortraitSlot(id);
}

i32 TAdventureMapWindow::convertID2HelpID(i32 id) const
{
    if (heroRolloverSlot(id) >= 0)
        return HELP_HERO;
    if (id >= TOWN_0_ID && id <= TOWN_4_ID)
        return HELP_TOWN;

    switch (id) {
    case RADAR_ID:
        return HELP_RADAR;
    case SELECTION_WINDOW_ID:
        return HELP_SELECTION_WINDOW;
    case KINGDOM_OVERVIEW_ID:
        return HELP_KINGDOM_OVERVIEW;
    case ELEVATION_TOGGLE_ID:
        return HELP_ELEVATION_TOGGLE;
    case QUEST_LOG_ID:
        return HELP_QUEST_LOG;
    case SLEEP_ID:
        return HELP_SLEEP;
    case MOVE_ID:
        return HELP_MOVE;
    case CAST_SPELL_ID:
        return HELP_CAST_SPELL;
    case ADVENTURE_OPTIONS_ID:
        return HELP_ADVENTURE_OPTIONS;
    case SYSTEM_OPTIONS_ID:
        return HELP_SYSTEM_OPTIONS;
    case NEXT_HERO_ID:
        return HELP_NEXT_HERO;
    case END_TURN_ID:
        return HELP_END_TURN;
    case HERO_UP_ID:
        return HELP_HERO_UP;
    case HERO_DOWN_ID:
        return HELP_HERO_DOWN;

    case TOWN_UP_ID:
        return HELP_TOWN_UP;
    case TOWN_DOWN_ID:
        return HELP_TOWN_DOWN;
    case TResourceDisplay::GOLD_ID:
    case TResourceDisplay::GOLD_ICON_ID:
        return TResourceDisplay::HELP_GOLD;
    case TResourceDisplay::WOOD_ID:
    case TResourceDisplay::WOOD_ICON_ID:
        return TResourceDisplay::HELP_WOOD;
    case TResourceDisplay::MERCURY_ID:
    case TResourceDisplay::MERCURY_ICON_ID:
        return TResourceDisplay::HELP_MERCURY;
    case TResourceDisplay::ORE_ID:
    case TResourceDisplay::ORE_ICON_ID:
        return TResourceDisplay::HELP_ORE;
    case TResourceDisplay::SULFUR_ID:
    case TResourceDisplay::SULFUR_ICON_ID:
        return TResourceDisplay::HELP_SULFUR;
    case TResourceDisplay::CRYSTAL_ID:
    case TResourceDisplay::CRYSTAL_ICON_ID:
        return TResourceDisplay::HELP_CRYSTAL;
    case TResourceDisplay::GEMS_ID:
    case TResourceDisplay::GEMS_ICON_ID:
        return TResourceDisplay::HELP_GEMS;
    case TResourceDisplay::DAY_ID:
        return TResourceDisplay::HELP_DAY;
    case ROLLOVER_ID:
        return HELP_ROLLOVER;
    default:
        return -1;
    }
}

bool TAdventureMapWindow::ProcessRightSelect(const message& msg)
{
    playerData* player = gpGame->GetLocalPlayer();
    const i32 heroSlot = heroPortraitSlot(msg.codeY);
    if (heroSlot >= 0 || (msg.codeY >= TOWN_0_ID && msg.codeY <= TOWN_4_ID)) {
        widget* portrait = GetWidget(msg.codeY);
        if (!portrait)
            return false;
        if (heroSlot >= 0 && topHero + heroSlot >= player->numHeroes)
            return false;

        const i32 centerX = (SELECTION_PANEL_LEFT + screenMargin()) - QUICK_VIEW_WIDTH / 2;
        const i32 centerY = portrait->y + portrait->height / 2;
        if (heroSlot >= 0)
            gpAdvManager->HeroQuickView(player->heroes[topHero + heroSlot], centerX, centerY, false);
        else
            gpAdvManager->TownQuickView(player->towns[topTown + msg.codeY - TOWN_0_ID],
                                        centerX, centerY, false);
        return true;
    }

    i32 helpID = convertID2HelpID(msg.codeY);
    if (helpID < 0)
        return false;

    i32 width;
    i32 height;
    const char* text = gAdventureWindowHelp[helpID].RightClick;
    get_quickview_size(text, &width, &height);
    i32 dialogX = advManager::ADVENTURE_SCREEN_WIDTH + screenMargin() - width - 16;
    i32 dialogY = (SCREEN_HEIGHT - height) / 2 - 10;
    NormalDialog(text, NORMAL_DIALOG_POPUP, dialogX, dialogY);
    return true;
}

bool TAdventureMapWindow::ProcessHover(i32 hx, i32 hy)
{
    static i32 lastIMHoverID = NO_WIDGET_ID;

    playerData* player = gpGame->GetLocalPlayer();
    if (chatEdit->focus)
        return true;

    const i32 hoverID = findWidget(hx, hy);
    if (hoverID == lastIMHoverID)
        return true;
    lastIMHoverID = hoverID;

    const char* rolloverText = "";
    const i32 heroSlot = heroRolloverSlot(hoverID);
    if (hoverID == NO_WIDGET_ID) {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    } else if (heroSlot >= 0) {
        THeroID heroID = player->heroes[topHero + heroSlot];
        if (heroID != eHeroNone) {
            hero* mapHero = gpGame->GetHero(heroID);
            sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                    mapHero->get_name(), mapHero->get_class_name());
            rolloverText = gText;
        }
    } else if (hoverID >= TOWN_0_ID && hoverID <= TOWN_4_ID) {
        i32 townID = player->towns[topTown + hoverID - TOWN_0_ID];
        if (townID != NO_TOWN_ID) {
            const town* mapTown = gpGame->GetTown(townID);
            sprintf(gText, "%s, %s", mapTown->get_name(), mapTown->GetTypeName());
            rolloverText = gText;
        }
    } else if (hoverID < TResourceDisplay::WOOD_ID || hoverID > TResourceDisplay::GOLD_ICON_ID) {
        // Resource totals, date and icons have right-click help only.
        i32 helpID = convertID2HelpID(hoverID);
        if (helpID >= 0)
            rolloverText = gAdventureWindowHelp[helpID].Rollover;
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
        ROLLOVER_ID, reinterpret_cast<intptr_t>(rolloverText));
    DrawWindow(false, ROLLOVER_ID, ROLLOVER_ID);
    gpWindowManager->UpdateScreen(RolloverWidget->x + x,
        RolloverWidget->y + y, RolloverWidget->width,
        RolloverWidget->height);
    return true;
}

void TAdventureMapWindow::DoHeroKnob(bool up)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (up) {
        if (topHero > 0)
            topHero--;
    } else {
        if (topHero < player->numHeroes - NUM_HERO_BUTTONS)
            topHero++;
    }
    UpdateHeroLocators();
}

void TAdventureMapWindow::DoTownKnob(bool up)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (up) {
        if (topTown > 0)
            topTown--;
    } else {
        if (topTown < player->numTowns - NUM_TOWN_BUTTONS)
            topTown++;
    }
    UpdateTownLocators();
}

void TAdventureMapWindow::UpdateHeroLocators(i32 top, bool drawWin,
                                             bool update)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (!player->IsHuman())
        return;

    if (top >= 0 && (top < topHero || top >= topHero + NUM_HERO_BUTTONS)) {
        if (top > player->numHeroes - NUM_HERO_BUTTONS)
            top = player->numHeroes - NUM_HERO_BUTTONS;
        if (top < 0)
            top = 0;
        topHero = top;
    }

    i32 i;
    for (i = 0; i < NUM_HERO_BUTTONS; i++)
        UpdateHeroLocator(i, false, false);

    if (!topHero)
        WidgetSetStatus(HERO_UP_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(HERO_UP_ID, widget::WIDGET_DIMMED);

    if (player->numHeroes <= topHero + NUM_HERO_BUTTONS)
        WidgetSetStatus(HERO_DOWN_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(HERO_DOWN_ID, widget::WIDGET_DIMMED);

    if (drawWin) {
        DrawWindow(false);

        for (i32 slot = 0; slot < NUM_HERO_BUTTONS; slot++) {
            THeroID heroId = player->heroes[topHero + slot];
            if (heroId != eHeroNone && !gbAllBlack
                && heroId == player->currHero) {
                m_heroLocators[slot]->set_visible(true);
                m_heroLocators[slot]->SetImage("hpsyyy.pcx");
                m_heroLocators[slot]->Draw();
                break;
            }
        }
    }

    if (update)
        gpWindowManager->UpdateScreen();
}

void TAdventureMapWindow::UpdateTownLocators(i32 top, bool drawWin,
                                             bool update)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (!player->IsHuman())
        return;

    if (top >= 0 && (top < topTown || top >= topTown + NUM_TOWN_BUTTONS)) {
        if (top > player->numTowns - NUM_TOWN_BUTTONS)
            top = player->numTowns - NUM_TOWN_BUTTONS;
        if (top < 0)
            top = 0;
        topTown = top;
    }

    i32 i;
    for (i = 0; i < NUM_TOWN_BUTTONS; i++)
        UpdateTownLocator(i, false, false);

    if (!topTown)
        WidgetSetStatus(TOWN_UP_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(TOWN_UP_ID, widget::WIDGET_DIMMED);

    if (player->numTowns <= topTown + NUM_TOWN_BUTTONS)
        WidgetSetStatus(TOWN_DOWN_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(TOWN_DOWN_ID, widget::WIDGET_DIMMED);

    if (drawWin) {
        DrawWindow(false);

        for (i32 slot = 0; slot < NUM_TOWN_BUTTONS; slot++) {
            i32 townId = player->towns[topTown + slot];
            if (townId != NO_TOWN_ID && !gbAllBlack
                && townId == player->currTown) {
                BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                                 TOWN_0_ID + slot, 1);
                DrawWindow(false, TOWN_0_ID + slot, TOWN_0_ID + slot);
                break;
            }
        }
    }

    if (update)
        gpWindowManager->UpdateScreen();
}

void TAdventureMapWindow::UpdateHeroLocator(i32 which, bool drawWinSect,
                                            bool update)
{
    playerData* player = gpGame->GetLocalPlayer();

    if (which < 0) {
        const THeroID currentHero = player->currHero;
        if (currentHero != eHeroNone) {
            for (i32 slot = 0; slot < NUM_HERO_BUTTONS; slot++) {
                if (currentHero == player->heroes[topHero + slot]) {
                    which = slot;
                    break;
                }
            }
        }
        if (which < 0)
            return;
    }

    THeroID heroId = player->heroes[topHero + which];
    // Unused.
    // Both icon updates go through BroadcastMessage.
    message msg;
    if (heroId == eHeroNone || gbAllBlack) {
        m_heroPortraits[which]->SetImage("hpsxxx.pcx");
        WidgetClearStatus(HERO_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HERO_MOVEMENT_0_ID + which, 0);
        WidgetClearStatus(HERO_MOVEMENT_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HERO_MANA_0_ID + which, 0);
        WidgetClearStatus(HERO_MANA_0_ID + which, widget::WIDGET_ACTIVE);
    } else {
        hero* thisHero = gpGame->GetHero(heroId);
        WidgetSetStatus(HERO_0_ID + which, widget::WIDGET_ACTIVE);
        m_heroPortraits[which]->SetImage(
            akHeroTraits[thisHero->portrait].m_small_portrait_name);
        WidgetSetStatus(HERO_MOVEMENT_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HERO_MOVEMENT_0_ID + which, thisHero->GetMobilityFrame());
        WidgetSetStatus(HERO_MANA_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HERO_MANA_0_ID + which, thisHero->GetManaFrame());
    }

    m_heroLocators[which]->set_visible(
        heroId != eHeroNone && !gbAllBlack
        && heroId == player->currHero);

    if (drawWinSect) {
        DrawWindow(false, HERO_0_ID + which, HERO_0_ID + which);
        DrawWindow(false, HERO_MOVEMENT_0_ID + which, HERO_MOVEMENT_0_ID + which);
        DrawWindow(false, HERO_MANA_0_ID + which, HERO_MANA_0_ID + which);
        if (heroId != eHeroNone && !gbAllBlack
            && heroId == player->currHero) {
            m_heroLocators[which]->SetImage("hpsyyy.pcx");
            m_heroLocators[which]->set_visible(true);
            m_heroLocators[which]->Draw();
        }
        if (update)
            gpWindowManager->UpdateScreen(
                (HERO_STRIP_LEFT + screenMargin()), LOCATOR_ROW_HEIGHT * which + LOCATOR_TOP,
#if HOMM3_FIX_DRAWING
                HERO_STRIP_WIDTH, LOCATOR_ROW_HEIGHT);
#else
                // Retail bug: the portrait's right edge and the bar of
                // spell points stay as they were on the screen.
                LOCATOR_PORTRAIT_WIDTH, LOCATOR_ROW_HEIGHT);
#endif
    }
}

void TAdventureMapWindow::UpdateTownLocator(i32 which, bool drawWinSect,
                                            bool update)
{
    playerData* player = gpGame->GetLocalPlayer();
    i32 townId = player->towns[topTown + which];

    if (which >= player->numTowns || gbAllBlack) {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            TOWN_0_ID + which, 0);
        WidgetClearStatus(TOWN_0_ID + which, widget::WIDGET_ACTIVE);
    } else {
        WidgetSetStatus(TOWN_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            TOWN_0_ID + which, gpGame->GetTown(townId)->GetPortraitFrame(true));
    }

    if (drawWinSect) {
        DrawWindow(false, TOWN_0_ID + which, TOWN_0_ID + which);
        if (which < player->numTowns && !gbAllBlack
            && townId == player->currTown) {
            BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                             TOWN_0_ID + which, 1);
            DrawWindow(false, TOWN_0_ID + which, TOWN_0_ID + which);
        }
        if (update)
            gpWindowManager->UpdateScreen(
                (TOWN_STRIP_LEFT + screenMargin()), LOCATOR_ROW_HEIGHT * which + LOCATOR_TOP,
                LOCATOR_PORTRAIT_WIDTH, LOCATOR_ROW_HEIGHT);
    }
}

void TAdventureMapWindow::HighlightLocators(bool update)
{
    playerData* player = gpGame->GetLocalPlayer();

    i32 i;
    for (i = 0; i < NUM_TOWN_BUTTONS; i++) {
        i32 townId = player->towns[topTown + i];
        if (townId != NO_TOWN_ID && !gbAllBlack
            && townId == player->currTown) {
            BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                             TOWN_0_ID + i, 1);
            DrawWindow(update, TOWN_0_ID + i, TOWN_0_ID + i);
            break;
        }
    }

    for (i = 0; i < NUM_HERO_BUTTONS; i++)
        m_heroLocators[i]->set_visible(false);

    for (i = 0; i < NUM_HERO_BUTTONS; i++) {
        THeroID heroId = player->heroes[topHero + i];
        if (heroId != eHeroNone && !gbAllBlack
            && heroId == player->currHero) {
            m_heroLocators[i]->set_visible(true);
            m_heroLocators[i]->SetImage("hpsyyy.pcx");
            m_heroLocators[i]->Draw();
            break;
        }
    }
}

void TAdventureMapWindow::UpdateQuestLogButton(bool update)
{
    bool enabled = false;
    i32 player = gpGame->GetLocalPlayerGamePos();

    if (gpGame->player[player].IsLocalHuman()) {
        u32 i;
        for (i = 0; i < gpGame->worldMap.SeerHutList.size(); i++) {
            TSeerHut& hut = gpGame->worldMap.SeerHutList[i];
            if (hut.has_log_text() && hut.has_quest(player)) {
                enabled = true;
                break;
            }
        }

        for (i = 0; i < gpGame->worldMap.m_questGuardList.size(); i++) {
            type_quest_guard& guard = gpGame->worldMap.m_questGuardList[i];
            if (guard.has_log_text() && guard.has_quest(player)) {
                enabled = true;
                break;
            }
        }
    }

    widget* questButton = GetWidget(QUEST_LOG_ID);
    if (questButton) {
        questButton->enable(enabled);
        questButton->Draw();
        if (update)
            gpWindowManager->UpdateScreen(questButton->x, questButton->y,
                questButton->width, questButton->height);
    }
}

void TAdventureMapWindow::UpdateSleepButton(const hero* thisHero)
{
    bool enabled = false;
    if (thisHero)
        enabled = true;
    if (!gpCurPlayer->IsLocalHuman())
        enabled = false;

    BroadcastMessage(MESSAGE_WIDGET,
        enabled ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS,
        SLEEP_ID, widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
}

void TAdventureMapWindow::UpdateSpellButton(const hero* this_hero)
{
    bool enabled = false;
    if (gpCurPlayer->IsLocalHuman() && this_hero) {
        if (this_hero->playerOwner < 0)
            return;
        enabled = true;
    }

    BroadcastMessage(MESSAGE_WIDGET,
        enabled ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS,
        CAST_SPELL_ID, widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
}

bool TAdventureMapWindow::SetElevationToggleImage(i32 level)
{
    static const char* button_sprites[2] = { "iam010.def", "iam003.def" };

    static i32 current_level = -1;
    if (level != current_level) {
        current_level = level;
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_NAME,
            ELEVATION_TOGGLE_ID, reinterpret_cast<intptr_t>(button_sprites[level]));
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
            ELEVATION_TOGGLE_ID, gpGame->GetLocalPlayerGamePos());
#if HOMM3_FIX_DRAWING
        DrawWindow(false, ELEVATION_TOGGLE_ID, ELEVATION_TOGGLE_ID);
#else
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_DRAW,
            ELEVATION_TOGGLE_ID, 0);
#endif
        WidgetSetStatus(ELEVATION_TOGGLE_ID, widget::WIDGET_UPDATE);
        return true;
    }
    return false;
}

// The Sleep and Wake buttons share a widget. Swap the hotkey with the image.
void TAdventureMapWindow::SetSleepImage(i32 image)
{
    static const char* button_sprites[2] = { "iam005.def", "iam011.def" };

    static const i32 button_keys[2] = { KEYCODE_Z, KEYCODE_W };

    static i32 current_image = -1;
    if (image != current_image) {
        current_image = image;
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_NAME,
            SLEEP_ID, reinterpret_cast<intptr_t>(button_sprites[image]));
        BroadcastMessage(MESSAGE_WIDGET,
            widget::WIDGET_SET_PLAYER_PALETTE_COLORS, SLEEP_ID,
            gpGame->GetLocalPlayerGamePos());
#if HOMM3_FIX_DRAWING
        // The original's message draws every widget, the background last,
        // over the hero's panel, the resources and the marked portrait.
        // The next popup saves that picture and puts it on the screen.
        DrawWindow(false, SLEEP_ID, SLEEP_ID);
#else
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_DRAW, SLEEP_ID, 0);
#endif
        WidgetSetStatus(SLEEP_ID, widget::WIDGET_UPDATE);

        button* sleepButton = static_cast<button*>(GetWidget(SLEEP_ID));
        sleepButton->clear_hotkeys();
        sleepButton->set_hotkey(button_keys[image]);
    }
}

void TAdventureMapWindow::ClearBottomView()
{
    if (bottom_view) {
        delete bottom_view;
        bottom_view = NULL;
    }
}

// Windows delegates both steps.
void TAdventureMapWindow::UpdateResourceDisplay(bool draw, bool update)
{
    if (!draw)
        update = false;
    ResourceDisplay->Update(draw, update);
}

void TAdventureMapWindow::DrawChatText(bool update)
{
    DrawWindow(false, CHAT_TEXT_ID, CHAT_TEXT_ID);
    if (update)
        gpWindowManager->UpdateScreen(ChatTextWidget->x, ChatTextWidget->y,
            ChatTextWidget->width, ChatTextWidget->height);
}

// In Windows this is a file-local helper.
static void SetAdvWinButtonPalette(i32 id, i32 player)
{
    widget* w = gpAdvManager->advWindow->GetWidget(id);
    if (w)
        static_cast<button*>(w)->SetPlayerPaletteColors(player);
}

void TAdventureMapWindow::UpdateButtons(bool draw, bool update)
{
    i32 player = gpGame->GetLocalPlayerGamePos();

    SetAdvWinButtonPalette(KINGDOM_OVERVIEW_ID, player);
    SetAdvWinButtonPalette(ELEVATION_TOGGLE_ID, player);
    SetAdvWinButtonPalette(QUEST_LOG_ID, player);
    SetAdvWinButtonPalette(SLEEP_ID, player);
    SetAdvWinButtonPalette(MOVE_ID, player);
    SetAdvWinButtonPalette(CAST_SPELL_ID, player);
    SetAdvWinButtonPalette(ADVENTURE_OPTIONS_ID, player);
    SetAdvWinButtonPalette(SYSTEM_OPTIONS_ID, player);
    SetAdvWinButtonPalette(NEXT_HERO_ID, player);
    SetAdvWinButtonPalette(END_TURN_ID, player);

    if (draw)
        DrawWindow(update, KINGDOM_OVERVIEW_ID, END_TURN_ID);
}

void TAdventureMapWindow::OnSleep(bool goToSleep)
{
    heroWindow::OnSleep(goToSleep);

    if (goToSleep) {
        if (m_immersion)
            m_immersion->stop();
    } else {
        if (m_immersion)
            m_immersion->start();
    }
}
