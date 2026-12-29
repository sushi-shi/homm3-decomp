#ifndef ERA_ORACLE_H
#define ERA_ORACLE_H

#include <windows.h>

#define HERE "Z:\\work\\out\\"

// Records and commands of the port, in the format of original/oracle.c.
class TAbstractFile;
namespace Oracle {

void record(const char* format, ...);
void fail(const char* format, ...);
// Text as one field of a record.
const char* field(const char* text);

// The function that holds a code address, and the address of a function.
const char* functionAt(unsigned at);
unsigned address(const char* name);

// Writes the state that rules read and write: "name.txt" holds one value a
// line, "name.raw" the save and "name.index" who wrote its parts.
void dump(const char* name);
// Takes the commanders and the experience of stacks from what the original wrote.
void readCommanderFields(TAbstractFile* file);
void carry(const char* name);
void carrySpy(const int* values);
// Writes which bytes of a hero, player and town each name stands for.
void nameFields(const char* path);

}
#endif
