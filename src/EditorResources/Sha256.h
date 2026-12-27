#ifndef HOMM3_EDITORRESOURCES_SHA256_H
#define HOMM3_EDITORRESOURCES_SHA256_H

#include "fixed_ints.h"

#include <string>
#include <vector>

namespace editorresources {

// The SHA-256 of the bytes (FIPS 180-4) in 64 lowercase hexadecimal digits.
std::string sha256(const std::vector<u8>& bytes);

}

#endif
