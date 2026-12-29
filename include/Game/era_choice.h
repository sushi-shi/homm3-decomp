#ifndef HOMM3_ERA_CHOICE_H
#define HOMM3_ERA_CHOICE_H

#include <string>

class TAbstractFile;

namespace Era {
// The names selected in the running session, independent of the launcher.
std::string presentChoice();

// After the header, wide saves store the byte count and rule selection.
// A zero count belongs to a plain game. Older Complete saves omit this field.
bool saveChoice(TAbstractFile* out);
bool loadChoice(TAbstractFile* in, std::string& choice);
}
#endif
