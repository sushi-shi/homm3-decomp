#ifndef HOMM3_ERA_LANDMARKS_H
#define HOMM3_ERA_LANDMARKS_H

class hero;
class NewmapCell;
class NewfullMap;
struct type_point;

namespace Era {
void readLandmarks(NewfullMap& map);
void configureLandmarks();
void placeLandmarks();
void expireSkills();
int innateSkill(const hero* who, int skill);
bool visitLandmark(hero* who, NewmapCell* cell, const type_point& point, bool human);
bool landmarkHint(char* buffer, const NewmapCell* cell, const char* separator);
}
#endif
