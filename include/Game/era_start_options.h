#ifndef HOMM3_ERA_START_OPTIONS_H
#define HOMM3_ERA_START_OPTIONS_H

namespace Era {
// The questions of the scripts at the start of a map. The answers last for the
// map, and the next window begins with them.
int askGarrisons();
bool enterRates(const char* prompt, const char* title, int* values, int count, int maximum);
void chooseTrainingRates();
void greetings();
void chooseRuleSettings();
void loadRuleSettings();
}
#endif
