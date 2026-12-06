#include "iconwdgt.h"

#include "button.h"
#include "csequence.h"
#include "csprite.h"
#include "cspriteframe.h"
#include "message.h"
#include "misc.h"
#include "palette.h"
#include "resourcemanager.h"
#include "window.h"
#include "winmgr.h"

iconWidget::iconWidget() : widget(0, 0, 0, 0, 0, 0)
{
    Sprite = NULL;
    Frame = 0;
    seqId = 0;
    BackColor = 0;
    IsFlipped = false;
}

iconWidget::iconWidget(int x, int y, int w, int h, int id, const char* image,
                       int frame, int sequence, bool flipped,
                       unsigned back_color, int style)
    : widget(x, y, w, h, id, style),
      Frame(frame),
      seqId(sequence),
      IsFlipped(flipped),
      BackColor(static_cast<unsigned short>(back_color)),
      PostPostWalkSequence(cs_wait)
{
    Sprite = image ? ResourceManager::GetSprite(image) : NULL;
}

// Complete removed widget's focusable field.
void iconWidget::initialize(int x, int y, int w, int h, int id,
    const char* image, int frame, int sequence, bool flipped,
    unsigned int back_color, int style, bool focusable)
{
    widget::initialize(x, y, w, h, id, style);
    Sprite = ResourceManager::GetSprite(image);
    Frame = frame;
    seqId = sequence;
    IsFlipped = flipped != 0;
    BackColor = static_cast<unsigned short>(back_color);
    PostPostWalkSequence = cs_wait;
}

iconWidget::~iconWidget()
{
    if (Sprite)
        ResourceManager::Dispose(Sprite);
}

int iconWidget::Main(message& msg)
{
    if (m_sleepCount > 0) {
        return 0;
    }

    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return widget::Main(msg);
        return 0;
    }

    bool isDisabled = false;
    if (status & WIDGET_DISABLED)
        isDisabled = true;

    int messageId = msg.id;
    switch (messageId) {
    case MESSAGE_WIDGET:
        if (msg.codeY == id) {
            switch (msg.codeX) {
            case WIDGET_SET_ICON_NAME:
                SetSprite(reinterpret_cast<const char*>(msg.extra));
                return 1;
            case WIDGET_SET_ICON_FRAME:
                SetIconFrame(msg.extra & 0xFFFF);
                return 1;
            case WIDGET_SET_ICON_SEQUENCE:
                SetIconSequence(msg.extra & 0xFFFF);
                return 1;
            case WIDGET_SET_ICON_COLOR:
                BackColor = static_cast<unsigned short>(msg.extra);
                return 1;
            case WIDGET_SET_PALETTE:
                SetPalette(reinterpret_cast<const char*>(msg.extra));
                return 1;
            case WIDGET_SET_PLAYER_PALETTE_COLORS:
                SetPlayerPaletteColors(msg.extra);
                return 1;
            }
        }
        if (isDisabled)
            return widget::Main(msg);
        break;

    case MESSAGE_LEFT_BUTTON_DOWN:
        if (isDisabled)
            return 0;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN: {
        short mouseX = msg.codeX - parentWindow->x;
        short mouseY = msg.codeY - parentWindow->y;
        if (mouseX >= x && mouseY >= y && mouseX < x + width
            && mouseY < y + height) {
            if (handle_click(true, messageId == MESSAGE_RIGHT_BUTTON_DOWN))
                return 1;
            if (msg.id == MESSAGE_RIGHT_BUTTON_DOWN) {
                msg.qualifier = MESSAGE_MODIFIER_RIGHT;
                msg.codeX = WIDGET_RIGHT_SELECT;
            } else {
                status |= WIDGET_SELECTED;
                msg.codeX = WIDGET_SELECT;
            }
            msg.id = MESSAGE_WIDGET;
            msg.codeY = id;
            return 2;
        }
        return 0;
    }

    case MESSAGE_LEFT_BUTTON_UP:
        if (isDisabled)
            return 0;
        // fall through
    case MESSAGE_RIGHT_BUTTON_UP:
        if (status & WIDGET_SELECTED) {
            status &= ~WIDGET_SELECTED;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = WIDGET_DESELECT;
            msg.codeY = id;
            if (handle_click(false, msg.id == MESSAGE_RIGHT_BUTTON_UP))
                return 1;
            if (msg.id == MESSAGE_RIGHT_BUTTON_UP)
                msg.qualifier = MESSAGE_MODIFIER_RIGHT;
            return 2;
        }
        return 0;

    default:
        if (isDisabled)
            return 0;
        break;
    }

    return widget::Main(msg);
}

void iconWidget::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

bool iconWidget::handle_click(bool down_click, bool right_click)
{
    return false;
}

int iconWidget::GetRealWidth() const
{
    return Sprite->GetWidth();
}

int iconWidget::GetRealHeight() const
{
    return Sprite->GetHeight();
}

// The creature path is the one with real arithmetic: it centres on the
// crop box of the FIRST FRAME OF THE cs_wait SEQUENCE (Sprite->s[2]
// ->f[0]), puts the portrait 275 rows up from the widget's bottom edge,
// and then clips the source rectangle on all four sides - each negative
// offset moving into sx/sy and shrinking sw/sh, each overrun clamping
// sw/sh against the widget box.
void iconWidget::Draw() const
{
    int drawX = x + parentWindow->x;
    int drawY = y + parentWindow->y;

    switch (style) {
    case ICON_STYLE_PLAIN:
        switch (Sprite->get_resType()) {
        case RType_sprite:
            Sprite->Draw(seqId, Frame, 0, 0, Sprite->GetWidth(), Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped, true);
            break;
        case RType_creature:
            Sprite->DrawCreature(seqId, Frame, 0, 0, Sprite->GetWidth(),
                Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped, 0);
            break;
        case RType_advobj:
            Sprite->DrawAdvObj(Frame, 0, 0, Sprite->GetWidth(), Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped);
            break;
        case RType_hero:
            Sprite->DrawHero(seqId, Frame, 0, 0, Sprite->GetWidth(),
                Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped);
            break;
        case RType_tileset:
            Sprite->DrawTile(Frame, 0, 0, Sprite->GetWidth(), Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped, false);
            break;
        case RType_pointer:
            Sprite->DrawPointer(Frame, gpWindowManager->screenBitmap,
                drawX, drawY, IsFlipped);
            break;
        case RType_interface:
            Sprite->DrawInterface(Frame, 0, 0, Sprite->GetWidth(),
                Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped);
            break;
        case RType_combat_hero:
            Sprite->DrawCombatHero(seqId, Frame, 0, 0, Sprite->GetWidth(),
                Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped);
            break;
        }
        break;

    case ICON_STYLE_CENTERED:
        if (Sprite->GetWidth() < width)
            drawX += (width - Sprite->GetWidth()) / 2;
        if (Sprite->GetHeight() + 2 < height)
            drawY += height - Sprite->GetHeight() - 2;
        switch (Sprite->get_resType()) {
        case RType_sprite:
            Sprite->Draw(seqId, Frame, 0, 0, Sprite->GetWidth(), Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped, true);
            break;
        case RType_creature:
            Sprite->DrawCreature(seqId, Frame, 0, 0, Sprite->GetWidth(),
                Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped, 0);
            break;
        case RType_advobj:
            Sprite->DrawAdvObj(Frame, 0, 0, Sprite->GetWidth(), Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped);
            break;
        case RType_hero:
            Sprite->DrawHero(seqId, Frame, 0, 0, Sprite->GetWidth(),
                Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped);
            break;
        case RType_tileset:
            Sprite->DrawTile(Frame, 0, 0, Sprite->GetWidth(), Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped, false);
            break;
        case RType_pointer:
            Sprite->DrawPointer(Frame, gpWindowManager->screenBitmap,
                drawX, drawY, IsFlipped);
            break;
        case RType_interface:
            Sprite->DrawInterface(Frame, 0, 0, Sprite->GetWidth(),
                Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped);
            break;
        case RType_combat_hero:
            Sprite->DrawCombatHero(seqId, Frame, 0, 0, Sprite->GetWidth(),
                Sprite->GetHeight(),
                gpWindowManager->screenBitmap, drawX, drawY, IsFlipped);
            break;
        }
        break;

    case ICON_STYLE_CREATURE: {
        int sx;
        int sy;
        int sw;
        int sh;
        int offX;
        int offY;

        sx = 0;
        sy = 0;
        sw = Sprite->GetWidth();
        sh = Sprite->GetHeight();
        offX = width / 2 - Sprite->GetCroppedWidth(cs_wait, 0) / 2 - Sprite->GetCroppedX(cs_wait, 0);
        offY = height - 275;
        if (offX < 0) {
            sx = -offX;
            sw += offX;
            offX = 0;
        }
        if (offY < 0) {
            sy = -offY;
            sh += offY;
            offY = 0;
        }
        if (offX + sw > width)
            sw = width - offX;
        if (offY + sh > height)
            sh = height - offY;
        Sprite->DrawCreature(seqId, Frame, sx, sy, sw, sh,
            gpWindowManager->screenBitmap, offX + drawX, offY + drawY, false, 0);
        break;
    }
    }
}

void iconWidget::SetIconFrame(int newFrame)
{
    Frame = newFrame % Sprite->GetNumFrames(seqId);
}

void iconWidget::SetIconSequence(int new_sequence)
{
    seqId = new_sequence;
    Frame = 0;
}

void iconWidget::SetPalette(const char* palette_name)
{
    TPalette16* newPalette = ResourceManager::GetPalette(palette_name);
    if (newPalette) {
        Sprite->SetPalette(newPalette->Palette);
        ResourceManager::Dispose(newPalette);
    }
}

void iconWidget::SetPlayerPaletteColors(int whichPlayer)
{
    ::SetPlayerPaletteColors(Sprite->GetPalette(), whichPlayer);
    ::SetPlayerPaletteColors(Sprite->GetPalette24(), whichPlayer);
}

void iconWidget::SetSprite(const char* new_sprite)
{
    if (Sprite)
        ResourceManager::Dispose(Sprite);
    Sprite = ResourceManager::GetSprite(new_sprite);
}

void iconWidget::NextRandomFrame()
{
    if (Frame + 1 < Sprite->GetNumFrames(seqId)) {
        SetIconFrame(Frame + 1);
        return;
    }
    int chosen;
    if (seqId == cs_prewalk) {
        chosen = cs_walk;
    } else if (seqId == cs_postwalk) {
        chosen = PostPostWalkSequence;
    } else {
        do {
            const struct {
                creature_seqid sequence_id;
                int chance;
            } sequenceList[11] = {
                {cs_walk, 65},
                {cs_wait, 15},
                {cs_defend, 5},
                {cs_fidget, 5},
                {cs_wince, 4},
                {cs_attack_ur, 1},
                {cs_attack_r, 1},
                {cs_attack_dr, 1},
                {cs_range_ur, 1},
                {cs_range_r, 1},
                {cs_range_dr, 1},
            };
            int roll = Random(1, 100);
            int cumulative = 0;
            unsigned int pick = 0;
            for (; pick < 11; ++pick) {
                cumulative += sequenceList[pick].chance;
                if (roll <= cumulative)
                    break;
            }
            chosen = sequenceList[pick].sequence_id;
        } while (Sprite->GetNumFrames(chosen) <= 0);
        if (chosen == cs_walk && seqId != cs_walk
            && Sprite->GetNumFrames(cs_prewalk) > 0) {
            chosen = cs_prewalk;
        } else if (chosen != cs_walk && seqId == cs_walk
                   && Sprite->GetNumFrames(cs_postwalk) > 0) {
            PostPostWalkSequence = chosen;
            chosen = cs_postwalk;
        }
    }
    SetIconSequence(chosen);
}

void iconWidget::NextRandomSiegeEngineFrame()
{
    if (Frame + 1 < Sprite->GetNumFrames(seqId)) {
        SetIconFrame(Frame + 1);
        return;
    }
    int chosen;
    do {
        const struct {
            creature_seqid sequence_id;
            int chance;
        } sequenceList[4] = {
            {cs_wait, 94},
            {cs_range_ur, 2},
            {cs_range_r, 2},
            {cs_range_dr, 2},
        };
        int roll = Random(1, 100);
        int cumulative = 0;
        unsigned int pick = 0;
        for (; pick < 4; ++pick) {
            cumulative += sequenceList[pick].chance;
            if (roll <= cumulative)
                break;
        }
        chosen = sequenceList[pick].sequence_id;
    } while (Sprite->GetNumFrames(chosen) <= 0);
    SetIconSequence(chosen);
}
