// The obstacle brush uses the generator on one editor layer at a time.
// The editor supplies the tiles, brush mask and existing objects. New
// decorations go back through placeObject on the same layer.
#ifndef HOMM3_EDITOR_RANDOM_OBJECT_PLACER_H
#define HOMM3_EDITOR_RANDOM_OBJECT_PLACER_H

#include "rmg_request.h"
#include "Point.h"

class TObjectType;
class type_progress_bar;

class t_random_object_map {
public:
    t_random_object_map(int width, int height) : m_width(width), m_height(height) {}

    int get_height() const { return m_height; }
    int get_width() const { return m_width; }

    virtual bool getFirstObject(unsigned int* pObjID) = 0;
    virtual bool getNextObject(unsigned int* pObjID) = 0;
    virtual const TObjectType& getObjectType(unsigned int objID) = 0;
    virtual TTilePoint getObjectLoc(unsigned int objID) = 0;
    virtual int getTerrain(TTilePoint loc) = 0;
    virtual bool isClear(TTilePoint loc) = 0;
    virtual bool isObstacleArea(TTilePoint loc) = 0;
    virtual void placeObject(const TObjectType& objType, TTilePoint loc) = 0;
    virtual void eraseObject(unsigned int objID) = 0;

    int m_width;
    int m_height;
};

// With replaceObjects, remove decorations that fit the brush before
// filling it. Objects with a trigger always stay on the map.
void place_random_objects(t_random_object_map& editorMap, bool replaceObjects,
                          type_progress_bar* progress, type_release_version version);

#endif
