// The editor's side of a map object: how it draws, hit-tests, colours the
// mini map and opens its properties. TGUIGameObject has TGameObject as a
// virtual base, and the map windows find it by dynamic_cast from the
// layer's TGameObject. The drawing functions take the 16-bit back buffer and
// the rectangle of it that is being painted, which lies inside the buffer
// and limits the drawing.
//
// (x, y) is the last pixel of the object's location cell, its bottom right
// corner; hitTest's x and y count leftward and upward from that pixel.
// drawCell draws the one cell of the sprite that lies cellX columns left
// of and cellY rows above the location cell, with (x, y) the last pixel of
// that cell.
//
// TEditContext is the property-editing interface TMapView implements: one
// pure overload per object class. The editor edits a copy of the map: edit
// takes the map and the object's layer and id and hands them to the
// context with the object.
#ifndef HOMM3_EDITOR_GUIGAMEOBJECT_H
#define HOMM3_EDITOR_GUIGAMEOBJECT_H

#include "fixed_ints.h"
#include "Editor/common.h"
#include <memory>

#include "Editor/GameMap.h"
#include "Editor/GameObject.h"
#include "Editor/MapObjectRef.h"
#include "Editor/T16bppBitmap.h"
#include "Editor/Tile.h"

class TGameMap;
class THeroPlaceholder;
class TNonRandomHero;
class TRandomHero;
class TPrison;
class TTown;
class TEvent;
class TMonster;
class TFlaggableObject;
class TAbandonedMine;
class TGarrison;
class TSign;
class TGameArtifact;
class TSpellScroll;
class TGameResource;
class TBlackBox;
class TScholar;
class TSeersHut;
class THolyGrail;
class TShrine;
class TRandomGenerator;
class TRandomlyAlignedGenerator;
class TRandomlyLeveledGenerator;
class TQuestGuard;
class TWitchHut;

class TGUIGameObject : public virtual TGameObject {
public:
    class TEditContext {
    public:
        virtual bool onEditProperties(TGameObject* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(THeroPlaceholder* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TNonRandomHero* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TRandomHero* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TPrison* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TTown* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TEvent* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TMonster* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TFlaggableObject* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TAbandonedMine* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TGarrison* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TSign* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TGameArtifact* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TSpellScroll* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TGameResource* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TBlackBox* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TScholar* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TSeersHut* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(THolyGrail* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TShrine* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TRandomGenerator* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TRandomlyAlignedGenerator* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TRandomlyLeveledGenerator* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TQuestGuard* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
        virtual bool onEditProperties(TWitchHut* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) = 0;
    };

    TGUIGameObject(const TObjectType& objType);
    // A copy gets its own random animation phase.
    TGUIGameObject(const TGUIGameObject& other);

    virtual bool edit(TEditContext* pEditContext, TGameMap* pMap, bool bSecondLayer, u32 objID);
    virtual void draw(u32 frameNum, const TPixelExtent& clip, T16bppBitmap* pDestBmp, i32 x, i32 y,
                      TZoom zoom) const;
    virtual void drawShadow(u32 frameNum, const TPixelExtent& clip, T16bppBitmap* pDestBmp, i32 x, i32 y,
                            TZoom zoom) const;
    virtual void drawCell(u32 frameNum, u32 cellX, u32 cellY, const TPixelExtent& clip,
                          T16bppBitmap* pDestBmp, i32 x, i32 y, TZoom zoom) const;
    virtual void drawCellShadow(u32 frameNum, u32 cellX, u32 cellY, const TPixelExtent& clip,
                                T16bppBitmap* pDestBmp, i32 x, i32 y, TZoom zoom) const;
    virtual bool hitTest(u32 frameNum, i32 x, i32 y, TZoom zoom) const;
    virtual TColor miniMapColor(TTerrainType terrainType) const;
    virtual bool isAnimated() const;
    virtual bool isOwnable() const;

    u32 getAnimOffset() const { return _m_animOffset; }

private:
    // Added to the frame number, so that objects of one type do not all
    // animate in step.
    ubyte _m_animOffset;
};

// The two pictures of the check mark that customized objects carry. The
// original keeps them in its program, as IDB_CHECK_MARK and, for the
// smallest zoom, IDB_CHECK_MARK_SMALL. They are set before anything is drawn.
void setCheckMarks(const T16bppBitmap& checkMark, const T16bppBitmap& smallCheckMark);

// The map's object factory: each create function makes the matching GUI
// object, new or read from a map file of the given version. The document's
// own factory derives from it.
class TGUIGameObjectFactory : public TGameMap::TObjectFactory {
public:
    virtual std::auto_ptr<TGenericObject> createGenericObject(const TObjectType& objType) const;
    virtual std::auto_ptr<TGenericObject> createGenericObject(const TObjectType& objType, TRawIStream* pIStream,
                                                              i32 version) const;
    virtual std::auto_ptr<THeroPlaceholder> createHeroPlaceholder(const TObjectType& objType, TPlayer owner) const;
    virtual std::auto_ptr<THeroPlaceholder> createHeroPlaceholder(const TObjectType& objType, TRawIStream* pIStream,
                                                                  i32 version) const;
    virtual std::auto_ptr<TNonRandomHero> createNonRandomHero(const TObjectType& objType, TPlayer owner,
                                                              THeroID heroID) const;
    virtual std::auto_ptr<TNonRandomHero> createNonRandomHero(const TObjectType& objType, TRawIStream* pIStream,
                                                              i32 version) const;
    virtual std::auto_ptr<TRandomHero> createRandomHero(const TObjectType& objType, TPlayer owner) const;
    virtual std::auto_ptr<TRandomHero> createRandomHero(const TObjectType& objType, TRawIStream* pIStream,
                                                        i32 version) const;
    virtual std::auto_ptr<TPrison> createPrison(const TObjectType& objType, THeroID heroID) const;
    virtual std::auto_ptr<TPrison> createPrison(const TObjectType& objType, TRawIStream* pIStream,
                                                i32 version) const;
    virtual std::auto_ptr<TTown> createTown(const TObjectType& objType, TPlayer owner) const;
    virtual std::auto_ptr<TTown> createTown(const TObjectType& objType, TRawIStream* pIStream, i32 version) const;
    virtual std::auto_ptr<TEvent> createEvent(const TObjectType& objType) const;
    virtual std::auto_ptr<TEvent> createEvent(const TObjectType& objType, TRawIStream* pIStream, i32 version) const;
    virtual std::auto_ptr<TMonster> createMonster(const TObjectType& objType) const;
    virtual std::auto_ptr<TMonster> createMonster(const TObjectType& objType, TRawIStream* pIStream,
                                                  i32 version) const;
    virtual std::auto_ptr<TSign> createSign(const TObjectType& objType) const;
    virtual std::auto_ptr<TSign> createSign(const TObjectType& objType, TRawIStream* pIStream, i32 version) const;
    virtual std::auto_ptr<TFlaggableObject> createFlaggable(const TObjectType& objType, TPlayer owner) const;
    virtual std::auto_ptr<TFlaggableObject> createFlaggable(const TObjectType& objType, TRawIStream* pIStream,
                                                            i32 version) const;
    virtual std::auto_ptr<TMine> createMine(const TObjectType& objType, TPlayer owner) const;
    virtual std::auto_ptr<TMine> createMine(const TObjectType& objType, TRawIStream* pIStream, i32 version) const;
    virtual std::auto_ptr<TAbandonedMine> createAbandonedMine(const TObjectType& objType) const;
    virtual std::auto_ptr<TAbandonedMine> createAbandonedMine(const TObjectType& objType, TRawIStream* pIStream,
                                                              i32 version) const;
    virtual std::auto_ptr<TGarrison> createGarrison(const TObjectType& objType, TPlayer owner) const;
    virtual std::auto_ptr<TGarrison> createGarrison(const TObjectType& objType, TRawIStream* pIStream,
                                                    i32 version) const;
    virtual std::auto_ptr<TGameArtifact> createArtifact(const TObjectType& objType) const;
    virtual std::auto_ptr<TGameArtifact> createArtifact(const TObjectType& objType, TRawIStream* pIStream,
                                                        i32 version) const;
    virtual std::auto_ptr<TSpellScroll> createSpellScroll(const TObjectType& objType) const;
    virtual std::auto_ptr<TSpellScroll> createSpellScroll(const TObjectType& objType, TRawIStream* pIStream,
                                                          i32 version) const;
    virtual std::auto_ptr<TGameResource> createResource(const TObjectType& objType) const;
    virtual std::auto_ptr<TGameResource> createResource(const TObjectType& objType, TRawIStream* pIStream,
                                                        i32 version) const;
    virtual std::auto_ptr<TBlackBox> createBlackBox(const TObjectType& objType) const;
    virtual std::auto_ptr<TBlackBox> createBlackBox(const TObjectType& objType, TRawIStream* pIStream,
                                                    i32 version) const;
    virtual std::auto_ptr<TScholar> createScholar(const TObjectType& objType) const;
    virtual std::auto_ptr<TScholar> createScholar(const TObjectType& objType, TRawIStream* pIStream,
                                                  i32 version) const;
    virtual std::auto_ptr<TSeersHut> createSeersHut(const TObjectType& objType) const;
    virtual std::auto_ptr<TSeersHut> createSeersHut(const TObjectType& objType, TRawIStream* pIStream,
                                                    i32 version) const;
    virtual std::auto_ptr<THolyGrail> createHolyGrail(const TObjectType& objType) const;
    virtual std::auto_ptr<THolyGrail> createHolyGrail(const TObjectType& objType, TRawIStream* pIStream,
                                                      i32 version) const;
    virtual std::auto_ptr<TShrine> createShrine(const TObjectType& objType) const;
    virtual std::auto_ptr<TShrine> createShrine(const TObjectType& objType, TRawIStream* pIStream,
                                                i32 version) const;
    virtual std::auto_ptr<TGenerator> createGenerator(const TObjectType& objType, TPlayer owner) const;
    virtual std::auto_ptr<TGenerator> createGenerator(const TObjectType& objType, TRawIStream* pIStream,
                                                      i32 version) const;
    virtual std::auto_ptr<TRandomlyAlignedGenerator> createRandomlyAlignedGenerator(const TObjectType& objType,
                                                                                    TPlayer owner) const;
    virtual std::auto_ptr<TRandomlyAlignedGenerator> createRandomlyAlignedGenerator(const TObjectType& objType,
        TRawIStream* pIStream, i32 version) const;
    virtual std::auto_ptr<TRandomlyLeveledGenerator> createRandomlyLeveledGenerator(const TObjectType& objType,
                                                                                    TPlayer owner) const;
    virtual std::auto_ptr<TRandomlyLeveledGenerator> createRandomlyLeveledGenerator(const TObjectType& objType,
        TRawIStream* pIStream, i32 version) const;
    virtual std::auto_ptr<TRandomGenerator> createRandomGenerator(const TObjectType& objType, TPlayer owner) const;
    virtual std::auto_ptr<TRandomGenerator> createRandomGenerator(const TObjectType& objType, TRawIStream* pIStream,
                                                                  i32 version) const;
    virtual std::auto_ptr<TQuestGuard> createQuestGuard(const TObjectType& objType) const;
    virtual std::auto_ptr<TQuestGuard> createQuestGuard(const TObjectType& objType, TRawIStream* pIStream,
                                                        i32 version) const;
    virtual std::auto_ptr<TWitchHut> createWitchHut(const TObjectType& objType) const;
    virtual std::auto_ptr<TWitchHut> createWitchHut(const TObjectType& objType, TRawIStream* pIStream,
                                                    i32 version) const;
};

#endif
