#ifndef HOMM3_ERA_CONVERSION_H
#define HOMM3_ERA_CONVERSION_H
#include <string>

namespace Era {
void convertWorld(bool ask);
bool bottleText(const char* message, std::string& text);
void rememberTraining(int owner);
void repairHeroLists();
void finishTraining(int owner);
void passTraining(int player);
}
#endif
