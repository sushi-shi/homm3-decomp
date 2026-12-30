// The obstacle brush uses the generator on one editor layer at a time.
// The editor supplies the tiles, brush mask and existing objects. New
// decorations go back through placeObject on the same layer.
#ifndef HOMM3_EDITOR_RANDOM_OBJECT_PLACER_H
#define HOMM3_EDITOR_RANDOM_OBJECT_PLACER_H

#include "fixed_ints.h"
#include "rmg_request.h"
#include "Point.h"

class TObjectType;
class type_progress_bar;

class t_random_object_map {
public:
    t_random_object_map(i32 width, i32 height) : m_width(width), m_height(height) {}

    i32 get_height() const { return m_height; }
    i32 get_width() const { return m_width; }

    virtual bool getFirstObject(u32* pObjID) = 0;
    virtual bool getNextObject(u32* pObjID) = 0;
    virtual const TObjectType& getObjectType(u32 objID) = 0;
    virtual TTilePoint getObjectLoc(u32 objID) = 0;
    virtual i32 getTerrain(TTilePoint loc) = 0;
    virtual bool isClear(TTilePoint loc) = 0;
    virtual bool isObstacleArea(TTilePoint loc) = 0;
    virtual void placeObject(const TObjectType& objType, TTilePoint loc) = 0;
    virtual void eraseObject(u32 objID) = 0;

    i32 m_width;
    i32 m_height;
};

// With replaceObjects, remove decorations that fit the brush before
// filling it. Objects with a trigger always stay on the map.
void place_random_objects(t_random_object_map& editorMap, bool replaceObjects,
                          type_progress_bar* progress, type_release_version version);

#endif
