#include <stdio.h>

#include "adventuremapwindow.h"

#include "advmgr.h"
#include "border.h"
#include "bottomviewsubwindow.h"
#include "button.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "imm_mouse.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "prefs.h"
#include "quest.h"
#include "remote.h"
#include "resourcedisplay.h"
#include "resourcemanager.h"
#include "terrain.h"
#include "text.h"
#include "textntry.h"
#include "textresource.h"
#include "textwdgt.h"
#include "town.h"
#include "townmgr_globals.h"
#include "widget.h"
#include "winmgr.h"

const char* TCheatCode::a = "abcdefghijklmnopqrstuvwxyz";
const char* TCheatCode::b = "nopqrstuvwxyzabcdefghijklm";

int TAdventureMapWindow::Open(int zOrder, bool update)
{
    int result = heroWindow::Open(zOrder, update);
    if (result == 0) {
        RECT area;
        area.left = 0;
        area.top = 0;
        area.right = WINDOW_SCREEN_WIDTH;
        area.bottom = WINDOW_SCREEN_HEIGHT;
        try {
            TImmMouseEffect* effect =
                new TImmMouseEffect(&area, 10000, 16, 10000, true, false);
            m_immersion = effect;
            effect->start();
        }
        catch (const force_feedback::t_enclosure::t_create_failure&) {
        }
    }
    return result;
}

void TAdventureMapWindow::Close(bool update)
{
    delete static_cast<TImmMouseEffect*>(m_immersion);
    m_immersion = NULL;
    heroWindow::Close(update);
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
    TCheatCode code(chatString.c_str());
    bool cheatUsed = false;

    if (code.compare(trinityCode)
        && currentHero) {
        cheatUsed = true;
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
            if (currentHero->heroArmy.armies[slot] == eCreatureNone)
                currentHero->heroArmy.Add(eCreatureArchangel, 5, slot);
        }
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(agentsCode)
               && currentHero) {
        cheatUsed = true;
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
            if (currentHero->heroArmy.armies[slot] == eCreatureNone)
                currentHero->heroArmy.Add(eCreatureBlackKnight, 10, slot);
        }
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(lotsOfGunsCode)
               && currentHero) {
        cheatUsed = true;
        if (!currentHero->HasArtifact(eArtifactAmmoCart)) {
            type_artifact artifact(eArtifactAmmoCart);
            currentHero->GiveArtifact(artifact, 0, false);
        }
        if (!currentHero->HasArtifact(eArtifactBallista)) {
            type_artifact artifact(eArtifactBallista);
            currentHero->GiveArtifact(artifact, 0, false);
        }
        if (!currentHero->HasArtifact(eArtifactFirstAidTent)) {
            type_artifact artifact(eArtifactFirstAidTent);
            currentHero->GiveArtifact(artifact, 0, false);
        }
    } else if (code.compare(neoCode)
               && currentHero) {
        cheatUsed = true;
        int increment = currentHero->GetExperienceIncrement();
        currentHero->GiveExperience(increment, 1, true);
    } else if (code.compare(followTheWhiteRabbitCode)
               && currentHero) {
        cheatUsed = true;
        currentHero->flags |= hero::HERO_FLAG_CHEAT_LUCK;
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(nebuchadnezzarCode)
               && currentHero) {
        cheatUsed = true;
        currentHero->flags |= hero::HERO_FLAG_CHEAT_MOVEMENT;
        int mobility = currentHero->GetMobility();
        currentHero->currMobility = mobility;
        currentHero->maxMobility = mobility;
    } else if (code.compare(morpheusCode)
               && currentHero) {
        cheatUsed = true;
        currentHero->flags |= hero::HERO_FLAG_CHEAT_MORALE;
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(oracleCode)) {
        cheatUsed = true;
        gpCurPlayer->extraPuzzlePieces = 0x30;
        gpAdvManager->ViewPuzzle();
    } else if (code.compare(whatIsTheMatrixCode)) {
        cheatUsed = true;
        for (int level = 0; level < gpGame->GetNumMapLevels(); level++)
            gpGame->SetVisibility(0, 0, level, giCurPlayer, 200, false);
        if (currentHero)
            gpAdvManager->Reseed(0, 0);
        gpAdvManager->RedrawAdvScreen(true, false);
    } else if (code.compare(ignoranceIsBlissCode)) {
        cheatUsed = true;
        for (int level = 0; level < gpGame->GetNumMapLevels(); level++)
            gpGame->ResetVisibility(0, 0, level, -1, 200);
        gpGame->ResetAllPlayerVisibility();
        if (currentHero)
            gpAdvManager->Reseed(0, 0);
        gpAdvManager->RedrawAdvScreen(true, false);
    } else if (code.compare(theConstructCode)) {
        cheatUsed = true;
        for (int resource = 0; resource < NUM_RESOURCES; resource++)
            gpCurPlayer->resources[resource] +=
                resource == GOLD ? 100000 : 100;
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
    } else if (code.compare(bluePillCode)) {
        cheatUsed = true;
        CheckEndGame(2);
    } else if (code.compare(redPillCode)) {
        cheatUsed = true;
        CheckEndGame(1);
    } else if (code.compare(thereIsNoSpoonCode)
               && currentHero) {
        cheatUsed = true;
        currentHero->mana = 999;
        if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
            type_artifact spellbook(eArtifactSpellbook);
            currentHero->GiveArtifact(spellbook, 1, true);
        }
        for (int spell = 0; spell < kNumSpells; spell++)
            currentHero->AddSpell(spell);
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
        gpAdvManager->RedrawAdvScreen(true, false);
    }

    if (cheatUsed) {
        chatString = (*GameText)[GENERAL_TEXT_CHEATER];
        markGameAsCheated();
    }
}

// These two methods at 257 and 261, and the window constructor at 318.
class CAdventurMapChatEdit : public CGameChatEdit {
public:
    CAdventurMapChatEdit(
        int textWidgetX, int textWidgetY, int textWidgetWidth,
        int textWidgetHeight, int textStringSize, char* textString,
        char* textFontName, int colorIndex, font::EJustify justification,
        char* backgroundIconName, int backgroundFrame, int textWidgetId,
        int textWidgetStyle, int iReadType, int textInsetX, int textInsetY)
        : CGameChatEdit(textWidgetX, textWidgetY, textWidgetWidth,
                        textWidgetHeight, textStringSize, textString,
                        textFontName, colorIndex, justification,
                        backgroundIconName, backgroundFrame, textWidgetId,
                        textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }

    // The adventure editor's chat sink, In a single-player game the line first
    // goes through the cheat scanner; the one cheat handled HERE rather than in
    // CheckAdvCheatCode is "gosolo", which turns the whole preferences block over
    // to unattended play - auto creatures, auto spells and all three war machines
    // on, combat speed 2, both walk speeds 4 - and latches the local player
    // position so the adventure manager knows whose turn is being watched.
    // Outside a network game it also lifts the map visibility mask.

    virtual void SendChat(const char* sChat, int toWho)
    {
        std::string chatString = sChat;

        if (!gpGame->IsMultiplayer())
            CheckAdvCheatCode(chatString);

        if (chatString == "gosolo") {
            if (!gbRemoteOn)
                giCurWatchPlayerBit = 0xff;
            gbGoSolo = true;
            giSoloPos = gpGame->GetLocalPlayerGamePos();
            gConfig.AutoBallista = 1;
            gConfig.AutoCatapult = 1;
            gConfig.AutoCreatures = 1;
            gConfig.AutoFirstAidTent = 1;
            gConfig.AutoSpells = 1;
            gConfig.iCombatSpeed = 2;
            gConfig.walkSpeed[0] = 4;
            gConfig.walkSpeed[1] = 4;
        }

        ::SendChat(chatString.c_str(), toWho);
        SendChatCleanup();
    }
};

TAdventureMapWindow::TAdventureMapWindow()
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, BACKDROP),
      topHero(0),
      topTown(0),
      m_immersion(NULL)
{
    animate_in_background = false;
    ChatTextWidget = NULL;

    Widgets.reserve(39);

    Widgets.push_back(new border(8, 8, 592, 544, MAP_ID, 1));
    MapWidget = Widgets.back();
    Widgets.push_back(new border(630, 26, 144, 144, RADAR_ID, 1));
    RadarWidget = Widgets.back();
    Widgets.push_back(new border(605, 389, 188, 182,
                                 SELECTION_WINDOW_ID, 1));

    button* newButton = new button(
        679, 196, 32, 32, KINGDOM_OVERVIEW_ID,
        "iam002.def",
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_K);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 196, 32, 32, ELEVATION_TOGGLE_ID,
        "iam010.def",
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_U);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 228, 32, 32, QUEST_LOG_ID,
        "iam004.def",
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_Q);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 228, 32, 32, SLEEP_ID,
        "iam005.def",
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_Z);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 260, 32, 32, MOVE_ID,
        "iam006.def",
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_M);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 260, 32, 32, CAST_SPELL_ID,
        "iam007.def",
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_C);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 292, 32, 32, ADVENTURE_OPTIONS_ID,
        "iam008.def",
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_A);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 292, 32, 32, SYSTEM_OPTIONS_ID,
        "iam009.def",
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_O);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 324, 64, 32, NEXT_HERO_ID,
        "iam000.def",
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_H);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 356, 64, 32, END_TURN_ID,
        "iam001.def",
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_E);
    Widgets.push_back(newButton);

    Widgets.push_back(new button(
        609, 196, 64, 16, HERO_UP_ID,
        "iam012.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(
        609, 372, 64, 16, HERO_DOWN_ID,
        "iam013.def",
        0, 1, false, 0, 2));

    std::string unusedText;

    int i;
    int buttonY = 212;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        m_heroPortraits[i] = new bitmapBorder(
            617, buttonY, 48, 32, HERO_0_ID + i, NULL, 0x800);
        Widgets.push_back(m_heroPortraits[i]);
        buttonY += 32;
    }
    buttonY = 212;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        m_heroLocators[i] = new bitmapBorder(
            617, buttonY, 48, 32, HERO_LOCATOR_0_ID + i, NULL, 0x800);
        Widgets.push_back(m_heroLocators[i]);
        buttonY += 32;
    }
    // Each column advances its widget ID by one and its row by 32 pixels.
    buttonY = 213;
    int widgetId = HERO_MOVEMENT_0_ID;
    for (int movementSlot = 0; movementSlot < NUM_HERO_BUTTONS; ++movementSlot) {
        Widgets.push_back(new iconWidget(
            610, buttonY, 8, 32, widgetId,
            "imobil.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        ++widgetId;
        buttonY += 32;
    }
    buttonY = 213;
    widgetId = HERO_MANA_0_ID;
    for (int manaSlot = 0; manaSlot < NUM_HERO_BUTTONS; ++manaSlot) {
        Widgets.push_back(new iconWidget(
            666, buttonY, 8, 32, widgetId,
            "imana.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        ++widgetId;
        buttonY += 32;
    }

    Widgets.push_back(new button(
        747, 196, 48, 16, TOWN_UP_ID,
        "iam014.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(
        747, 372, 48, 16, TOWN_DOWN_ID,
        "iam015.def",
        0, 1, false, 0, 2));

    buttonY = 212;
    widgetId = TOWN_0_ID;
    for (int townSlot = 0; townSlot < NUM_TOWN_BUTTONS; ++townSlot) {
        Widgets.push_back(new iconWidget(
            747, buttonY, 48, 32, widgetId,
            "itpa.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        ++widgetId;
        buttonY += 32;
    }

    RolloverWidget = new bitmapBackedTextWidget(
        8, 556, 592, 18, NULL,
        "smalfont.fnt",
        "AdRollvr.pcx",
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, 8);
    Widgets.push_back(RolloverWidget);

    ChatTextWidget = new textWidget(
        54, 100, 520, 440, NULL,
        "medfont.fnt",
        font::CHAT, CHAT_TEXT_ID, font::BOTTOM_JUSTIFIED, 0, 8);
    Widgets.push_back(ChatTextWidget);

    chatEdit = new CAdventurMapChatEdit(
        8, 556, 592, 18, 127,
        "",
        "smalfont.fnt",
        font::WHITE, font::LEFT_JUSTIFIED,
        "AdRollvr.pcx",
        0, CHAT_EDIT_ID, 0x100, 0, 7, 5);
    Widgets.push_back(chatEdit);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    bottom_view = NULL;
    ResourceDisplay = new TResourceDisplay(this, false);
}

// Slot 0 of ??_7TAdventureMapWindow@@6B@.

TAdventureMapWindow::~TAdventureMapWindow()
{
    if (ResourceDisplay)
        delete ResourceDisplay;
    ClearBottomView();
    delete_widgets();
}

void TAdventureMapWindow::animate_bottom_view(bool in_background)
{
    if ((!in_background || animate_in_background) && bottom_view)
        bottom_view->animate();
}

void TAdventureMapWindow::draw_bottom_view(bool update)
{
    if (bottom_view) {
        bottom_view->Draw(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        if (update)
            gpWindowManager->UpdateScreen(bottom_view->X, bottom_view->Y,
                bottom_view->Width, bottom_view->Height);
    }
}

void TAdventureMapWindow::set_bottom_view(type_bottom_view_window* new_view)
{
    ClearBottomView();
    bottom_view = new_view;
}

int TAdventureMapWindow::convertID2HelpID(int id) const
{
    if (id < 0)
        return -1;

    switch (id) {
    case RADAR_ID:             return 0;
    case SELECTION_WINDOW_ID:  return 1;
    case KINGDOM_OVERVIEW_ID:  return 2;
    case ELEVATION_TOGGLE_ID:  return 3;
    case QUEST_LOG_ID:         return 4;
    case SLEEP_ID:             return 5;
    case MOVE_ID:              return 6;
    case CAST_SPELL_ID:        return 7;
    case ADVENTURE_OPTIONS_ID: return 8;
    case SYSTEM_OPTIONS_ID:    return 9;
    case NEXT_HERO_ID:         return 10;
    case END_TURN_ID:          return 11;
    case HERO_UP_ID:           return 12;
    case HERO_DOWN_ID:         return 13;

    case HERO_0_ID:
    case HERO_1_ID:
    case HERO_2_ID:
    case HERO_3_ID:
    case HERO_4_ID:
    case HERO_MOVEMENT_0_ID:
    case HERO_MOVEMENT_1_ID:
    case HERO_MOVEMENT_2_ID:
    case HERO_MOVEMENT_3_ID:
    case HERO_MOVEMENT_4_ID:
    case HERO_MANA_0_ID:
    case HERO_MANA_1_ID:
    case HERO_MANA_2_ID:
    case HERO_MANA_3_ID:
    case HERO_MANA_4_ID:
    case HERO_LOCATOR_0_ID:
    case HERO_LOCATOR_1_ID:
    case HERO_LOCATOR_2_ID:
    case HERO_LOCATOR_3_ID:
    case HERO_LOCATOR_4_ID:
        return 14;

    case TOWN_UP_ID: return 15;
    case TOWN_DOWN_ID: return 16;
    case TOWN_0_ID:
    case TOWN_1_ID:
    case TOWN_2_ID:
    case TOWN_3_ID:
    case TOWN_4_ID:
        return 17;

    case TResourceDisplay::GOLD_ID:
    case TResourceDisplay::GOLD_ICON_ID:
        return 18;
    case TResourceDisplay::WOOD_ID:
    case TResourceDisplay::WOOD_ICON_ID:
        return 19;
    case TResourceDisplay::MERCURY_ID:
    case TResourceDisplay::MERCURY_ICON_ID:
        return 20;
    case TResourceDisplay::ORE_ID:
    case TResourceDisplay::ORE_ICON_ID:
        return 21;
    case TResourceDisplay::SULFUR_ID:
    case TResourceDisplay::SULFUR_ICON_ID:
        return 22;
    case TResourceDisplay::CRYSTAL_ID:
    case TResourceDisplay::CRYSTAL_ICON_ID:
        return 23;
    case TResourceDisplay::GEMS_ID:
    case TResourceDisplay::GEMS_ICON_ID:
        return 24;
    case TResourceDisplay::DAY_ID:
        return 25;
    case ROLLOVER_ID:
        return 26;
    }
    return -1;
}

bool TAdventureMapWindow::ProcessRightSelect(const message* msg)
{
    playerData* player = gpGame->GetLocalPlayer();

    switch (msg->codeY) {
    case HERO_0_ID:
    case HERO_1_ID:
    case HERO_2_ID:
    case HERO_3_ID:
    case HERO_4_ID:
    case HERO_LOCATOR_0_ID:
    case HERO_LOCATOR_1_ID:
    case HERO_LOCATOR_2_ID:
    case HERO_LOCATOR_3_ID:
    case HERO_LOCATOR_4_ID: {
        int slot = msg->codeY - HERO_0_ID;
        if (msg->codeY >= HERO_LOCATOR_0_ID)
            slot = msg->codeY - HERO_LOCATOR_0_ID;

        widget* portrait = GetWidget(msg->codeY);
        if (!portrait)
            return false;

        if (topHero + slot >= player->numHeroes)
            return false;

        gpAdvManager->HeroQuickView(player->heroes[topHero + slot], 508,
            portrait->y + portrait->height / 2, false);
        return true;
    }

    case TOWN_0_ID:
    case TOWN_1_ID:
    case TOWN_2_ID:
    case TOWN_3_ID:
    case TOWN_4_ID: {
        widget* portrait = GetWidget(msg->codeY);
        if (!portrait)
            return false;

        gpAdvManager->TownQuickView(
            player->towns[topTown + msg->codeY - TOWN_0_ID], 508,
            portrait->y + portrait->height / 2, false);
        return true;
    }

    default: {
        int helpID = convertID2HelpID(msg->codeY);
        if (helpID < 0)
            return false;

        const char* text = gAdventureWindowHelp[helpID].RightClick;
        int width;
        int height;
        get_quickview_size(text, &width, &height);
        NormalDialog(text, NORMAL_DIALOG_POPUP, 592 - width, (600 - height) / 2 - 10,
            -1, 0, -1, 0, -1, 0, -1, 0);
        return true;
    }
    }
}

bool TAdventureMapWindow::ProcessHover(int hx, int hy)
{
    static int lastIMHoverID = -1;

    playerData* player = gpGame->GetLocalPlayer();
    if (chatEdit->focus)
        return true;

    int hoverID = findWidget(hx, hy);
    if (hoverID != lastIMHoverID) {
        const char* rolloverText = "";
        lastIMHoverID = hoverID;

        if (hoverID == -1) {
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        } else if (hoverID <= HERO_LOCATOR_4_ID) {
            if (hoverID >= HERO_LOCATOR_0_ID)
                goto hero_rollover;

            switch (hoverID) {
            case TOWN_0_ID:
            case TOWN_1_ID:
            case TOWN_2_ID:
            case TOWN_3_ID:
            case TOWN_4_ID:
                goto town_rollover;

            case HERO_0_ID:
            case HERO_1_ID:
            case HERO_2_ID:
            case HERO_3_ID:
            case HERO_4_ID:
            case HERO_MOVEMENT_0_ID:
            case HERO_MOVEMENT_1_ID:
            case HERO_MOVEMENT_2_ID:
            case HERO_MOVEMENT_3_ID:
            case HERO_MOVEMENT_4_ID:
            case HERO_MANA_0_ID:
            case HERO_MANA_1_ID:
            case HERO_MANA_2_ID:
            case HERO_MANA_3_ID:
            case HERO_MANA_4_ID:
hero_rollover: {
                int heroID;
                if (hoverID >= HERO_0_ID && hoverID <= HERO_4_ID)
                    heroID = player->heroes[
                        topHero + hoverID - HERO_0_ID];
                else if (hoverID >= HERO_MOVEMENT_0_ID
                         && hoverID <= HERO_MOVEMENT_4_ID)
                    heroID = player->heroes[
                        topHero + hoverID - HERO_MOVEMENT_0_ID];
                else if (hoverID >= HERO_MANA_0_ID
                         && hoverID <= HERO_MANA_4_ID)
                    heroID = player->heroes[
                        topHero + hoverID - HERO_MANA_0_ID];
                else
                    heroID = player->heroes[
                        topHero + hoverID - HERO_LOCATOR_0_ID];

                if (heroID == -1)
                    break;

                hero* mapHero = gpGame->GetHero(heroID);
                sprintf(gText,
                    (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                    mapHero->name, mapHero->getClassName());
                rolloverText = gText;
                break;
            }

town_rollover: {
                int townID = player->towns[
                    topTown + hoverID - TOWN_0_ID];
                if (townID == -1)
                    break;

                const town* mapTown = gpGame->GetTown(townID);
                // basic_string::_Nullstr's byte: c_str().
                const char* townName = mapTown->cName.c_str();
                sprintf(gText, "%s, %s",
                    townName, mapTown->GetTypeName());
                rolloverText = gText;
                break;
            }

            default:
                goto generic_help;
            }
        } else if (hoverID < TResourceDisplay::WOOD_ID
                   || hoverID > TResourceDisplay::GOLD_ICON_ID) {
generic_help:
            int helpID = convertID2HelpID(hoverID);
            if (helpID >= 0)
                rolloverText = gAdventureWindowHelp[helpID].Rollover;
        }

        // The text pointer goes as the integer payload; broadcastMessage owns
        // the actual message object.
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
            ROLLOVER_ID, reinterpret_cast<int>(rolloverText));
        DrawWindow(false, ROLLOVER_ID, ROLLOVER_ID);
        gpWindowManager->UpdateScreen(x + RolloverWidget->x,
            y + RolloverWidget->y, RolloverWidget->width,
            RolloverWidget->height);
    }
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
    UpdateHeroLocators(-1, true, true);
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
    UpdateTownLocators(-1, true, true);
}

void TAdventureMapWindow::UpdateHeroLocators(int top, bool drawWin,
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

    int i;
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
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);

        for (i = 0; i < NUM_HERO_BUTTONS; i++) {
            int heroId = player->heroes[topHero + i];
            if (heroId != -1 && !gbAllBlack
                && heroId == player->currHero) {
                m_heroLocators[i]->set_visible(true);
                m_heroLocators[i]->SetImage("hpsyyy.pcx");
                m_heroLocators[i]->Draw();
                break;
            }
        }
    }

    if (update)
        gpWindowManager->UpdateScreen();
}

void TAdventureMapWindow::UpdateTownLocators(int top, bool drawWin,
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

    int i;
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
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);

        for (i = 0; i < NUM_TOWN_BUTTONS; i++) {
            int townId = player->towns[topTown + i];
            if (townId != -1 && !gbAllBlack
                && townId == player->currTown) {
                BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                                 TOWN_0_ID + i, 1);
                DrawWindow(false, TOWN_0_ID + i, TOWN_0_ID + i);
                break;
            }
        }
    }

    if (update)
        gpWindowManager->UpdateScreen();
}

// The visibility predicate goes directly to set_visible.
void TAdventureMapWindow::UpdateHeroLocator(int which, bool drawWinSect,
                                            bool update)
{
    playerData* player = gpGame->GetLocalPlayer();

    if (which < 0) {
        if (player->currHero != -1) {
            for (int slot = 0; slot < NUM_HERO_BUTTONS; slot++) {
                if (player->currHero == player->heroes[topHero + slot]) {
                    which = slot;
                    break;
                }
            }
        }
        if (which < 0)
            return;
    }

    int heroId = player->heroes[topHero + which];
    if (heroId != -1 && !gbAllBlack) {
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
    } else {
        m_heroPortraits[which]->SetImage("hpsxxx.pcx");
        WidgetClearStatus(HERO_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HERO_MOVEMENT_0_ID + which, 0);
        WidgetClearStatus(HERO_MOVEMENT_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HERO_MANA_0_ID + which, 0);
        WidgetClearStatus(HERO_MANA_0_ID + which, widget::WIDGET_ACTIVE);
    }

    m_heroLocators[which]->set_visible(
        heroId != -1 && !gbAllBlack
        && heroId == player->currHero);

    if (drawWinSect) {
        DrawWindow(false, HERO_0_ID + which, HERO_0_ID + which);
        DrawWindow(false, HERO_MOVEMENT_0_ID + which, HERO_MOVEMENT_0_ID + which);
        DrawWindow(false, HERO_MANA_0_ID + which, HERO_MANA_0_ID + which);
        if (heroId != -1 && !gbAllBlack
            && heroId == player->currHero) {
            m_heroLocators[which]->SetImage("hpsyyy.pcx");
            m_heroLocators[which]->set_visible(true);
            m_heroLocators[which]->Draw();
        }
        if (update)
            gpWindowManager->UpdateScreen(609, 32 * which + 212, 48, 32);
    }
}

void TAdventureMapWindow::UpdateTownLocator(int which, bool drawWinSect,
                                            bool update)
{
    playerData* player = gpGame->GetLocalPlayer();
    int townId = player->towns[topTown + which];

    if (which < player->numTowns && !gbAllBlack) {
        WidgetSetStatus(TOWN_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            TOWN_0_ID + which, gpGame->GetTown(townId)->GetPortraitFrame(true));
    } else {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            TOWN_0_ID + which, 0);
        WidgetClearStatus(TOWN_0_ID + which, widget::WIDGET_ACTIVE);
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
            gpWindowManager->UpdateScreen(747, 32 * which + 212, 48, 32);
    }
}

void TAdventureMapWindow::HighlightLocators(bool update)
{
    playerData* player = gpGame->GetLocalPlayer();

    int i;
    for (i = 0; i < NUM_TOWN_BUTTONS; i++) {
        int townId = player->towns[topTown + i];
        if (townId != -1 && !gbAllBlack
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
        int heroId = player->heroes[topHero + i];
        if (heroId != -1 && !gbAllBlack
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
    int player = gpGame->GetLocalPlayerGamePos();

    if (gpGame->player[player].IsLocalHuman()) {
        unsigned i;
        for (i = 0; i < gpGame->worldMap.SeerHutList.size(); i++) {
            TSeerHut& hut = gpGame->worldMap.SeerHutList[i];
            if (hut.QuestActiveforPlayer(player)) {
                enabled = true;
                break;
            }
        }

        for (i = 0; i < gpGame->worldMap.m_questGuardList.size(); i++) {
            TQuestGuard& guard = gpGame->worldMap.m_questGuardList[i];
            if (guard.questActiveforPlayer(player)) {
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

bool TAdventureMapWindow::SetElevationToggleImage(int level)
{
    static const char* button_sprites[2] = { "iam010.def", "iam003.def" };

    // A function-local cache; the icon pointer goes directly to the
    // four-int broadcast overload.
    static int current_level = -1;
    if (level != current_level) {
        current_level = level;
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_NAME,
            ELEVATION_TOGGLE_ID, reinterpret_cast<int>(button_sprites[level]));
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
            ELEVATION_TOGGLE_ID, gpGame->GetLocalPlayerGamePos());
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_DRAW,
            ELEVATION_TOGGLE_ID, 0);
        WidgetSetStatus(ELEVATION_TOGGLE_ID, widget::WIDGET_UPDATE);
        return true;
    }
    return false;
}

// The function-local image cache starts at -1. The icon pointer goes
// directly to the four-int broadcast overload, whose body owns message
// construction.
void TAdventureMapWindow::SetSleepImage(int image)
{
    static const char* button_sprites[2] = { "iam005.def", "iam011.def" };

    static const int button_keys[2] = { 44, 17 };

    static int current_image = -1;
    if (image != current_image) {
        current_image = image;
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_NAME,
            SLEEP_ID, reinterpret_cast<int>(button_sprites[image]));
        BroadcastMessage(MESSAGE_WIDGET,
            widget::WIDGET_SET_PLAYER_PALETTE_COLORS, SLEEP_ID,
            gpGame->GetLocalPlayerGamePos());
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_DRAW, SLEEP_ID, 0);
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

void TAdventureMapWindow::SetAdvWinButtonPalette(int id, int player)
{
    widget* w = gpAdvManager->advWindow->GetWidget(id);
    if (w)
        static_cast<button*>(w)->SetPlayerPaletteColors(player);
}

void TAdventureMapWindow::UpdateButtons(bool draw, bool update)
{
    int player = gpGame->GetLocalPlayerGamePos();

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

void TAdventureMapWindow::onSleepChange(bool on)
{
    heroWindow::onSleepChange(on);

    if (on) {
        if (m_immersion)
            static_cast<TImmMouseEffect*>(m_immersion)->stop();
    } else {
        if (m_immersion)
            static_cast<TImmMouseEffect*>(m_immersion)->start();
    }
}
