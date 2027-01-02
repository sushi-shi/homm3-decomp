// An open map or campaign and its importer travel together. Save readers
// only take a TAbstractFile and cannot call these text readers.
#ifndef HOMM3_MAP_INPUT_H
#define HOMM3_MAP_INPUT_H

#include "TextImport/Map.h"
#include "map_io.h"
#include "maptext.h"

textimport::Map mapImporter(const TMapOfText& map);

struct TMapInput {
    TAbstractFile* file;
    textimport::Map text;

    utf8::Text readString() const
    {
        std::string bytes;
        read_bytes32(file, bytes);
        return text.decode(std::move(bytes));
    }

    // The scenario header and objects report a short transfer. The
    // length returned to their callers is the length before import.
    i32 readString(MapText& value) const
    {
        std::string bytes;
        const i32 size = read_bytes32(file, bytes);
        if (size >= 0)
            value = text.decode(std::move(bytes));
        return size;
    }
};

#endif
