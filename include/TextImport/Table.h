#ifndef HOMM3_TEXT_IMPORT_TABLE_H
#define HOMM3_TEXT_IMPORT_TABLE_H

#include "Platform/Utf8.h"

namespace textimport {

// Only the original English archives need conversion. Other tables use UTF-8.
utf8::Text table(utf8::View name, std::string bytes, bool original);

}

#endif
