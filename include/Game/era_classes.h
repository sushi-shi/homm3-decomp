#ifndef HOMM3_ERA_CLASSES_H
#define HOMM3_ERA_CLASSES_H

class hero;
namespace Era {
void classSetup();
const char* className(const hero* who);
bool promotion(hero* who, bool interactive);
int chooseDetails(const char* question, const char* const* options, int count,
                  const char* const* details);
}
#endif
