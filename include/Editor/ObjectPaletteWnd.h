// The object palette. Three columns of object frames for the current
// slot's object types, scrolled vertically; the tip over a frame names its
// object. The client decides which object types can be placed and takes the
// one the user grabs.
//
// The palette keeps the client, the enabled flags of the frames in sight, the
// picture, the current slot, one _TSlotInfo per slot (its saved scroll
// position and the object types the constructor collects from
// kObjectTypeTable) and the player.
#ifndef HOMM3_EDITOR_OBJECTPALETTEWND_H
#define HOMM3_EDITOR_OBJECTPALETTEWND_H

#include "Platform/Utf8.h"
#include <vector>

#include "fixed_ints.h"
#include "objecttype.h"
#include "Dialogs/Canvas.h"
#include "Editor/Array.h"
#include "Editor/ObjectTypeTable.h"
#include "Editor/Player.h"
#include "Editor/T16bppBitmap.h"

class TObjectPaletteWndClient;

class TObjectPaletteWnd : public dialogs::Canvas {
public:
    explicit TObjectPaletteWnd(TObjectPaletteWndClient* pClient);

    void setSlot(TObjectSlot newSlot);
    void setPlayer(TPlayer newPlayer);
    // Ask the client again which objects can be placed.
    void updateTools();
    // Three frames and the scroll bar.
    static i32 getWidth();
    // The canvas has another size.
    void OnSize();

    // The picture as it is on the screen.
    const T16bppBitmap& getPicture();
    void onPaint(dialogs::Drawing& drawing) override;

    // The current slot's types, and the place of one's frame in the client
    // area.
    const std::vector<const TObjectType*>& getObjectTypes() const { return _m_aSlotInfo[_m_slot].m_objTypes; }
    dialogs::Rect getFrame(i32 tool) const;

protected:
    void onPointerMoved(dialogs::Point point) override;
    void onButtonDown(dialogs::MouseButton button, u32 modifiers) override;
    void onWheel(i32 notches, u32 modifiers) override;
    void onScroll(dialogs::Axis axis, dialogs::ScrollStep step, i32 position) override;

private:
    // A slot's saved scroll position (pixels) and its object types.
    struct _TSlotInfo {
        i32 m_scrollPos = 0;
        std::vector<const TObjectType*> m_objTypes;
    };

    // The palette's columns of object frames, and a frame's width and height.
    enum { _s_kNumColumns = 3, _s_kFrameSize = 66 };

    const TObjectType* _findObjectType(dialogs::Point point) const;
    static utf8::Text _getName(const TObjectType& objType);
    void _scrollTo(i32 scrollPos);
    void _drawTool(i32 tool);
    i32 _computeHeight() const
    {
        return static_cast<i32>(getObjectTypes().size() + _s_kNumColumns - 1) / _s_kNumColumns * _s_kFrameSize;
    }

    TObjectPaletteWndClient* _m_pClient;
    // One for each type of the slot.
    std::vector<bool> _m_abToolEnabled;
    T16bppBitmap _m_backBuffer;
    bool _m_bChanged;
    u32 _m_version;
    TObjectSlot _m_slot;
    TArray<_TSlotInfo, kNumObjectSlots> _m_aSlotInfo;
    TPlayer _m_player;
};

class TObjectPaletteWndClient {
public:
    virtual bool onPaletteCanCreateObject(TObjectPaletteWnd* pPaletteWnd, const TObjectType& objType) = 0;
    virtual void onPaletteGrabObject(TObjectPaletteWnd* pPaletteWnd, const TObjectType& objType) = 0;

protected:
    ~TObjectPaletteWndClient() {}
};

#endif
