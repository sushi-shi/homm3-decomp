// The map document, the map's client. It owns the map and its undo queue,
// runs the terrain, river, road and erase operations through its nested
// adapters, opens and saves .h3m files (MapFile.h), imports and exports the
// text form, generates random maps, and autosaves. It has no window: the
// program asks the questions and shows the errors, which are exceptions
// with a text (MapFile.h).
//
// The view is notified with the address of a TNotification. Each map in the
// undo queue keeps the revision number it had; the view follows the
// revisions to keep its own per-map state.
//
// It holds the view, the file's path, the map, the current revision and the
// last one handed out, the undo queue with its current and saved indices,
// the new-map parameters, the operation adapters, the autosave path and
// whether the file is this document's, and the time of the last save.
#ifndef HOMM3_EDITOR_MAPDOC_H
#define HOMM3_EDITOR_MAPDOC_H

#include <deque>
#include <memory>
#include "Platform/Utf8.h"
#include <utility>

#include "fixed_ints.h"
#include "gameversion.h"
#include "rmg_request.h"
#include "Editor/GameMap.h"

class TGameMapMask;
class TGameObject;
class type_progress_bar;

class TMapDoc : private TGameMap::TClient {
public:
    // The random map generator's settings (six words, copied into the
    // generator's request).
    struct TRandomMapParams {
        i32 m_humanPlayerCount;
        i32 m_humanTeamCount;
        i32 m_computerPlayerCount;
        i32 m_computerTeamCount;
        type_map_water m_waterContent;
        i32 m_monsterStrength;
    };

    // The next new map's version, size and levels, and the random map
    // settings when the map is to be generated.
    struct TNewMapParams {
        TNewMapParams() {}
        TNewMapParams(EGameVersion version, TGameMap::TSize size, bool bTwoLayer,
                      std::auto_ptr<TRandomMapParams> pRandomMapParams)
            : m_version(version),
              m_size(size),
              m_bTwoLayer(bTwoLayer),
              m_pRandomMapParams(pRandomMapParams)
        {
        }
        TNewMapParams(const TNewMapParams& other);
        TNewMapParams& operator=(const TNewMapParams& other);

        EGameVersion m_version;
        TGameMap::TSize m_size;
        bool m_bTwoLayer;
        std::auto_ptr<TRandomMapParams> m_pRandomMapParams;
    };

    // The cells that changed, a rectangle of tiles, and their level.
    struct TUpdateParams {
        TUpdateParams(const TTileExtent& rect, bool bSecondLayer) : m_rect(rect), m_bSecondLayer(bSecondLayer) {}

        TTileExtent m_rect;
        bool m_bSecondLayer;
    };

    struct TObjectRemovedParams {
        bool m_bSecondLayer;
        TMapLayerObjectID m_objID;
    };

    // What the view hears from the document:
    //
    //   eUpdate         m_pUpdateParams: cells of one level changed
    //   eClear          the map is about to be deleted
    //   eObjectRemoved  m_pObjectRemovedParams: an object was removed
    //   eBackup         m_revision: the map's new revision after a backup
    //   eDiscardBackup  m_revision: a map dropped from the undo queue
    //   eUndo, eRedo    m_revision: the revision of the map now current
    struct TNotification {
        enum TType {
            eUpdate,
            eClear,
            eObjectRemoved,
            eBackup,
            eDiscardBackup,
            eUndo,
            eRedo
        };

        TType m_type;
        union {
            const TUpdateParams* m_pUpdateParams;
            const TObjectRemovedParams* m_pObjectRemovedParams;
            u32 m_revision;
        };
    };

    // The map window. A null notification means that anything may have
    // changed.
    class TView {
    public:
        virtual void OnUpdate(const TNotification* pNotification) = 0;
    };

    static const TNewMapParams s_kDefaultNewMapParams;

    // The program's idle loop calls autosaveAll. A map that cannot be saved
    // throws; the next attempt is one interval later.
    static void autosaveAll();
    static void setAutosaveInterval(u32 interval);
    static void setSpecialTileFrequency(u32 newFrequency);
    static u32 getSpecialTileFrequency() { return _s_specialTileFrequency; }

    explicit TMapDoc(const utf8::Text& autosavePathName);
    virtual ~TMapDoc();

    // The document has one view at most; null for none.
    void setView(TView* pView) { _m_pView = pView; }

    // Only one document at a time, in any editor on the computer, may own
    // the autosave file. The program says when this one does; the original
    // takes a named mutex for it.
    void setOwnsAutosave(bool bOwnsAutosave) { _m_bOwnsAutosave = bOwnsAutosave; }
    // Whether to ask, before the first new map, if the map that an editor
    // left behind in the autosave file is to be recovered.
    bool offerAutosave();
    void recoverAutosave();
    // Nothing needs to be recovered any more. Another document's file stays.
    void deleteAutosave();
    const utf8::Text& getAutosavePathName() const { return _m_autosavePathName; }

    bool IsModified() const { return _m_bModified; }
    void SetModifiedFlag(bool bModified) { _m_bModified = bModified; }
    // The file the map was opened from or saved to, empty for a new map.
    const utf8::Text& getPathName() const { return _m_pathName; }

    // A new map as setNewMapParams describes it. Only a random map moves the
    // progress bar. False when no random map could be made; the map is an
    // empty one then.
    bool OnNewDocument(type_progress_bar* pProgressBar);
    // Both throw a failure of MapFile.h. A file that is no map leaves the
    // document without one; the editor makes a new map then.
    void OnOpenDocument(const utf8::Text& pathName);
    void OnSaveDocument(const utf8::Text& pathName);
    void DeleteContents();
    // The map's text form. The import throws TGameMap::TImportTextFailure
    // when the text does not belong to the map, which stays as it was.
    void exportText(const utf8::Text& pathName) const;
    void importText(const utf8::Text& pathName);
    void OnToolsRepaintMap();
    // Fill the area that the obstacle tool has painted.
    void placeObstacles(const TGameMapMask& mask);

    void undo();
    void redo();
    void backupMap();

    TMapLayerObjectID placeObject(bool bSecondLayer, std::auto_ptr<TGameObject> pObj, const TTilePoint& loc);
    void removeObject(bool bSecondLayer, u32 objID);
    void floatObject(bool bSecondLayer, u32 objID);
    void unfloatObject(bool bSecondLayer, u32 x, u32 y);
    void onObjectPropertiesChanged(bool bSecondLayer, u32 objID);

    void startTerrainPlacementOp(bool bSecondLayer, TTerrainType terrainType);
    void endTerrainPlacementOp();
    void terrainFill(u32 left, u32 top, u32 width, u32 height);
    void startRiverPlacementOp(bool bSecondLayer, TRiverType riverType, u32 x, u32 y);
    void endRiverPlacementOp();
    void placeRiver(u32 x, u32 y);
    void startRoadPlacementOp(bool bSecondLayer, TRoadType roadType, u32 x, u32 y);
    void endRoadPlacementOp();
    void placeRoad(u32 x, u32 y);
    void startEraseOp(bool bSecondLayer);
    void endEraseOp();
    void erase(u32 left, u32 top, u32 width, u32 height);
    void startRiverEraseOp(bool bSecondLayer);
    void endRiverEraseOp();
    void eraseRiver(u32 x, u32 y);
    void startRoadEraseOp(bool bSecondLayer);
    void endRoadEraseOp();
    void eraseRoad(u32 x, u32 y);

    void setNewMapParams(const TNewMapParams& params) { _m_newMapParams = params; }
    bool isNewMapRandom() const { return _m_newMapParams.m_pRandomMapParams.get() != NULL; }
    TGameMap* getPMap() { return _m_pMap; }
    u32 getRevision() const { return _m_revision; }
    bool canUndo() const { return _m_currentIndex > 0; }
    bool canRedo() const { return _m_currentIndex < _m_undoQueue.size(); }

private:
    class _TTerrainPlacementOp;
    class _TRiverPlacementOp;
    class _TRiverEraseOp;
    class _TRoadPlacementOp;
    class _TRoadEraseOp;
    friend class _TTerrainPlacementOp;
    friend class _TRiverPlacementOp;
    friend class _TRiverEraseOp;
    friend class _TRoadPlacementOp;
    friend class _TRoadEraseOp;

    typedef std::pair<u32, TGameMap> _TUndoEntry;

    // The undo queue holds at most 32 maps; the saved index takes this
    // value when the saved map is in none of them.
    enum { s_kMaxUndoQueueSize = 32 };

    static u32 _s_autosaveInterval;
    static u32 _s_specialTileFrequency;

    virtual void onMapObjectRemoved(bool bSecondLayer, TMapLayerObjectID objID);

    bool _generateRandomMap(type_progress_bar* pProgressBar);
    void onTerrainTypeChanged(bool bSecondLayer, u32 x, u32 y, TTerrainType oldType);
    // The operations' updates reach the view unless the map is being
    // created.
    void onTerrainUpdated(bool bSecondLayer, u32 left, u32 top, u32 width,
                           u32 height)
    {
        if (!_m_bCreatingMap)
            _sendUpdate(bSecondLayer, left, top, width, height);
    }
    void onRiversUpdated(bool bSecondLayer, u32 left, u32 top, u32 width,
                          u32 height)
    {
        if (!_m_bCreatingMap)
            _sendUpdate(bSecondLayer, left, top, width, height);
    }
    void onRoadsUpdated(bool bSecondLayer, u32 left, u32 top, u32 width,
                         u32 height)
    {
        if (!_m_bCreatingMap)
            _sendUpdate(bSecondLayer, left, top, width, height);
    }
    void _sendUpdate(bool bSecondLayer, u32 left, u32 top, u32 width,
                     u32 height);
    void _updateView(const TNotification* pNotification)
    {
        if (_m_pView != NULL)
            _m_pView->OnUpdate(pNotification);
    }
    void _autosave();

    TView* _m_pView;
    utf8::Text _m_pathName;
    bool _m_bModified;
    TGameMap* _m_pMap;
    u32 _m_revision;
    u32 _m_lastRevision;
    std::deque<_TUndoEntry> _m_undoQueue;
    u32 _m_currentIndex;
    u32 _m_savedIndex;
    TNewMapParams _m_newMapParams;
    bool _m_bOfferAutosave;
    bool _m_bCreatingMap;
    _TTerrainPlacementOp* _m_pTerrainPlacementOp;
    _TRiverPlacementOp* _m_pRiverPlacementOp;
    _TRiverEraseOp* _m_pRiverEraseOp;
    _TRoadPlacementOp* _m_pRoadPlacementOp;
    _TRoadEraseOp* _m_pRoadEraseOp;
    bool _m_bEraseUnderground;
    bool _m_bOwnsAutosave;
    utf8::Text _m_autosavePathName;
    u32 _m_lastSaveTime;
};

#endif
