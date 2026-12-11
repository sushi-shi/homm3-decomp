#include "va.h"

#include <assert.h>
#include <string.h>
#include <string>

#include "textresource.h"

// Dead in retail (never called; SoD 3.1 /Od 0x6cb170, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// Unreferenced in SoD 3.1 (/Od 0x6cb170) and linked out of Complete; the
// vector takes a zero count there.
DC_ADDRESS(0x163808, 0x50)
OD_ADDRESS(0x6cb170, 0x7e)
DC_LOC(33, 2)
TTextResource::TTextResource() : resource(NULL, RType_null), Text(0), Data(NULL)
{
}

VA_COMPGEN(0x005bbb70, 0x21, SCALAR_DELETING_DTOR, TTextResource)

VA(0x005bbba0, 0x227)
DC_ADDRESS(0x163858, 0x14c)
MAC_ADDRESS(0x1b0b70, 0x21c)
DC_LOC(38, 98)
TTextResource::TTextResource(const char* name, int size, const char* data)
    : resource(name, RType_text)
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
DC_LOC(143, 4)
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

// Dead in retail (never called; SoD 3.1 /Od 0x6cb670, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// Unreferenced in SoD 3.1 (/Od 0x6cb670) and linked out of Complete; the
// vector takes a zero count and the size is cleared in the body.
DC_ADDRESS(0x1639ec, 0x84)
OD_ADDRESS(0x6cb670, 0x88)
DC_LOC(177, 2)
TSpreadsheetResource::TSpreadsheetResource()
    : resource(NULL, RType_null), Spreadsheet(0), Data(NULL)
{
    m_dataSize = 0;
}

VA_COMPGEN(0x005bbe40, 0x21, SCALAR_DELETING_DTOR, TSpreadsheetResource)

VA(0x005bbe70, 0x2E6)
DC_ADDRESS(0x163a70, 0x1c0)
MAC_ADDRESS(0x1b0ea8, 0x270)
DC_LOC(182, 106)
TSpreadsheetResource::TSpreadsheetResource(const char* name, int size,
                                            const char* data)
    : resource(name, RType_text)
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
    for (TArray::iterator row_it = Spreadsheet.begin();
         row_it != Spreadsheet.end(); ++row_it) {
        TStringVector* row = new TStringVector;
        *row_it = row;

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
DC_LOC(292, 7)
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

// The spreadsheet constructor shrinks its vector of TStringVector* rows
// through Dinkumware erase(first, last). DC uses the STLport analogue.
VA_COMPGEN(0x005bc1f0, 0x33, VECTOR_ERASE, char_ptr_vector_ptr)
