// A page has its files in memory.
#include "Platform/ReadAhead.h"

namespace platform {

bool startReadAhead(const std::vector<FoundFile>&, FileWork* (*)()) { return false; }
void readAhead(i32) {}
bool isReadAhead(i32) { return false; }
FileWork* takeRead(i32) { return nullptr; }
void endReadAhead() {}

}
