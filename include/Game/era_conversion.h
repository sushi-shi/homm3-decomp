#ifndef HOMM3_ERA_CONVERSION_H
#define HOMM3_ERA_CONVERSION_H

class NewmapCell;
struct type_point;
namespace Era {
void expansionBanks();
void convertWorld(bool ask);
bool conversionFits(NewmapCell* old,const type_point& point,int kind,int site);
void rememberTraining(int owner);
void finishTraining(int owner);
}
#endif
