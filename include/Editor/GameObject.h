// The base of every object on the map. A game object refers to its
// interned TObjectType: the class keeps one map entry per distinct type
// with a reference count, and each object holds an iterator to its entry.
// The props dialogs' captions call getTypeName.
//
// Evidence: Loki h3maped object 13. The vtable order is Loki's
// (__vt_11TGameObject): destructor, importText, clone, write, getTypeName,
// isCustomized, hasText, exportText; the captions call slot 4. The
// iterator follows the vtable pointer: constructObjectHeightMap (h3maped
// 0x41e84b) reaches the TObjectType at the entry's node + 0xc through +4.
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

// The map editor can read object records from intermediate map formats.
// Each value is the first file version with the indicated field or layout.
// Writers select the layout by game edition (EGameVersion).
enum EObjectFormatVersion {
    MAP_FORMAT_GRAIL_RADIUS = 3,
    MAP_FORMAT_GARRISON_DATA = 4,
    MAP_FORMAT_TREASURE_DATA = 5,
    MAP_FORMAT_SHARED_EVENT_REWARDS = 6,
    MAP_FORMAT_OPTIONAL_TOWN_DATA = 7,
    MAP_FORMAT_SHIPYARD_OWNER = 10,
    MAP_FORMAT_SHRINE_SPELL = 11,
    MAP_FORMAT_ABANDONED_MINE_RESOURCES = 12,
    MAP_FORMAT_OBJECT_LINKS = 15,
    MAP_FORMAT_OBLIGATORY_TOWN_SPELLS = 15,
    MAP_FORMAT_SEER_QUEST_TYPES = 15,
    MAP_FORMAT_CONFLUX_PORTRAITS = 16,
    MAP_FORMAT_HERO_PROFILE = 18,
    MAP_FORMAT_QUEST_MESSAGES = 19,
    MAP_FORMAT_GARRISON_REMOVAL_FLAG = 20,
    MAP_FORMAT_WITCH_HUT_SKILLS = 20,
    MAP_FORMAT_HERO_SPELLS_AND_SKILLS = 22,
    MAP_FORMAT_HERO_EXPERIENCE_FLAG = 23,
    MAP_FORMAT_FIFTH_MISC_SLOT = 27
};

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
    //
    // Evidence: The map's importText and exportText hand over _m_version; the
    // empty bodies share one `ret 8`, 0x4026bc.
    virtual void importText(std::istream* pIStream, EGameVersion version) {}
    // Evidence: The clone comes back in an auto_ptr (h3maped 0x42a75a calls
    // slot 2 with a result slot and no allocator); Loki passes one.
    virtual std::auto_ptr<TGameObject> clone() const = 0;
    // The map format version follows the stream.
    //
    // Evidence: h3maped 0x41f217 passes 2.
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
    const TTerrainMask& getTerrainMask() const { return _m_objectTypeIter->first.getTerrainMask(); }
    TAdventureObjectType getType() const
    {
        return TAdventureObjectType(_m_objectTypeIter->first.getType());
    }
    int getExtra() const { return _m_objectTypeIter->first.getExtra(); }
    bool getBUnderlay() const { return _m_objectTypeIter->first.getBUnderlay() != 0; }
    unsigned int getWidth() const { return _m_objectTypeIter->first.getWidth(); }
    unsigned int getHeight() const { return _m_objectTypeIter->first.getHeight(); }
    // Evidence: Loki TGameObject::getImageName, getImageNum,
    // getRecommendedTerrainMask and getSlotCategory (0x8158128..0x8158360)
    // forward to the object type as the getters above do. Nothing calls them in
    // Loki or here, so the editor has no body.
    const std::string& getImageName() const { return _m_objectTypeIter->first.getImageName(); }
    unsigned int getImageNum() const { return _m_objectTypeIter->first.getImageNum(); }
    const TTerrainMask& getRecommendedTerrainMask() const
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

#endif  /* HOMM3_EDITOR_GAMEOBJECT_H */
