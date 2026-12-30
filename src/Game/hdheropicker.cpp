#include "platform.h"

#include "hdheropicker.h"

#include <stdio.h>
#include <vector>

#include "armygrp.h"
#include "artifact.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "border.h"
#include "button.h"
#include "csprite.h"
#include "dialogbox.h"
#include "font.h"
#include "game.h"
#include "hdtext.h"
#include "hero.h"
#include "herospec.h"
#include "herotraits.h"
#include "iconwdgt.h"
#include "includes.h"
#include "inputmgr.h"
#include "kb.h"
#include "message.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "singleselectionpopups.h"
#include "singleselectionwindow.h"
#include "sskilltraits.h"
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"

namespace {

// ---------------------------------------------------------------------
// The starting hero's card

// The boxes of HD's picture, in pixels:
//
//     18    82                      300  318         458
//  19 +-----+------------------------+   +-------------+  21
//     | hero| name, class            |   |Second Skills|
//  89 +-----+------------------------+   +--+----------+  53, 104
//     |  Attack Defense Power Know.  |   |  | level    |
//     |   [ ]    [ ]    [ ]   [ ]    |   |  | skill    |
// 184 +------------------------------+   +--+----------+ 157
//     | biography                    |   |Starting Army|
//     |                              |   |[ ] [ ] [ ]  | 193
//     |                              |   | War Machine | 257
// 325 +--+---------------------------+   |[ ] name     | 289
//     |  | Specialty, name           |   | Spell Book  | 342
// 378 +--+---------------------------+   |[ ]          | 375
//     | the specialty's description  |   |[ ] spell    | 425
//     +------------------------------+   +-------------+ 461
class TStartingHeroCard : public TDialogBox {
public:
    enum ECardLayout {
        CARD_WIDTH = 477,
        CARD_HEIGHT = 482,

        // The name and the class beside the portrait.
        NAME_X = 82,
        NAME_Y = 22,
        NAME_WIDTH = 214,
        NAME_HEIGHT = 30,
        // The primary skills, a column each, over the specialty's icon.
        LEFT_BOXES_X = 18,
        PRIMARY_SKILL_WIDTH = 70,
        PRIMARY_SKILL_TEXT_HEIGHT = 18,
        // The specialty: its label and its name in two lines.
        SPECIALTY_TEXT_X = 72,
        SPECIALTY_TEXT_Y = 326,
        SPECIALTY_TEXT_WIDTH = 226,
        SPECIALTY_LINE_HEIGHT = 21,

        // The boxes at the right. An artifact stands two pixels further
        // inside than a skill or a spell.
        RIGHT_BOXES_X = 318,
        RIGHT_ARTIFACT_X = RIGHT_BOXES_X + 2,
        RIGHT_TEXT_X = 372,
        RIGHT_TEXT_WIDTH = 88,
        RIGHT_TEXT_HEIGHT = 43,
        SKILL_ROWS = 2,
        SKILL_ROW_HEIGHT = 51,
        SKILL_TEXT_X = 369,
        SKILL_LINE_STEP = 21,
        SKILL_LINE_HEIGHT = 22,
        FIRST_STACK_X = 322,
        SECOND_STACK_X = 371,
        THIRD_STACK_X = 421,
        WAR_MACHINE_Y = 289,
        SPELL_BOOK_Y = 375,
        SPELL_Y = 425
    };
    // The hero screen's labels in jktext.txt.
    enum {
        LABEL_FIRST_PRIMARY_SKILL = 1,
        LABEL_SPECIALTY = LABEL_FIRST_PRIMARY_SKILL + kNumPrimarySkills
    };

    explicit TStartingHeroCard(const hero& startingHero);

private:
    void Add(widget* w);
    void AddText(i32 left, i32 top, i32 w, i32 h, const char* text,
                 const char* fontName, font::TColor color, u32 justify);
    void AddLabel(i32 top, const char* key, const char* english);
    void AddStack(i32 left, TCreatureType creature, i32 low, i32 high);
    void AddWarMachine(TCreatureType machine);
    void AddPrimarySkills(const hero& startingHero, TTextResource& labels);
    void AddSecondarySkills(const hero& startingHero);
    void AddSpellBook(const hero& startingHero);
};

const u32 kCentred = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
const u32 kLeftMiddle = font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;

// Without HD's picture the game's dialog box takes its place, a little
// larger than the card.
TStartingHeroCard::TStartingHeroCard(const hero& startingHero)
    : TDialogBox(SAVEBACK | DROP_SHADOW)
{
    if (ResourceManager::FindOverrideFile("HStInf.bmp")) {
        width = CARD_WIDTH;
        height = CARD_HEIGHT;
        Add(new bitmapBorder(0, 0, CARD_WIDTH, CARD_HEIGHT, NO_WIDGET_ID,
                             "HStInf.pcx", widget::BITMAP_BORDER));
    } else {
        Setup(0, 0, CARD_WIDTH, CARD_HEIGHT);
    }
    x = CenteredPopupX(width);
    y = CenteredPopupY(height);

    // The hero screen's labels: the four primary skills, the specialty.
    TTextResource* labels = ResourceManager::GetText("jktext.txt");
    const THeroTraits& traits = akHeroTraits[startingHero.id];
    const THeroSpecificAbility& specialty = akHeroSpecificAbilities[startingHero.id];

    Add(new bitmapBorder(19, 19, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT, NO_WIDGET_ID,
                         akHeroTraits[startingHero.portrait].m_large_portrait_name,
                         widget::BITMAP_BORDER));
    AddText(NAME_X, NAME_Y, NAME_WIDTH, NAME_HEIGHT, startingHero.name, "bigfont.fnt",
            font::HEADING, kCentred);
    AddText(NAME_X, NAME_Y + NAME_HEIGHT, NAME_WIDTH, NAME_HEIGHT,
            startingHero.get_class_name(), "medfont.fnt", font::PRIMARY, kCentred);
    if (labels)
        AddPrimarySkills(startingHero, *labels);
    AddText(21, 184, 275, 130, gHeroBio[startingHero.id], "smalfont.fnt",
            font::PRIMARY, font::LEFT_JUSTIFIED);

    Add(new iconWidget(LEFT_BOXES_X, SPECIALTY_TEXT_Y - 1, SECONDARY_SKILL_ICON_SIZE,
                       SECONDARY_SKILL_ICON_SIZE, NO_WIDGET_ID, "UN44.def",
                       startingHero.id));
    if (labels)
        AddText(SPECIALTY_TEXT_X, SPECIALTY_TEXT_Y, SPECIALTY_TEXT_WIDTH,
                SPECIALTY_LINE_HEIGHT, labels->GetText(LABEL_SPECIALTY), "smalfont.fnt",
                font::PRIMARY, kLeftMiddle);
    AddText(SPECIALTY_TEXT_X, SPECIALTY_TEXT_Y + SPECIALTY_LINE_HEIGHT,
            SPECIALTY_TEXT_WIDTH, SPECIALTY_LINE_HEIGHT, specialty.m_shortText,
            "smalfont.fnt", font::PRIMARY, kLeftMiddle);
    AddText(22, 378, 274, 86, specialty.m_longText, "smalfont.fnt", font::PRIMARY,
            font::LEFT_JUSTIFIED);
    if (labels)
        ResourceManager::Dispose(labels);

    AddLabel(21, "SecondSkills", "Second Skills");
    AddSecondarySkills(startingHero);

    // A war machine in the second place of the army is an artifact, and
    // the third stack moves up.
    AddLabel(157, "StartingArmy", "Starting Army");
    AddLabel(257, "WarMachine", "War Machine");
    AddStack(FIRST_STACK_X, traits.m_1stStack, traits.m_1stStackLow, traits.m_1stStackHigh);
    if (traits.m_2ndStack >= eCreatureCatapult && traits.m_2ndStack <= eCreatureArrowTower) {
        AddWarMachine(traits.m_2ndStack);
        AddStack(SECOND_STACK_X, traits.m_3rdStack, traits.m_3rdStackLow,
                 traits.m_3rdStackHigh);
    } else {
        AddStack(SECOND_STACK_X, traits.m_2ndStack, traits.m_2ndStackLow,
                 traits.m_2ndStackHigh);
        AddStack(THIRD_STACK_X, traits.m_3rdStack, traits.m_3rdStackLow,
                 traits.m_3rdStackHigh);
    }

    AddLabel(342, "SpellBook", "Spell Book");
    AddSpellBook(startingHero);
}

void TStartingHeroCard::Add(widget* w)
{
    Widgets.push_back(w);
    AddWidget(w, APPEND_PRIORITY);
}

void TStartingHeroCard::AddText(i32 left, i32 top, i32 w, i32 h, const char* text,
                                const char* fontName, font::TColor color, u32 justify)
{
    Add(new textWidget(left, top, w, h, text, fontName, color, NO_WIDGET_ID, justify));
}

void TStartingHeroCard::AddLabel(i32 top, const char* key, const char* english)
{
    AddText(324, top, 130, 24, HDText(key, english), "smalfont.fnt", font::HEADING,
            kLeftMiddle);
}

// A creature the hero can start with and the range of its number.
void TStartingHeroCard::AddStack(i32 left, TCreatureType creature, i32 low, i32 high)
{
    if (creature == eCreatureNone)
        return;
    Add(new iconWidget(left, 193, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
                       NO_WIDGET_ID, "CPRSMALL.def",
                       creature + CREATURE_PORTRAIT_FIRST_FRAME));
    char count[32];
    if (low == high)
        sprintf(count, "%d", low);
    else
        sprintf(count, "%d-%d", low, high);
    AddText(left - 5, 234, 43, 16, count, "smalfont.fnt", font::PRIMARY, kCentred);
}

void TStartingHeroCard::AddWarMachine(TCreatureType machine)
{
    TArtifact artifact;
    switch (machine) {
    case eCreatureBallista:
        artifact = eArtifactBallista;
        break;
    case eCreatureFirstAidTent:
        artifact = eArtifactFirstAidTent;
        break;
    case eCreatureAmmoCart:
        artifact = eArtifactAmmoCart;
        break;
    default:
        return;
    }
    Add(new iconWidget(RIGHT_ARTIFACT_X, WAR_MACHINE_Y, ARTIFACT_ICON_SIZE,
                       ARTIFACT_ICON_SIZE, NO_WIDGET_ID, "artifact.def", artifact));
    AddText(RIGHT_TEXT_X, WAR_MACHINE_Y + 1, RIGHT_TEXT_WIDTH, RIGHT_TEXT_HEIGHT,
            akArtifactTraits[artifact].m_name, "smalfont.fnt", font::PRIMARY, kLeftMiddle);
}

void TStartingHeroCard::AddPrimarySkills(const hero& startingHero, TTextResource& labels)
{
    static const i32 frames[kNumPrimarySkills] = {
        ePriSkillAttack, ePriSkillDefense, ePriSkillPower, PSKIL42_KNOWLEDGE_FRAME
    };
    for (i32 skill = 0; skill < kNumPrimarySkills; ++skill) {
        const i32 left = LEFT_BOXES_X + PRIMARY_SKILL_WIDTH * skill;
        AddText(left, 89, PRIMARY_SKILL_WIDTH, PRIMARY_SKILL_TEXT_HEIGHT,
                labels.GetText(LABEL_FIRST_PRIMARY_SKILL + skill), "smalfont.fnt",
                font::PRIMARY, kCentred);
        Add(new iconWidget(left + (PRIMARY_SKILL_WIDTH - PRIMARY_SKILL_ICON_SIZE) / 2, 111,
                           PRIMARY_SKILL_ICON_SIZE, PRIMARY_SKILL_ICON_SIZE,
                           NO_WIDGET_ID, "pskil42.def", frames[skill]));
        char value[16];
        sprintf(value, "%d", startingHero.GetStoredPrimarySkill(skill));
        AddText(left + 13, 156, 45, PRIMARY_SKILL_TEXT_HEIGHT, value, "smalfont.fnt",
                font::PRIMARY, kCentred);
    }
}

void TStartingHeroCard::AddSecondarySkills(const hero& startingHero)
{
    for (i32 skill = 0; skill < kNumSecSkills; ++skill) {
        const i32 order = startingHero.SSOrder[skill];
        const i32 level = startingHero.SSLevel[skill];
        if (order < 1 || order > SKILL_ROWS || level < eMasteryBasic || level > eMasteryExpert)
            continue;
        const i32 top = 53 + SKILL_ROW_HEIGHT * (order - 1);
        // Three pictures stand before those of the first skill.
        Add(new iconWidget(RIGHT_BOXES_X, top, SECONDARY_SKILL_ICON_SIZE,
                           SECONDARY_SKILL_ICON_SIZE, NO_WIDGET_ID, "Secskill.def",
                           skill * kNumMasteries + level + (kNumMasteries - eMasteryBasic)));
        AddText(SKILL_TEXT_X, top, RIGHT_TEXT_WIDTH, SKILL_LINE_HEIGHT,
                gSecondarySkillLevels[level - eMasteryBasic], "smalfont.fnt",
                font::PRIMARY, kLeftMiddle);
        AddText(SKILL_TEXT_X, top + SKILL_LINE_STEP, RIGHT_TEXT_WIDTH, SKILL_LINE_HEIGHT,
                akSSkillTraits[skill].m_name, "smalfont.fnt", font::PRIMARY, kLeftMiddle);
    }
}

// The book's text is empty in HD's English texts. A hero starts with one
// spell at most.
void TStartingHeroCard::AddSpellBook(const hero& startingHero)
{
    if (startingHero.get_artifact(eArtifactSlotSpellbook).type != eArtifactSpellbook)
        return;
    Add(new iconWidget(RIGHT_ARTIFACT_X, SPELL_BOOK_Y, ARTIFACT_ICON_SIZE,
                       ARTIFACT_ICON_SIZE, NO_WIDGET_ID, "artifact.def", eArtifactSpellbook));
    AddText(RIGHT_TEXT_X, SPELL_BOOK_Y, 85, RIGHT_TEXT_HEIGHT, HDText("InStock", ""),
            "smalfont.fnt", font::PRIMARY, kLeftMiddle);
    for (i32 spell = 0; spell < kNumSpells; ++spell) {
        if (!startingHero.is_in_spellbook(SpellID(spell)))
            continue;
        Add(new iconWidget(RIGHT_BOXES_X, SPELL_Y, ACTIVE_SPELL_ICON_WIDTH,
                           ACTIVE_SPELL_ICON_HEIGHT, NO_WIDGET_ID, "SpellInt.def",
                           ACTIVE_SPELL_FIRST_FRAME + spell));
        AddText(RIGHT_TEXT_X, SPELL_Y + 1, 86, 35, akSpellTraits[spell].m_name,
                "smalfont.fnt", font::PRIMARY, kLeftMiddle);
        break;
    }
}

// ---------------------------------------------------------------------
// The town and hero picker

// A panel of the picker: HD's blue dialog texture with its frame
// (DlgBluBk, DlgBluBo), else the game's dialog texture and frame. Both
// sprites hold the frame's pieces in the same order, as frames:
//
//     0 6 6 6 1
//     4       5
//     2 7 7 7 3
//
// The panel darkens the screen under its shadow once, the first time it
// is drawn, as a window with a shadow does when it opens.
class TPickerPanel : public border {
public:
    // The shadow of heroWindow.
    enum { SHADOW = heroWindow::DropShadowXOffset };
    TPickerPanel(i32 left, i32 top, i32 w, i32 h);
    virtual ~TPickerPanel();
    virtual void Draw() const;

private:
    enum EFramePiece {
        PIECE_TOP_LEFT,
        PIECE_TOP_RIGHT,
        PIECE_BOTTOM_LEFT,
        PIECE_BOTTOM_RIGHT,
        PIECE_LEFT,
        PIECE_RIGHT,
        PIECE_TOP,
        PIECE_BOTTOM
    };
    void DrawPiece(EFramePiece piece, i32 left, i32 top) const;
    void DrawShadow() const;

    Bitmap816* m_texture;
    CSprite* m_frame;
    mutable bool m_shadowDrawn;
};

TPickerPanel::TPickerPanel(i32 left, i32 top, i32 w, i32 h)
    : border(left, top, w, h, NO_WIDGET_ID, widget::BORDER),
      m_shadowDrawn(false)
{
    const bool blue = ResourceManager::FindOverrideFile("DlgBluBk.bmp")
        && ResourceManager::FindOverrideFile("DlgBluBo.def");
    m_texture = ResourceManager::GetBitmap816(blue ? "DlgBluBk.pcx" : "diboxbck.pcx");
    m_frame = ResourceManager::GetSprite(blue ? "DlgBluBo.def" : "dialgbox.def");
}

TPickerPanel::~TPickerPanel()
{
    ResourceManager::Dispose(m_texture);
    ResourceManager::Dispose(m_frame);
}

void TPickerPanel::Draw() const
{
    if (!m_shadowDrawn) {
        DrawShadow();
        m_shadowDrawn = true;
    }
    const i32 tileWidth = m_texture->GetWidth();
    const i32 tileHeight = m_texture->GetHeight();
    i32 left;
    i32 top;
    for (top = 0; top < height && tileHeight > 0; top += tileHeight) {
        for (left = 0; left < width && tileWidth > 0; left += tileWidth) {
            m_texture->Draw(0, 0, min(tileWidth, width - left), min(tileHeight, height - top),
                            gpWindowManager->screenBitmap, parentWindow->x + x + left,
                            parentWindow->y + y + top, false);
        }
    }

    const i32 pieceWidth = m_frame->GetWidth();
    const i32 pieceHeight = m_frame->GetHeight();
    if (pieceWidth <= 0 || pieceHeight <= 0)
        return;
    for (left = width - 2 * pieceWidth; left > 0; left -= pieceWidth) {
        DrawPiece(PIECE_TOP, left, 0);
        DrawPiece(PIECE_BOTTOM, left, height - pieceHeight);
    }
    for (top = height - 2 * pieceHeight; top > 0; top -= pieceHeight) {
        DrawPiece(PIECE_LEFT, 0, top);
        DrawPiece(PIECE_RIGHT, width - pieceWidth, top);
    }
    DrawPiece(PIECE_TOP_LEFT, 0, 0);
    DrawPiece(PIECE_TOP_RIGHT, width - pieceWidth, 0);
    DrawPiece(PIECE_BOTTOM_LEFT, 0, height - pieceHeight);
    DrawPiece(PIECE_BOTTOM_RIGHT, width - pieceWidth, height - pieceHeight);
}

void TPickerPanel::DrawPiece(EFramePiece piece, i32 left, i32 top) const
{
    m_frame->Draw(0, piece, 0, 0, m_frame->GetWidth(), m_frame->GetHeight(),
                  gpWindowManager->screenBitmap, parentWindow->x + x + left,
                  parentWindow->y + y + top, false, true);
}

// As heroWindow draws its shadow: two passes over each strip, the second
// smaller, leave a lighter rim.
void TPickerPanel::DrawShadow() const
{
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    const i32 left = parentWindow->x + x;
    const i32 top = parentWindow->y + y;
    screen->Darken(left + width, top + SHADOW + 1, SHADOW - 1, height - SHADOW - 1);
    screen->Darken(left + width, top + SHADOW, SHADOW, height - SHADOW);
    screen->Darken(left + SHADOW + 1, top + height, width - 2, SHADOW - 1);
    screen->Darken(left + SHADOW, top + height, width, SHADOW);
}

// Two panels of framed cells, 52 x 36 pixels apart, "random" first and
// alone in its row; the heroes are those of the town chosen. A yellow
// frame marks the choice.
//
//     0   18              188   215                       437
//   0 +---------------------+   +---------------------------+
//  18 |  [?]                |   |  [?]                      |
//  54 |  [T]  [T]  [T]      |   |  [H]  [H]  [H]  [H]       |
//     |  [T]  [T]  [T]      |   |  [H]  ...                 |
//     |  [T]  [T]  [T]      |   |                           |
// 212 +---------------------+   +---------------------------+
//                           188 197
//
// A press on a town or hero takes it. Letting the button go on a hero
// closes the picker, and on a town when there is no hero to choose; a
// press outside the panels, or Esc, closes it too. A hero another seat
// has is left out. A seat with a single town shows it in the first cell.
// The second seat of a mirrored pair has no town of its own to choose; its
// heroes stand at the same place, with nothing beside them.
class TTownHeroPicker : public heroWindow {
public:
    enum {
        CELL_X = 18,
        CELL_Y = 18,
        CELL_STEP_X = 52,
        CELL_STEP_Y = 36,
        CELL_ROWS = 5,
        TOWN_COLUMNS = 3,
        HERO_COLUMNS = 4,
        TOWN_PANEL_WIDTH = 188,
        HERO_PANEL_X = 197,
        HERO_PANEL_WIDTH = 240,
        PANEL_HEIGHT = 212,
        SHADOW = TPickerPanel::SHADOW,

        RANDOM_TOWN_ID = 999,
        FIRST_TOWN_ID = RANDOM_TOWN_ID + 1,
        RANDOM_HERO_ID = 2999,
        FIRST_HERO_ID = RANDOM_HERO_ID + 1,
        TOWN_FRAME_ID = 5000,
        HERO_FRAME_ID = 5444
    };
    // itpa.def has two pictures of each town, after two others.
    enum {
        FIRST_TOWN_PICTURE = 2,
        PICTURES_PER_TOWN = 2
    };

    TTownHeroPicker(TSingleSelectionWindow& window, i32 pos, u16 towns,
                    bool heroes, i32 screenX, i32 screenY);
    virtual ~TTownHeroPicker();
    virtual i32 handle_message(message& msg);

private:
    void Add(widget* w);
    void AddCells(i32 left, i32 columns);
    bool IsTown(i32 id) const
    {
        return id >= RANDOM_TOWN_ID && id < FIRST_TOWN_ID + kNumTownTypes;
    }
    bool IsHero(i32 id) const
    {
        return id >= RANDOM_HERO_ID && id < FIRST_HERO_ID + m_player.m_availableHeroesCount;
    }
    THeroID Portrait(i32 heroIndex);
    std::string Name(i32 heroIndex);
    void ShowChoices();
    void MoveFrame(i32 frameId, i32 cellId);
    void ShowTown(TTownType town);
    void ShowHero(i32 heroIndex);
    i32 Finish(message& msg);

    TSingleSelectionWindow& m_window;
    const i32 m_pos;
    CNetPlayerHandlerPlayer& m_player;
    const bool m_heroes;
    bitmapBorder* m_heroCells[MAX_AVAILABLE_HEROES];
};

CNetPlayerHandlerPlayer& PlayerOfSeat(TSingleSelectionWindow& window, i32 pos)
{
    CNetPlayerHandlerPlayer* player = window.netPlayerHandler.GetPlayerInPos(pos);
    if (!player)
        player = window.netPlayerHandler.GetCompPlayerInPos(pos);
    return *player;
}

TTownHeroPicker::TTownHeroPicker(TSingleSelectionWindow& window, i32 pos, u16 towns,
                                 bool heroes, i32 screenX, i32 screenY)
    : heroWindow(screenX, screenY,
                 (heroes ? HERO_PANEL_X + HERO_PANEL_WIDTH : TOWN_PANEL_WIDTH) + SHADOW,
                 PANEL_HEIGHT + SHADOW, SAVEBACK),
      m_window(window),
      m_pos(pos),
      m_player(PlayerOfSeat(window, pos)),
      m_heroes(heroes)
{
    i32 i;
    for (i = 0; i < MAX_AVAILABLE_HEROES; ++i)
        m_heroCells[i] = NULL;

    i32 count = 0;
    for (i = 0; i < kNumTownTypes; ++i)
        count += (towns >> i) & 1;
    if (count > 0) {
        Add(new TPickerPanel(0, 0, TOWN_PANEL_WIDTH, PANEL_HEIGHT));
        AddCells(CELL_X, TOWN_COLUMNS);
    }
    if (count > 1)
        Add(new bitmapBorder(CELL_X, CELL_Y, SMALL_HERO_PORTRAIT_WIDTH,
                             SMALL_HERO_PORTRAIT_HEIGHT, RANDOM_TOWN_ID, "HPSRAND0.pcx",
                             widget::BITMAP_BORDER));
    i32 cell = count == 1 ? 0 : i32(TOWN_COLUMNS);
    for (i = 0; i < kNumTownTypes; ++i) {
        if (!((towns >> i) & 1))
            continue;
        Add(new iconWidget(CELL_X + CELL_STEP_X * (cell % TOWN_COLUMNS),
                           CELL_Y + CELL_STEP_Y * (cell / TOWN_COLUMNS),
                           SMALL_HERO_PORTRAIT_WIDTH, SMALL_HERO_PORTRAIT_HEIGHT,
                           FIRST_TOWN_ID + i, "itpa.def",
                           i * PICTURES_PER_TOWN + FIRST_TOWN_PICTURE));
        ++cell;
    }
    if (count > 0)
        Add(new bitmapBorder(CELL_X, CELL_Y, SMALL_HERO_PORTRAIT_WIDTH,
                             SMALL_HERO_PORTRAIT_HEIGHT, TOWN_FRAME_ID, "HPSYYY.pcx",
                             widget::BITMAP_BORDER));

    if (heroes) {
        const i32 left = HERO_PANEL_X + CELL_X;
        Add(new TPickerPanel(HERO_PANEL_X, 0, HERO_PANEL_WIDTH, PANEL_HEIGHT));
        AddCells(left, HERO_COLUMNS);
        Add(new bitmapBorder(left, CELL_Y, SMALL_HERO_PORTRAIT_WIDTH,
                             SMALL_HERO_PORTRAIT_HEIGHT, RANDOM_HERO_ID, "HPSRAND1.pcx",
                             widget::BITMAP_BORDER));
        for (i = 0; i < MAX_AVAILABLE_HEROES; ++i) {
            m_heroCells[i] = new bitmapBorder(
                left + CELL_STEP_X * (i % HERO_COLUMNS),
                CELL_Y + CELL_STEP_Y * (1 + i / HERO_COLUMNS),
                SMALL_HERO_PORTRAIT_WIDTH, SMALL_HERO_PORTRAIT_HEIGHT,
                FIRST_HERO_ID + i, NULL, widget::BITMAP_BORDER);
            Add(m_heroCells[i]);
        }
        Add(new bitmapBorder(left, CELL_Y, SMALL_HERO_PORTRAIT_WIDTH,
                             SMALL_HERO_PORTRAIT_HEIGHT, HERO_FRAME_ID, "HPSYYY.pcx",
                             widget::BITMAP_BORDER));
    }
    ShowChoices();
}

TTownHeroPicker::~TTownHeroPicker()
{
    delete_widgets();
}

void TTownHeroPicker::Add(widget* w)
{
    Widgets.push_back(w);
    AddWidget(w, APPEND_PRIORITY);
}

// HD's frames for the cells, the empty ones included.
void TTownHeroPicker::AddCells(i32 left, i32 columns)
{
    if (!ResourceManager::FindOverrideFile("48x32bFr.bmp"))
        return;
    for (i32 row = 0; row < CELL_ROWS; ++row) {
        for (i32 column = 0; column < columns; ++column) {
            Add(new bitmapBorder(left + CELL_STEP_X * column, CELL_Y + CELL_STEP_Y * row,
                                 SMALL_HERO_PORTRAIT_WIDTH, SMALL_HERO_PORTRAIT_HEIGHT,
                                 NO_WIDGET_ID, "48x32bFr.pcx", widget::BITMAP_BORDER));
        }
    }
}

// The window's own rule for a seat's portrait (a map can give a hero
// another one), asked for a hero the seat has not taken.
THeroID TTownHeroPicker::Portrait(i32 heroIndex)
{
    const i32 taken = m_player.m_heroIndex;
    m_player.m_heroIndex = heroIndex;
    const THeroID portrait = m_window.GetDisplayFace(m_pos);
    m_player.m_heroIndex = taken;
    return portrait;
}

// The same for the name, which a map can change too.
std::string TTownHeroPicker::Name(i32 heroIndex)
{
    const i32 taken = m_player.m_heroIndex;
    m_player.m_heroIndex = heroIndex;
    const std::string name = m_window.GetHeroName(m_pos);
    m_player.m_heroIndex = taken;
    return name;
}

// The chosen town's heroes, and the frames round the choices.
void TTownHeroPicker::ShowChoices()
{
    MoveFrame(TOWN_FRAME_ID, FIRST_TOWN_ID + m_player.m_townType);
    if (!m_heroes)
        return;
    for (i32 i = 0; i < MAX_AVAILABLE_HEROES; ++i) {
        if (m_player.m_townType != eTownNeutral && i < m_player.m_availableHeroesCount
                && !m_window.HasOtherSeatHero(m_pos, m_player.m_availableHeroes[i])) {
            m_heroCells[i]->SetImage(akHeroTraits[Portrait(i)].m_small_portrait_name);
            m_heroCells[i]->show();
        } else {
            m_heroCells[i]->hide();
        }
    }
    MoveFrame(HERO_FRAME_ID, FIRST_HERO_ID + m_player.m_heroIndex);
}

void TTownHeroPicker::MoveFrame(i32 frameId, i32 cellId)
{
    widget* frame = GetWidget(frameId);
    const widget* cell = GetWidget(cellId);
    if (!frame || !cell)
        return;
    frame->x = cell->x;
    frame->y = cell->y;
}

void TTownHeroPicker::ShowTown(TTownType town)
{
    if (town == eTownNeutral)
        return;
    CTownDlg popup(true);
    popup.CreateWin(m_window.TownPix, town * PICTURES_PER_TOWN + FIRST_TOWN_PICTURE, town);
    popup.DoModal(false);
}

void TTownHeroPicker::ShowHero(i32 heroIndex)
{
    if (heroIndex == DEFAULT_HERO_INDEX)
        return;
    const THeroID id = m_player.m_availableHeroes[heroIndex];
    hero* shown = &gpGame->heroPool[id];
    if (m_window.m_randomMapSelected) {
        ShowStartingHeroCard(*shown);
        return;
    }
    const std::string name = Name(heroIndex);
    CHeroDlg popup(true);
    popup.CreateWin(m_window.HeroPix[Portrait(heroIndex)], name.c_str(),
                    m_window.heroSpecificAbility, id,
                    shown->GetSpecificAbilityTextShort(), shown->get_class_name());
    popup.DoModal(false);
}

i32 TTownHeroPicker::Finish(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

i32 TTownHeroPicker::handle_message(message& msg)
{
    // A press the panels did not take.
    if (msg.id == MESSAGE_LEFT_BUTTON_DOWN
            || (msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_ESCAPE))
        return Finish(msg);
    if (msg.id != MESSAGE_WIDGET)
        return heroWindow::handle_message(msg);

    const i32 id = msg.codeY;
    switch (msg.codeX) {
    case widget::WIDGET_SELECT:
        if (IsTown(id)) {
            button::PlayClickSound();
            m_window.TakeTown(m_pos, TTownType(id - FIRST_TOWN_ID));
            ShowChoices();
            DrawWindow(true);
        } else if (IsHero(id)) {
            button::PlayClickSound();
            m_window.TakeHero(m_pos, id - FIRST_HERO_ID);
            ShowChoices();
            DrawWindow(true);
        } else if (id == TOWN_FRAME_ID || id == HERO_FRAME_ID) {
            button::PlayClickSound();
        }
        break;

    case widget::WIDGET_DESELECT:
        if (IsHero(id) || id == HERO_FRAME_ID)
            return Finish(msg);
        if (IsTown(id) && !(m_heroes && m_player.m_availableHeroesCount != 0))
            return Finish(msg);
        break;

    case widget::WIDGET_RIGHT_SELECT:
        if (id == TOWN_FRAME_ID)
            ShowTown(m_player.m_townType);
        else if (IsTown(id))
            ShowTown(TTownType(id - FIRST_TOWN_ID));
        else if (id == HERO_FRAME_ID)
            ShowHero(m_player.m_heroIndex);
        else if (IsHero(id))
            ShowHero(id - FIRST_HERO_ID);
        break;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

} // namespace

void ShowStartingHeroCard(const hero& startingHero)
{
    TStartingHeroCard card(startingHero);
    gpWindowManager->DoQuickView(&card);
}

void PickTownAndHero(TSingleSelectionWindow& window, i32 pos, u16 towns,
                     bool heroes, i32 screenX, i32 screenY)
{
    TTownHeroPicker picker(window, pos, towns, heroes, screenX, screenY);
    picker.DoModal(false);
}
