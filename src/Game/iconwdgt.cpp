#include "va.h"

#include "iconwdgt.h"

#include "csequence.h"
#include "csprite.h"
#include "cspriteframe.h"
#include "message.h"
#include "misc.h"
#include "palette.h"
#include "resourcemanager.h"
#include "window.h"
#include "wingraph.h"
#include "winmgr.h"


DC_ADDRESS(0x0d92fc, 0x54)
DC_LOC(35, 7)
iconWidget::iconWidget() : widget(0, 0, 0, 0, 0, 0)
{
    Sprite = NULL;
    Frame = 0;
    seqId = 0;
    BackColor = 0;
    IsFlipped = false;
}

VA_COMPGEN(0x004ea6f0, 0x21, SCALAR_DELETING_DTOR, iconWidget)

VA(0x004ea720, 0x8C)
DC_ADDRESS(0x0d9350, 0xa2)
MAC_ADDRESS(0x10c3f0, 0xa8)
OD_ADDRESS(0x586690, 0xc8)
DC_LOC(63, 9)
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
    if (image)
        Sprite = ResourceManager::GetSprite(image);
    else
        Sprite = NULL;
}

// Complete removed widget's focusable field (DC +0x20) and the parameter
// that set it: the /Od SoD 3.1 body (0x586790) takes eleven arguments
// (ret 0x2c) and stores the flipped flag as it comes.
DC_ADDRESS(0x0d93f4, 0x6e)
DC_LOC(75, 11)
void iconWidget::initialize(int x, int y, int w, int h, int id,
    const char* image, int frame, int sequence, bool flipped,
    unsigned int back_color, int style)
{
    widget::initialize(x, y, w, h, id, style);
    Sprite = ResourceManager::GetSprite(image);
    Frame = frame;
    seqId = sequence;
    IsFlipped = flipped;
    BackColor = static_cast<unsigned short>(back_color);
    PostPostWalkSequence = cs_wait;
}

VA(0x004ea7b0, 0x55)
DC_ADDRESS(0x0d9464, 0x3e)
MAC_ADDRESS(0x10c498, 0x7c)
OD_ADDRESS(0x586830, 0x69)
DC_LOC(88, 4)
iconWidget::~iconWidget()
{
    if (Sprite)
        ResourceManager::Dispose(Sprite);
}

// E:\gamedcs\iconwdgt.cpp:119
// DC 151 calls SetIconSequence; its 447..448 stores are seqId then Frame.
// DC 159 calls the ordinary SetPalette helper. Both helpers are inlined
// here.

// DC 190..217 and 229..245 retain nested mouse-hit and selected scopes.
// Mac retains three widget::Main calls: inactive, unhandled disabled widget
// message, and the shared active tail.
VA(0x004ea810, 0x2F4)
DC_ADDRESS(0x0d94a4, 0x212)
MAC_ADDRESS(0x10c514, 0x33c)  // vtable 0x63ec48 slot 2
OD_ADDRESS(0x5868c0, 0x3be)
DC_LOC(119, 134)
int iconWidget::Main(message& msg)
{
    short mouseX;
    short mouseY;
    if (is_asleep())
        return 0;

    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return widget::Main(msg);
        return 0;
    }

    bool isDisabled = false;
    if (status & WIDGET_DISABLED)
        isDisabled = true;

    switch (msg.id) {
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
                BackColor = msg.extra & 0xFFFF;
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
    case MESSAGE_RIGHT_BUTTON_DOWN:
        mouseX = msg.codeX - parentWindow->x;
        mouseY = msg.codeY - parentWindow->y;
        if (mouseX >= x && mouseY >= y && mouseX < x + width
            && mouseY < y + height) {
            if (handle_click(true, msg.id == MESSAGE_RIGHT_BUTTON_DOWN))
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

// The DC roster's handle_click slot, immediately before GetRealWidth and
// GetRealHeight; vtable slot 13. Both arguments are dead - it returns a
// bare zero. The public UAA_N_N0 signature preserves native Boolean click
// values.
VA(0x004eab10, 0x5)
DC_ADDRESS(0x0d96b8, 0x4)
MAC_ADDRESS(0x10c850, 0x8)  // anchor-vtable (slot 13 of 0x63ec48)
DC_LOC(257, 2)  // DC stub
bool iconWidget::handle_click(bool down_click, bool right_click)
{
    return false;
}

VA(0x004eab20, 0x7)
DC_ADDRESS(0x0d96bc, 0x12)
MAC_ADDRESS(0x10c858, 0xc)
DC_LOC(263, 2)
int iconWidget::GetRealWidth() const
{
    return Sprite->GetWidth();
}

VA(0x004eab30, 0x7)
DC_ADDRESS(0x0d96d0, 0x12)
MAC_ADDRESS(0x10c864, 0xc)
DC_LOC(269, 2)
int iconWidget::GetRealHeight() const
{
    return Sprite->GetHeight();
}

// CodeView's formal type proves two arguments; the empty hook shares the
// two-argument return body.
DC_ADDRESS(0x0d96e4, 0x4)
MAC_ADDRESS(0x10c870, 0x4)
DC_LOC(275, 2)  // DC stub
void iconWidget::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

// The creature path is the one with real arithmetic: it centres on the
// crop box of the FIRST FRAME OF THE cs_wait SEQUENCE (Sprite->s[2]
// ->f[0]), puts the portrait 275 rows up from the widget's bottom edge,
// and then clips the source rectangle on all four sides - each negative
// offset moving into sx/sy and shrinking sw/sh, each overrun clamping
// sw/sh against the widget box.
VA(0x004eab40, 0x4B0)
DC_ADDRESS(0x0d96e8, 0x592)
MAC_ADDRESS(0x10c874, 0x6ec)
DC_LOC(280, 154)
void iconWidget::Draw() const
{
    // Chinese: Complete draws without testing the frame.
    if (Frame < 0)
        return;
    int drawX = parentWindow->x + x;
    int drawY = parentWindow->y + y;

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
        offX = width / 2 - (Sprite->GetCroppedX(cs_wait, 0) + Sprite->GetCroppedWidth(cs_wait, 0) / 2);
        offY = height - 275;
        if (offX < 0) {
            sx += -offX;
            sw -= -offX;
            offX = 0;
        }
        if (offY < 0) {
            sy += -offY;
            sh -= -offY;
            offY = 0;
        }
        if (offX + sw > width)
            sw = width - offX;
        if (offY + sh > height)
            sh = height - offY;
        Sprite->DrawCreature(seqId, Frame, sx, sy, sw, sh,
            gpWindowManager->screenBitmap, drawX + offX, drawY + offY, false, 0);
        break;
    }

    }
}

VA(0x004eaff0, 0x3E)
DC_ADDRESS(0x0d9c7c, 0x28)
MAC_ADDRESS(0x10cf60, 0x50)
OD_ADDRESS(0x587810, 0x35)
DC_LOC(437, 5)
void iconWidget::SetIconFrame(int newFrame)
{
    Frame = newFrame % Sprite->GetNumFrames(seqId);
}

// Dreamcast line 447 stores new_sequence to seqId and line 448 clears Frame,
// as Main's inlined WIDGET_SET_ICON_SEQUENCE arm does.
DC_ADDRESS(0x0d9ca4, 0x8)
MAC_ADDRESS(0x10cfb0, 0x10)
DC_LOC(444, 5)
void iconWidget::SetIconSequence(int new_sequence)
{
    seqId = new_sequence;
    Frame = 0;
}

DC_ADDRESS(0x0d9cac, 0x32)
MAC_ADDRESS(0x10cfc0, 0x60)
DC_LOC(452, 8)
void iconWidget::SetPalette(const char* palette_name)
{
    TPalette16* newPalette = ResourceManager::GetPalette(palette_name);
    if (newPalette) {
        Sprite->SetPalette(newPalette->Palette);
        ResourceManager::Dispose(newPalette);
    }
}

DC_ADDRESS(0x0d9ce0, 0x84)
MAC_ADDRESS(0x10d020, 0x54)
DC_LOC(462, 5)
void iconWidget::SetPlayerPaletteColors(int whichPlayer)
{
    ::SetPlayerPaletteColors(Sprite->GetPalette(), whichPlayer);
    // DC 465 calls the non-const GetPalette24 reference accessor.
    ::SetPlayerPaletteColors(Sprite->GetPalette24(), whichPlayer);
}

VA(0x004eb030, 0x22)
DC_ADDRESS(0x0d9d64, 0x2a)
MAC_ADDRESS(0x10d074, 0x5c)
OD_ADDRESS(0x587960, 0x3f)
DC_LOC(470, 6)
void iconWidget::SetSprite(const char* new_sprite)
{
    if (Sprite)
        ResourceManager::Dispose(Sprite);
    Sprite = ResourceManager::GetSprite(new_sprite);
}

VA(0x004eb060, 0x1EB)
DC_ADDRESS(0x0d9d90, 0x158)
MAC_ADDRESS(0x10d0d0, 0x210)
OD_ADDRESS(0x5879b0, 0x1df)
DC_LOC(478, 92)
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

VA(0x004eb250, 0xED)
DC_ADDRESS(0x0d9ee8, 0xac)
MAC_ADDRESS(0x10d2e0, 0x190)
OD_ADDRESS(0x587c10, 0xf5)
DC_LOC(572, 46)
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
