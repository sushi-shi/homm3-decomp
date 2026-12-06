// GameObject.h - the base of every object on the map. A game object refers to
// its interned TObjectType: the class keeps one map entry per distinct type
// with a reference count, and each object holds an iterator to its entry.
#ifndef HOMM3_EDITOR_GAMEOBJECT_H
#define HOMM3_EDITOR_GAMEOBJECT_H

#include <exception>
#include <iosfwd>
#include <map>
#include <memory>
#include <string>

#include "gameversion.h"
#include "objecttype.h"
#include "Point.h"

class TRawIStream;
class TRawOStream;

class TGameObject {
public:
    // importText's failure (the map's importText catches it).
    class TImportTextFailure : public std::exception {
    };

    TGameObject(const TGameObject& other);
    TGameObject(const TObjectType& objType);
    virtual ~TGameObject() = 0;
    TGameObject& operator=(const TGameObject& other);

    // The text import and export pass the map's edition.
    virtual void importText(std::istream* pIStream, EGameVersion version) {}
    // Windows returns the clone in an auto_ptr.
    virtual std::auto_ptr<TGameObject> clone() const = 0;
    // The map format version follows the stream.
    virtual void write(TRawOStream* pOStream, int version) const = 0;
    virtual std::string getTypeName() const;
    virtual bool isCustomized() const { return false; }
    virtual bool hasText() const { return false; }
    virtual void exportText(std::ostream* pOStream, EGameVersion version) const {}

    const TObjectType& getObjectType() const { return _m_objectTypeIter->first; }
    bool getBCellPlaced(unsigned int x, unsigned int y) const
    {
        return _m_objectTypeIter->first.getBCellPlaced(x, y);
    }
    bool getBCellPassable(unsigned int x, unsigned int y) const
    {
        return _m_objectTypeIter->first.getBCellPassable(x, y);
    }
    bool getBCellShadow(unsigned int x, unsigned int y) const
    {
        return _m_objectTypeIter->first.getBCellShadow(x, y);
    }
    bool getBCellTrigger(unsigned int x, unsigned int y) const
    {
        return _m_objectTypeIter->first.getBCellTrigger(x, y);
    }
    bool hasTrigger() const { return _m_objectTypeIter->first.hasTrigger() != 0; }
    const TTilePoint& getTriggerLoc() const { return _m_objectTypeIter->first.getTriggerLoc(); }
    const std::bitset<kNumTerrainTypes>& getTerrainMask() const { return _m_objectTypeIter->first._m_terrainMask; }
    TAdventureObjectType getType() const { return _m_objectTypeIter->first.getType(); }
    int getExtra() const { return _m_objectTypeIter->first.getExtra(); }
    bool getBUnderlay() const { return _m_objectTypeIter->first.getBUnderlay() != 0; }
    unsigned int getWidth() const { return _m_objectTypeIter->first.getWidth(); }
    unsigned int getHeight() const { return _m_objectTypeIter->first.getHeight(); }
    const std::string& getImageName() const { return _m_objectTypeIter->first.getImageName(); }
    unsigned int getImageNum() const { return _m_objectTypeIter->first.getImageNum(); }
    const std::bitset<kNumTerrainTypes>& getRecommendedTerrainMask() const
    {
        return _m_objectTypeIter->first.getRecommendedTerrainMask();
    }
    TSlotCategory getSlotCategory() const { return _m_objectTypeIter->first.getSlotCategory(); }

private:
    typedef std::map<TObjectType, unsigned int, std::less<TObjectType> > _TObjectTypeMap;

    // One entry per distinct object type, counting the objects that use it.
    static _TObjectTypeMap _s_objectTypeMap;

    _TObjectTypeMap::iterator _m_objectTypeIter;
};

#endif
