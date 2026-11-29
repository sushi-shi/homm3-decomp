#include "va.h"

#include <assert.h>
#include <string.h>
#include <string>

#include "textresource.h"

// Original: TTextResource::TTextResource; textresource.cpp:33
DC_ADDRESS(0x163808, 0x50)
TTextResource::TTextResource() : resource(NULL, RESOURCE_TYPE_NONE), Data(NULL)
{
}

VA_COMPGEN(0x005bbb70, 0x21, SCALAR_DELETING_DTOR, TTextResource)

VA(0x005bbba0, 0x227)
DC_ADDRESS(0x163858, 0x14c)
MAC_ADDRESS(0x1b0b70, 0x21c)
TTextResource::TTextResource(const char* name, int size, const char* data)
    : resource(name, RESOURCE_TYPE_TEXT)
{
    Data = new char[size];
    if (!Data)
        return;
    memcpy(Data, data, size);

    int numStrings = 0;
    int bytesLeft = size;
    char* scan = Data;
    while (bytesLeft > 0) {
        if (*scan == '\r')
            ++numStrings;
        ++scan;
        --bytesLeft;
    }
    Text.resize(numStrings, NULL);

    char* next = Data;
    for (TTextVector::iterator it = Text.begin(); it != Text.end(); ++it) {
        char* end;
        if (*next != '"') {
            *it = next;
            while (*next != '\r') {
                ++next;
                assert(next - Data < size);
            }

            end = next;
            while (end > *it && end[-1] == '\t')
                --end;
        } else {
            ++next;
            *it = next;
            while (*next != '\r') {
                ++next;
                assert(next - Data < size);
            }

            end = next;
            while (end > *it && end[-1] == '\t')
                --end;
            --end;
        }
        *end = 0;
        next += 2;

        int length = strlen(*it);
        for (int i = 0; i < length; ++i) {
            if ((*it)[i] == '"') {
                while ((*it)[i + 1] == '"' && length > i) {
                    --length;
                    memcpy((*it) + i + 1, (*it) + i + 2, length - i);
                }
            }
        }
    }
}

VA(0x005bbdd0, 0x4D)
DC_ADDRESS(0x1639a4, 0x46)
MAC_ADDRESS(0x1b0d8c, 0x8c)
TTextResource::~TTextResource()
{
    // Array delete for the character buffer.
    if (Data)
        delete[] Data;
}

VA(0x005bbe20, 0x1B)
MAC_ADDRESS(0x1b0e18, 0xc)
unsigned int TTextResource::getSize() const
{
    return sizeof(*this) + Text.size();
}

// Original: TSpreadsheetResource::TSpreadsheetResource; textresource.cpp:177
DC_ADDRESS(0x1639ec, 0x84)
TSpreadsheetResource::TSpreadsheetResource()
    : resource(NULL, RESOURCE_TYPE_NONE), Data(NULL)
{
}

VA_COMPGEN(0x005bbe40, 0x21, SCALAR_DELETING_DTOR, TSpreadsheetResource)

VA(0x005bbe70, 0x2E6)
DC_ADDRESS(0x163a70, 0x1c0)
MAC_ADDRESS(0x1b0ea8, 0x270)
TSpreadsheetResource::TSpreadsheetResource(const char* name, int size,
                                            const char* data)
    : resource(name, RESOURCE_TYPE_TEXT)
{
    m_dataSize = size;
    Data = new char[size];
    if (!Data)
        return;
    memcpy(Data, data, size);

    int numRows = 0;
    int bytesLeft = size;
    char* scan = Data;
    while (bytesLeft > 0) {
        if (*scan == '\r')
            ++numRows;
        ++scan;
        --bytesLeft;
    }
    Spreadsheet.resize(numRows, NULL);

    char* next = Data;
    for (TArray::iterator rowIt = Spreadsheet.begin();
         rowIt != Spreadsheet.end(); ++rowIt) {
        TStringVector* row = new TStringVector;
        *rowIt = row;

        int numColumns = 0;
        scan = next;
        while (*scan != '\r') {
            if (*scan == '\t')
                ++numColumns;
            ++scan;
        }
        ++numColumns;
        row->resize(numColumns, NULL);

        for (TStringVector::iterator cell = row->begin();
             cell != row->end(); ++cell) {
            if (*next != '"') {
                *cell = next;
                while (*next != '\t' && *next != '\r')
                    ++next;
            } else {
                ++next;
                *cell = next;
                while (*next != '\t' && *next != '\r')
                    ++next;
                next[-1] = 0;
            }
            *next = 0;
            ++next;

            int length = strlen(*cell);
            for (int i = 0; i < length; ++i) {
                if ((*cell)[i] == '"') {
                    while ((*cell)[i + 1] == '"' && length > i) {
                        --length;
                        memcpy((*cell) + i + 1, (*cell) + i + 2,
                               length - i);
                    }
                }
            }
        }
        ++next;
    }
}

VA(0x005bc160, 0x7)
MAC_ADDRESS(0x1b1118, 0xc)
unsigned int TSpreadsheetResource::getSize() const
{
    return sizeof(*this) + m_dataSize;
}

VA(0x005bc170, 0x7F)
DC_ADDRESS(0x163c30, 0xc8)
MAC_ADDRESS(0x1b1124, 0xe4)
TSpreadsheetResource::~TSpreadsheetResource()
{
    for (TStringVector** it = Spreadsheet.begin(); it != Spreadsheet.end();
         ++it) {
        delete *it;
    }
    // Array delete for the character buffer.
    if (Data)
        delete[] Data;
}

// E:\gamedcs\textresource.cpp:298
#if 0  // @carcass -- Dreamcast STLport template tail; retail uses VC6 Dinkumware

// ..\stlport\stl_vector.h:490
VA(0x005bc1f0, 0x33)  // ctor shrink-path call + Dinkumware erase(first,last), dc STLport analog 0x164254
std::vector<char** std::vector<std::vector<char *,std::allocator<char *> > *,std::allocator<std::vector<char *,std::allocator<char *> > *> >::erase(std::vector<char** __first, std::vector<char** __last)
{
    // @stub
}

#endif
