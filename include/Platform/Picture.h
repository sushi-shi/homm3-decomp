#ifndef HOMM3_PLATFORM_PICTURE_H
#define HOMM3_PLATFORM_PICTURE_H

#include <vector>

#include "PlatformTypes.h"
#include "fixed_ints.h"

namespace platform {

// A picture in memory, the top row first.
//
//     pixels    r g b a  r g b a  ...      4 * width * height bytes
struct DecodedPicture {
    i32 width;
    i32 height;
    std::vector<u8> pixels;
};

// Takes the bytes of a JPEG or BMP file. Every pixel comes out opaque. False
// for a damaged file, for one of another kind and for more than 4096 pixels in
// either direction; the picture then stays as it was.
bool PLATFORM_CALL decodePicture(const std::vector<u8>& file, DecodedPicture& picture);

}

#endif
