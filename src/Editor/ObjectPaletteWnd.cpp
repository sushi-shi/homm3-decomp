// The object palette. Three columns of object frames for the current
// slot's object types, scrolled by the window's vertical scroll bar. Each
// frame shows the object's shadow and sprite (with the player's flag for
// heroes), shrunk into the frame; frames of objects the client cannot place
// are drawn on the button face. The tip over a frame names its object.
//
// The frames are 66 pixels square, three to a row; the scroll position is
// in pixels:
//
//     +------+------+------+   y = -scrollPos
//     |  0   |  1   |  2   |
//   --+------+------+------+-- client top
//     |  3   |  4   |  5   |   object index =
//     +------+------+------+     (y + scrollPos) / 66 * 3 + x / 66
//     |  6   |      |      |   frames past the last object are empty
//     +------+------+------+
#include "Editor/ObjectPaletteWnd.h"
#include "terrain.h"

#include <algorithm>

#include "armygrp.h"
#include "artifact.h"
#include "csprite.h"
#include "gamecontext.h"
#include "objnames.h"
#include "retailobjecttype.h"
#include "videogamestate.h"
#include "Dialogs/Layout.h"
#include "Editor/Clamp.h"
#include "Editor/Colors.h"
#include "Editor/GameResource.h"
#include "Editor/Generator.h"
#include "Editor/Hero.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/ObjectSprites.h"
#include "Editor/ProgramPictures.h"
#include "Editor/Town.h"
#include "Editor/WindowsMetrics.h"
#include "Editor/resource.h"

namespace {
const dialogs::Cursor kArrowCursor;
}

// Collect each slot's object types from the object type table; the hero slot
// lists the hero classes first.
TObjectPaletteWnd::TObjectPaletteWnd(TObjectPaletteWndClient* pClient)
    : Canvas(dialogs::kFrame | dialogs::kScrollsDown),
      _m_pClient(pClient),
      _m_bChanged(true),
      _m_version(0),
      _m_slot(eSlotDirt),
      _m_player(ePlayerNone)
{
    // The class table's last row (kNumHeroClasses) is the random hero's.
    for (i32 heroClass = 0; heroClass <= kNumHeroClasses; heroClass++) {
        const TObjectType& objType = THero::s_akClassTraits[heroClass].m_objType;
        if (g_installedGameContext == GAME_CONTEXT_COMPLETE || objType.getExtra() < eClassPlaneswalker)
            _m_aSlotInfo[eSlotHeroes].m_objTypes.push_back(&objType);
    }
    for (i32 slot = 0; slot < kNumObjectSlots; slot++) {
        for (const TObjectType& objType : kObjectTypeTable.m_objectTypes) {
            if (objectTypeInSlot(objType, static_cast<TObjectSlot>(slot))
                && (g_installedGameContext == GAME_CONTEXT_COMPLETE || objType.getType() != TOWN
                    || objType.getExtra() < eTownConflux))
                _m_aSlotInfo[slot].m_objTypes.push_back(&objType);
        }
    }
}

i32 TObjectPaletteWnd::getWidth()
{
    return _s_kFrameSize * _s_kNumColumns + 2 + dialogs::kScrollBar;
}

// Show another slot at its saved scroll position, kept within its rows.
void TObjectPaletteWnd::setSlot(TObjectSlot newSlot)
{
    _m_slot = newSlot;
    OnSize();
}

// Heroes carry the player's flag, and the client may allow other objects.
void TObjectPaletteWnd::setPlayer(TPlayer newPlayer)
{
    _m_player = newPlayer;
    _m_bChanged = true;
    updateTools();
}

void TObjectPaletteWnd::updateTools()
{
    std::vector<bool> abToolEnabled;
    for (const TObjectType* pObjType : getObjectTypes())
        abToolEnabled.push_back(_m_pClient->onPaletteCanCreateObject(this, *pObjType));
    if (abToolEnabled != _m_abToolEnabled) {
        _m_abToolEnabled.swap(abToolEnabled);
        _m_bChanged = true;
    }
}

void TObjectPaletteWnd::OnSize()
{
    _scrollTo(_m_aSlotInfo[_m_slot].m_scrollPos);
    updateTools();
}

// Keep the position within the slot's rows.
void TObjectPaletteWnd::_scrollTo(i32 scrollPos)
{
    const i32 page = client().height;
    const i32 height = _computeHeight();
    scrollPos = ::clamp(0, scrollPos, std::max(height - page, 0));
    _m_aSlotInfo[_m_slot].m_scrollPos = scrollPos;
    setScrollBar(dialogs::Axis::Down, { height, page, scrollPos });
    _m_bChanged = true;
}

dialogs::Rect TObjectPaletteWnd::getFrame(i32 tool) const
{
    return { tool % _s_kNumColumns * _s_kFrameSize,
             tool / _s_kNumColumns * _s_kFrameSize - _m_aSlotInfo[_m_slot].m_scrollPos, _s_kFrameSize, _s_kFrameSize };
}

// The type whose frame a point of the client area is in, or null.
const TObjectType* TObjectPaletteWnd::_findObjectType(dialogs::Point point) const
{
    const u32 tool = (point.y + _m_aSlotInfo[_m_slot].m_scrollPos) / _s_kFrameSize * _s_kNumColumns
                     + point.x / _s_kFrameSize;
    return tool < getObjectTypes().size() ? getObjectTypes()[tool] : NULL;
}

// Draw the frames in sight; the rest is button face.
const T16bppBitmap& TObjectPaletteWnd::getPicture()
{
    const i32 width = client().width;
    const i32 height = client().height;
    if (static_cast<i32>(_m_backBuffer.getWidth()) != width || static_cast<i32>(_m_backBuffer.getHeight()) != height) {
        _m_backBuffer.create(width, height);
        _m_bChanged = true;
    }
    if (!_m_bChanged)
        return _m_backBuffer;
    _m_bChanged = false;
    ++_m_version;
    _m_backBuffer.fillRect(0, 0, width, height, kButtonFacePixel);
    for (i32 tool = 0; tool < static_cast<i32>(getObjectTypes().size()); ++tool) {
        const dialogs::Rect frame = getFrame(tool);
        if (frame.bottom() > 0 && frame.y < height)
            _drawTool(tool);
    }
    return _m_backBuffer;
}

// A frame is a rectangle on the window colour, or on the button face when the
// client cannot place the object. The object's shadow, then its sprite
// (translucent when it cannot be placed), each with the player's flag for a
// hero, are drawn into an image, which is shrunk to fit inside the frame's
// border, keeping its proportions, and centred:
//
//     +----------------+   frame, 66 x 66
//     |+--------------+|   1-pixel border
//     ||   +------+   ||
//     ||   |sprite|   ||   at most 64 x 64, never enlarged
//     ||   +------+   ||
//     |+--------------+|
//     +----------------+
void TObjectPaletteWnd::_drawTool(i32 tool)
{
    const bool bEnabled = _m_abToolEnabled[tool];
    const u16 background = bEnabled ? kWindowPixel : kButtonFacePixel;
    const dialogs::Rect frame = getFrame(tool);
    _m_backBuffer.fillRect(frame.x, frame.y, frame.width, frame.height, kWindowFramePixel);
    _m_backBuffer.fillRect(frame.x + 1, frame.y + 1, frame.width - 2, frame.height - 2, background);

    void (CSprite::*pfnDraw)(i32, i32, i32, i32, i32, u16*, i32, i32, i32, i32, i32, u16, bool) const =
        &CSprite::DrawAdvObjWithFlag;
    if (!bEnabled)
        pfnDraw = &CSprite::DrawAdvObjWithFlagAlpha;
    const TObjectType& objType = *getObjectTypes()[tool];
    const bool bHero = _m_player != ePlayerNone
                       && (objType.getType() == HERO || objType.getType() == RANDOM_HERO
                           || objType.getType() == HERO_PLACEHOLDER);
    const TObjectSpritePtr pObjSprite(objType);
    const i32 srcWidth = pObjSprite->GetWidth();
    const i32 srcHeight = pObjSprite->GetHeight();
    T16bppBitmap image(srcWidth, srcHeight);
    image.fillRect(0, 0, srcWidth, srcHeight, background);
    const auto drawShadow = [&](const CSprite& sprite) {
        sprite.DrawAdvObjShadow(0, 0, 0, srcWidth, srcHeight, image.getPixels(), 0, 0, srcWidth, srcHeight,
                                image.getPitch(), false);
    };
    const auto draw = [&](const CSprite& sprite, u16 flagColor) {
        (sprite.*pfnDraw)(0, 0, 0, srcWidth, srcHeight, image.getPixels(), 0, 0, srcWidth, srcHeight, image.getPitch(),
                          flagColor, false);
    };
    drawShadow(*pObjSprite.get());
    if (bHero)
        drawShadow(*THeroFlagSpritePtr(_m_player).get());
    draw(*pObjSprite.get(), akPlayerColor[_m_player + 1]);
    if (bHero)
        draw(*THeroFlagSpritePtr(_m_player).get(), 0);

    const i32 kInside = _s_kFrameSize - 2;
    i32 dstWidth = std::min(srcWidth, kInside);
    i32 dstHeight = std::min(srcHeight, kInside);
    if (srcWidth >= srcHeight)
        dstHeight = srcHeight * dstWidth / srcWidth;
    else
        dstWidth = srcWidth * dstHeight / srcHeight;
    const i32 left = frame.x + 1 + (kInside - dstWidth) / 2;
    const i32 top = frame.y + 1 + (kInside - dstHeight) / 2;
    for (i32 y = 0; y < dstHeight; ++y) {
        if (top + y < 0 || top + y >= static_cast<i32>(_m_backBuffer.getHeight()))
            continue;
        const u16* pSrc = image.getLine(y * srcHeight / dstHeight);
        u16* pDest = _m_backBuffer.getLine(top + y) + left;
        for (i32 x = 0; x < dstWidth; ++x)
            pDest[x] = pSrc[x * srcWidth / dstWidth];
    }
}

void TObjectPaletteWnd::onPaint(dialogs::Drawing& drawing)
{
    const T16bppBitmap& picture = getPicture();
    drawing.picture({ 0, 0 }, picture.getLine(0), picture.getWidth(), picture.getHeight(),
                    picture.getPitch() / sizeof(u16), _m_version);
}

// Scroll by a frame for a line and by the client height for a page.
void TObjectPaletteWnd::onScroll(dialogs::Axis, dialogs::ScrollStep step, i32 position)
{
    const i32 scrollPos = _m_aSlotInfo[_m_slot].m_scrollPos;
    switch (step) {
    case dialogs::ScrollStep::LineBack:
        _scrollTo(scrollPos - _s_kFrameSize);
        break;
    case dialogs::ScrollStep::LineOn:
        _scrollTo(scrollPos + _s_kFrameSize);
        break;
    case dialogs::ScrollStep::PageBack:
        _scrollTo(scrollPos - client().height);
        break;
    case dialogs::ScrollStep::PageOn:
        _scrollTo(scrollPos + client().height);
        break;
    case dialogs::ScrollStep::To:
        _scrollTo(position);
        break;
    }
}

// The wheel, which the original's palette leaves to the map, scrolls by a
// frame for each notch.
void TObjectPaletteWnd::onWheel(i32 notches, u32)
{
    _scrollTo(_m_aSlotInfo[_m_slot].m_scrollPos - notches * _s_kFrameSize);
    onPointerMoved(pointer());
}

// A press on an object's frame hands the object to the client.
void TObjectPaletteWnd::onButtonDown(dialogs::MouseButton button, u32)
{
    const TObjectType* pObjType = _findObjectType(pointer());
    if (button == dialogs::MouseButton::Left && pObjType != NULL)
        _m_pClient->onPaletteGrabObject(this, *pObjType);
}

// The open hand and the object's name over a frame, the arrow elsewhere.
void TObjectPaletteWnd::onPointerMoved(dialogs::Point point)
{
    const TObjectType* pObjType = _findObjectType(point);
    setCursor(pObjType != NULL ? getProgramCursor(IDC_OPEN_HAND) : kArrowCursor);
    setTip(pObjType != NULL ? _getName(*pObjType) : "");
}

// The name of the artifact, hero class, town, creature, mine, bank, dwelling,
// resource or garrison type for those, the object type's for the rest.
std::string TObjectPaletteWnd::_getName(const TObjectType& objType)
{
    const i32 extra = objType.getExtra();
    switch (objType.getType()) {
    case ARTIFACT:
        return akArtifactTraits[extra].m_name;
    case HERO:
        return THero::s_akClassTraits[extra].m_name;
    case TOWN:
        return TTown::s_akTypeTraits[extra].m_pName;
    case MONSTER:
        return akCreatureTypeTraits[extra].m_name;
    case MINE:
    case ABANDONED_MINE:
        return TMine::s_akMineTypeTraits[extra].m_name;
    case CREATURE_BANK:
        return akCreatureBankTypeTraits[extra].m_name;
    case CREATURE_GENERATOR_1:
        return TGenerator::s_akGenerator1TypeTraits[extra].m_name;
    case CREATURE_GENERATOR_4:
        return TGenerator::s_akGenerator4TypeTraits[extra].m_name;
    case RANDOM_DWELLING_LVL:
        return TRandomlyAlignedGenerator::s_akTypeTraits[extra].m_name;
    case RANDOM_DWELLING_FACTION:
        return TRandomlyLeveledGenerator::s_akTypeTraits[extra].m_name;
    case RESOURCE:
        return akGameResourceTypeTraits[extra].m_name;
    case GARRISON:
    case GARRISON2:
        return TGarrison::s_akTypeTraits[extra].m_name;
    default:
        return akAdvObjectTypeTraits[objType.getType()].m_name;
    }
}
