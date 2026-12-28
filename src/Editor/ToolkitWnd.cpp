// The toolkit window. It has the five toolkits and the object palette in it
// and shows one of them at a time.
#include "Editor/ToolkitWnd.h"

TToolkitWnd::TToolkitWnd(TToolkitWndClient* pClient)
    : Dialog(dialogs::kEmptyPanel),
      _m_pClient(pClient),
      _m_objectPaletteWnd(static_cast<TObjectPaletteWnd&>(adopt(
          std::make_unique<TObjectPaletteWnd>(static_cast<TObjectPaletteWndClient*>(this)))))
{
    show();
    for (TToolkitBase* pToolkit : { static_cast<TToolkitBase*>(&_m_terrainToolkit), static_cast<TToolkitBase*>(&_m_riverToolkit),
                                    static_cast<TToolkitBase*>(&_m_roadToolkit), static_cast<TToolkitBase*>(&_m_eraseToolkit),
                                    static_cast<TToolkitBase*>(&_m_obstacleToolkit) })
        pToolkit->create(*this);
    _m_objectPaletteWnd.show(false);
}

void TToolkitWnd::showObjectPalette(TObjectSlot slot)
{
    _m_objectPaletteWnd.setSlot(slot);
    _showPane(_m_objectPaletteWnd);
}

// The palette's questions go to the window's own client.
bool TToolkitWnd::onPaletteCanCreateObject(TObjectPaletteWnd*, const TObjectType& objType)
{
    return _m_pClient->onToolkitCanCreateObject(this, objType);
}

void TToolkitWnd::onPaletteGrabObject(TObjectPaletteWnd*, const TObjectType& objType)
{
    _m_pClient->onToolkitGrabObject(this, objType);
}

void TToolkitWnd::_showPane(dialogs::Control& pane)
{
    for (dialogs::Control* pControl : children())
        pControl->show(pControl == &pane);
}

void TToolkitWnd::onSize()
{
    const dialogs::Rect whole{ 0, 0, rect().width, rect().height };
    for (dialogs::Control* pControl : children()) {
        pControl->setRect(whole);
        if (auto* pToolkit = dynamic_cast<TToolkitBase*>(pControl))
            pToolkit->onSize();
    }
    _m_objectPaletteWnd.OnSize();
}
