#ifndef HOMM3_TEXT_IMPORT_TABLE_H
#define HOMM3_TEXT_IMPORT_TABLE_H

#include <string>

namespace textimport {

// Only the original English archives need conversion. Other tables use UTF-8.
std::string table(const char* name, std::string bytes, bool original);

}

#endif
