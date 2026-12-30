#include "platform.h"

#include <string.h>
#include <vector>

#include "artifactpicture.h"

#include "artifact.h"
#include "bitmap16.h"
#include "csprite.h"
#include "game.h"
#include "hdoptions.h"
#include "hero.h"
#include "iconwdgt.h"
#include "message.h"
#include "mousemgr.h"
#include "resourcemanager.h"
#include "scalers.h"
#include "spell_type.h"
#include "truecolor.h"
#include "widget.h"
#include "window.h"

namespace {
const char* const ARTIFACT_SPRITE = "artifact.def";
// The pictures of the scrolls, one frame a spell. They are made from the
// game's spell pictures when the first scroll is shown and stay in the
// resource cache under this name.
const char* const SCROLL_SPRITE = "def.SpScrArt";
const char* const SPELL_SPRITE = "SpellScr.def";

// A frame. The picture is reduced to 45 columns, of which the fourth from
// each side is left out; what lies under the artifact shows round it.
//
//         0                              43
//      0  +------------------------------+
//         |  transparent                 |
//      5  +----------------------------+ |
//         |                            | |
//         |  the spell's picture       | |
//         |                            | |
//     39  +----------------------------+ |
//         |  transparent                 |
//     44  +------------------------------+
const i32 FRAME_SIZE = ARTIFACT_ICON_SIZE;
const i32 PICTURE_LEFT = 0;
const i32 PICTURE_TOP = 5;
const i32 REDUCED_WIDTH = 45;
const i32 PICTURE_HEIGHT = 34;
const i32 SKIPPED_LEFT = 3;
const i32 SKIPPED_RIGHT = 41;
const i32 PICTURE_WIDTH = REDUCED_WIDTH - 2;
const double SCROLL_SHARPENING = 0.18;

// Where both sprites have the pictures, one frame a spell.
const i32 PICTURE_SEQUENCE = 0;

// What shows through the holes of a spell's picture, as 0x00RRGGBB.
const u32 HOLE_COLOR = 0x201010;

TPixelPlane PlaneOf(std::vector<u32>& pixels, i32 width, i32 height)
{
    TPixelPlane plane;
    plane.bits = &pixels[0];
    plane.width = width;
    plane.height = height;
    plane.pitch = width;
    return plane;
}

// The picture of one spell. It is sharpened with the empty rows above and
// below it, which darkens its first and last row.
Bitmap16Bit* MakeScrollPicture(CSprite& spells, i32 spell)
{
    const i32 width = spells.GetWidth();
    const i32 height = spells.GetHeight();
    const bool rgb565 = !TrueColorScreen();
    i32 x;
    i32 y;

    Bitmap16Bit full(width, height);
    for (y = 0; y < height; ++y) {
        for (x = 0; x < width; ++x)
            full.SetColor(x, y, HOLE_COLOR);
    }
    spells.Draw(PICTURE_SEQUENCE, spell, 0, 0, width, height, &full, 0, 0, false, true);
    std::vector<u32> source(width * height);
    for (y = 0; y < height; ++y) {
        for (x = 0; x < width; ++x)
            source[y * width + x] = full.GetColor(x, y);
    }

    std::vector<u32> frame(REDUCED_WIDTH * FRAME_SIZE, 0U);
    const TPixelPlane framePlane = PlaneOf(frame, REDUCED_WIDTH, FRAME_SIZE);
    TPixelPlane reduced = framePlane;
    reduced.bits = framePlane.Row(PICTURE_TOP);
    reduced.height = PICTURE_HEIGHT;
    ReduceSoftly(PlaneOf(source, width, height), reduced, rgb565);
    SharpenInside(framePlane, SCROLL_SHARPENING, rgb565);

    Bitmap16Bit* picture = new Bitmap16Bit(PICTURE_WIDTH, PICTURE_HEIGHT);
    for (y = 0; y < PICTURE_HEIGHT; ++y) {
        i32 to = 0;
        for (x = 0; x < REDUCED_WIDTH; ++x) {
            if (x == SKIPPED_LEFT || x == SKIPPED_RIGHT)
                continue;
            picture->SetColor(to, y, reduced.Row(y)[x]);
            ++to;
        }
    }
    return picture;
}

void MakeScrollSprite()
{
    CSprite* spells = ResourceManager::GetSprite(SPELL_SPRITE);
    if (!spells)
        return;
    const i32 count = spells->GetNumFrames(PICTURE_SEQUENCE);
    if (count > 0 && spells->GetWidth() > 0 && spells->GetHeight() > 0) {
        CSprite* scrolls = new CSprite(SCROLL_SPRITE, RType_interface,
                                       FRAME_SIZE, FRAME_SIZE);
        scrolls->AllocateSeq(PICTURE_SEQUENCE, count);
        scrolls->SetPalette(spells->GetPalette24());
        scrolls->ResetPalette();
        for (i32 spell = 0; spell < count; ++spell)
            scrolls->AddFrame(PICTURE_SEQUENCE, new CSpriteFrame(
                SCROLL_SPRITE, FRAME_SIZE, FRAME_SIZE,
                MakeScrollPicture(*spells, spell), PICTURE_LEFT, PICTURE_TOP));
        ResourceManager::AddSprite(scrolls);
    }
    ResourceManager::Dispose(spells);
}

// The number of scroll pictures, made now when they are not there yet.
i32 CountScrollPictures()
{
    if (!ResourceManager::IsCached(SCROLL_SPRITE)) {
        MakeScrollSprite();
        if (!ResourceManager::IsCached(SCROLL_SPRITE))
            return 0;
    }
    CSprite* scrolls = ResourceManager::GetSprite(SCROLL_SPRITE);
    const i32 count = scrolls->GetNumFrames(PICTURE_SEQUENCE);
    ResourceManager::Dispose(scrolls);
    return count;
}

// Without the HD data folder an artifact's icon always has artifact.def.
void ChooseSprite(iconWidget& icon, const char* name)
{
    if (gHDOptions.active && icon.Sprite
        && stricmp(icon.Sprite->get_Name(), name) != 0)
        icon.SetSprite(name);
}
}

bool ShowsSpellPicture(const type_artifact& artifact)
{
    return artifact.type == eArtifactSpellScroll && gHDOptions.active
        && kHDSpellScrollExtensions && artifact.spell >= 0
        && artifact.spell < CountScrollPictures();
}

TArtifactPicture GetArtifactPicture(const type_artifact& artifact)
{
    TArtifactPicture picture;
    if (ShowsSpellPicture(artifact)) {
        picture.m_sprite = SCROLL_SPRITE;
        picture.m_frame = artifact.spell;
    } else {
        picture.m_sprite = ARTIFACT_SPRITE;
        picture.m_frame = artifact.type;
    }
    return picture;
}

void SetArtifactIcon(iconWidget& icon, const type_artifact& artifact)
{
    const TArtifactPicture picture = GetArtifactPicture(artifact);
    ChooseSprite(icon, picture.m_sprite);
    icon.SetIconFrame(picture.m_frame);
}

void SetArtifactIcon(heroWindow& window, i32 widgetId,
                     const type_artifact& artifact)
{
    const TArtifactPicture picture = GetArtifactPicture(artifact);
    widget* icon = window.GetWidget(widgetId);
    if (icon)
        ChooseSprite(*static_cast<iconWidget*>(icon), picture.m_sprite);
    window.BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                            widgetId, picture.m_frame);
}

void SetArtifactPointer(const type_artifact& artifact)
{
    if (ShowsSpellPicture(artifact))
        gpMouseManager->SetPointer(artifact.spell, mouseManager::SCROLL_SET);
    else
        gpMouseManager->SetPointer(artifact.type, mouseManager::ARTIFACT_SET);
}
