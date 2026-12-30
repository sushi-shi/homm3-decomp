#include "platform.h"

#include <string.h>
#include <vector>

#include "artifactpicture.h"

#include "artifact.h"
#include "csprite.h"
#include "game.h"
#include "hdoptions.h"
#include "hero.h"
#include "iconwdgt.h"
#include "message.h"
#include "mousemgr.h"
#include "palette.h"
#include "resourcemanager.h"
#include "scalers.h"
#include "spell_type.h"
#include "widget.h"
#include "window.h"

namespace {
const char* const ARTIFACT_SPRITE = "artifact.def";
// The pictures of the scrolls, one frame a spell. They are made from the
// game's spell pictures when the first scroll is shown and stay in the
// resource cache under this name.
const char* const SCROLL_SPRITE = "def.SpScrArt";
const char* const SPELL_SPRITE = "SpellScr.def";

// A frame. The picture is scaled to 45 columns, of which the fourth from
// each side is left out; the last column of the frame stays dark.
//
//         0                              43
//      0  +------------------------------+
//         |  dark                        |
//      5  +----------------------------+ |
//         |                            | |
//         |  the spell's picture       | |
//         |                            | |
//     39  +----------------------------+ |
//         |  dark                        |
//     44  +------------------------------+
const i32 FRAME_SIZE = ARTIFACT_ICON_SIZE;
const i32 PICTURE_TOP = 5;
const i32 PICTURE_WIDTH = 45;
const i32 PICTURE_HEIGHT = 34;
const i32 SKIPPED_LEFT = 3;
const i32 SKIPPED_RIGHT = 41;

// What shows through the holes of a spell's picture, and the frame round
// it, as 0x00RRGGBB.
const u32 HOLE_COLOR = 0x201010;
const u32 DARK_COLOR = 0x000003;

// The palette entry nearest to a colour, found once for each colour of 5
// bits a channel. The first entries stand for shadows and holes.
class TNearestColor {
public:
    explicit TNearestColor(const TPalette24& palette)
        : m_palette(palette),
          m_found(static_cast<size_t>(1 << 15), static_cast<u8>(0))
    {
    }

    u8 Find(u32 color)
    {
        const i32 red = (color >> 16) & 0xff;
        const i32 green = (color >> 8) & 0xff;
        const i32 blue = color & 0xff;
        u8& found = m_found[((red >> 3) << 10) | ((green >> 3) << 5) | (blue >> 3)];
        if (found != 0)
            return found;
        i32 least = 0x7fffffff;
        for (i32 i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
            const u8* entry = m_palette.Palette + 3 * i;
            const i32 redOff = red - entry[0];
            const i32 greenOff = green - entry[1];
            const i32 blueOff = blue - entry[2];
            const i32 distance = 2 * redOff * redOff + 4 * greenOff * greenOff
                + blueOff * blueOff;
            if (distance < least) {
                least = distance;
                found = static_cast<u8>(i);
            }
        }
        return found;
    }

private:
    const TPalette24& m_palette;
    std::vector<u8> m_found;
};

TPixelPlane PlaneOf(std::vector<u32>& pixels, i32 width, i32 height)
{
    TPixelPlane plane;
    plane.bits = &pixels[0];
    plane.width = width;
    plane.height = height;
    plane.pitch = width;
    return plane;
}

void MakeScrollSprite()
{
    CSprite* spells = ResourceManager::GetSprite(SPELL_SPRITE);
    if (!spells)
        return;
    const i32 count = spells->GetNumFrames(0);
    const i32 width = spells->GetWidth();
    const i32 height = spells->GetHeight();
    if (count > 0 && width > 0 && height > 0) {
        CSprite* scrolls = new CSprite(SCROLL_SPRITE, RType_interface,
                                       FRAME_SIZE, FRAME_SIZE);
        scrolls->AllocateSeq(0, count);
        scrolls->SetPalette(spells->GetPalette24());
        scrolls->ResetPalette();

        const TPalette24& palette = spells->GetPalette24();
        TNearestColor nearest(palette);
        std::vector<u32> source(width * height);
        std::vector<u32> scaled(PICTURE_WIDTH * PICTURE_HEIGHT);
        std::vector<u32> sharpened(PICTURE_WIDTH * PICTURE_HEIGHT);
        const TPixelPlane sourcePlane = PlaneOf(source, width, height);
        const TPixelPlane scaledPlane =
            PlaneOf(scaled, PICTURE_WIDTH, PICTURE_HEIGHT);
        const TPixelPlane sharpPlane =
            PlaneOf(sharpened, PICTURE_WIDTH, PICTURE_HEIGHT);
        const RECT all = {0, 0, PICTURE_WIDTH, PICTURE_HEIGHT};

        for (i32 spell = 0; spell < count; ++spell) {
            const CSpriteFrame* picture = spells->GetFrame(0, spell);
            i32 x;
            i32 y;
            for (y = 0; y < height; ++y) {
                for (x = 0; x < width; ++x) {
                    const i32 index = picture->GetPixel(x, y);
                    const u8* entry = palette.Palette + 3 * index;
                    source[y * width + x] = index < GENERAL_RLE_FIRST_COLOR
                        ? HOLE_COLOR
                        : (entry[0] << 16) | (entry[1] << 8) | entry[2];
                }
            }
            ScaleBilinear(sourcePlane, scaledPlane, all, SHARPEN_NONE);
            SharpenFiveTap(scaledPlane, sharpPlane, all, SHARPEN_CROSS_FIFTH);

            u8 pixels[FRAME_SIZE * FRAME_SIZE];
            memset(pixels, nearest.Find(DARK_COLOR), sizeof(pixels));
            for (y = 0; y < PICTURE_HEIGHT; ++y) {
                i32 to = 0;
                for (x = 0; x < PICTURE_WIDTH; ++x) {
                    if (x == SKIPPED_LEFT || x == SKIPPED_RIGHT)
                        continue;
                    pixels[(PICTURE_TOP + y) * FRAME_SIZE + to] =
                        nearest.Find(sharpened[y * PICTURE_WIDTH + x]);
                    ++to;
                }
            }
            scrolls->AddFrame(0, new CSpriteFrame(SCROLL_SPRITE, FRAME_SIZE,
                                                  FRAME_SIZE, pixels,
                                                  sizeof(pixels)));
        }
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
    const i32 count = scrolls->GetNumFrames(0);
    ResourceManager::Dispose(scrolls);
    return count;
}

bool ShowsSpell(const type_artifact& artifact)
{
    return artifact.type == eArtifactSpellScroll && gHDOptions.active
        && kHDSpellScrollExtensions && artifact.spell >= 0
        && artifact.spell < CountScrollPictures();
}

// Without the HD data folder an artifact's icon always has artifact.def.
void ChooseSprite(iconWidget& icon, const char* name)
{
    if (gHDOptions.active && icon.Sprite
        && stricmp(icon.Sprite->get_Name(), name) != 0)
        icon.SetSprite(name);
}
}

TArtifactPicture GetArtifactPicture(const type_artifact& artifact)
{
    TArtifactPicture picture;
    if (ShowsSpell(artifact)) {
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
    if (ShowsSpell(artifact))
        gpMouseManager->SetPointer(artifact.spell, mouseManager::SCROLL_SET);
    else
        gpMouseManager->SetPointer(artifact.type, mouseManager::ARTIFACT_SET);
}
