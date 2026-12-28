// The toolkit window: the terrain, river, road, erase and obstacle
// toolkits and the object palette, of which it shows one at a time over its
// whole area. It passes the palette's questions on to its own client.
#ifndef HOMM3_EDITOR_TOOLKITWND_H
#define HOMM3_EDITOR_TOOLKITWND_H

#include "Dialogs/Dialog.h"
#include "Editor/EraseToolkit.h"
#include "Editor/ObjectPaletteWnd.h"
#include "Editor/ObstacleToolkit.h"
#include "Editor/RiverToolkit.h"
#include "Editor/RoadToolkit.h"
#include "Editor/TerrainToolkit.h"

class TToolkitWndClient;

class TToolkitWnd : public dialogs::Dialog, private TObjectPaletteWndClient {
public:
    explicit TToolkitWnd(TToolkitWndClient* pClient);

    void showTerrainToolkit() { _showPane(_m_terrainToolkit); }
    void showRiverToolkit() { _showPane(_m_riverToolkit); }
    void showRoadToolkit() { _showPane(_m_roadToolkit); }
    void showEraseToolkit() { _showPane(_m_eraseToolkit); }
    void showObstacleToolkit() { _showPane(_m_obstacleToolkit); }
    void showObjectPalette(TObjectSlot slot);
    void setPlayer(TPlayer player) { _m_objectPaletteWnd.setPlayer(player); }
    // The map may take other objects now.
    void updatePalette() { _m_objectPaletteWnd.updateTools(); }
    TObjectPaletteWnd& getPalette() { return _m_objectPaletteWnd; }

    void onSize() override;

private:
    bool onPaletteCanCreateObject(TObjectPaletteWnd* pPaletteWnd, const TObjectType& objType) override;
    void onPaletteGrabObject(TObjectPaletteWnd* pPaletteWnd, const TObjectType& objType) override;

    void _showPane(dialogs::Control& pane);

    TToolkitWndClient* _m_pClient;
    TTerrainToolkit _m_terrainToolkit;
    TRiverToolkit _m_riverToolkit;
    TRoadToolkit _m_roadToolkit;
    TEraseToolkit _m_eraseToolkit;
    TObstacleToolkit _m_obstacleToolkit;
    TObjectPaletteWnd& _m_objectPaletteWnd;
};

class TToolkitWndClient {
public:
    virtual bool onToolkitCanCreateObject(TToolkitWnd* pToolkitWnd, const TObjectType& objType) = 0;
    virtual void onToolkitGrabObject(TToolkitWnd* pToolkitWnd, const TObjectType& objType) = 0;

protected:
    ~TToolkitWndClient() {}
};

#endif
