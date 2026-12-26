#include "va.h"

#include <assert.h>
#include <string.h>
#include <string>

#include "textresource.h"

// Dead in retail (never called; SoD 3.1 /Od 0x6cb170, unconfirmed in Complete):
// Construct an empty text resource outside the cache.
DC_ADDRESS(0x163808, 0x50)
OD_ADDRESS(0x6cb170, 0x7e)
DC_LOC(33, 2)
TTextResource::TTextResource() : resource(NULL, RType_null), Text(0), Data(NULL)
{
}

VA_COMPGEN(0x005bbb70, 0x21, SCALAR_DELETING_DTOR, TTextResource)

// Each carriage return ends one string. Skip the following line feed,
// but keep line feeds inside the string. Remove trailing tabs and the
// outer quotes, then collapse each run of double quotes to one.
//
//     File     "A""B" TAB CR LF  C CR LF
//     Text[0]   A"B
//     Text[1]                    C
//
// Evidence: Loki TextResource.cpp lines 87 and 107 give both assertions.
VA(0x005bbba0, 0x227)
DC_ADDRESS(0x163858, 0x14c)
MAC_ADDRESS(0x1b0b70, 0x21c)
OD_ADDRESS(0x6cb260, 0x28e)
DC_LOC(38, 98)
TTextResource::TTextResource(const char* name, int size, const char* data)
    : resource(name, RType_text)
{
    char* dd;
    int numStrings;
    int i;

    Data = new char[size];
    if (!Data)
        return;
    memcpy(Data, data, size);

    numStrings = 0;
    dd = Data;
    for (i = 0; i < size; i++) {
        if (*dd == '\r')
            ++numStrings;
        ++dd;
    }
    Text.resize(numStrings, NULL);

    dd = Data;
    for (TTextVector::iterator it = Text.begin(); it != Text.end(); ++it) {
        char* end;
        if (*dd != '"') {
            *it = dd;
            while (*dd != '\r') {
                ++dd;
                assert(dd - Data < size);
            }

            end = dd;
            while (end > *it && end[-1] == '\t')
                --end;
        } else {
            ++dd;
            *it = dd;
            while (*dd != '\r') {
                ++dd;
                assert(dd - Data < size);
            }

            end = dd;
            while (end > *it && end[-1] == '\t')
                --end;
            --end;
        }
        *end = 0;
        dd += 2;

        int length = strlen(*it);
        for (int i = 0; i < length; ++i) {
            if ((*it)[i] == '"') {
                while ((*it)[i + 1] == '"' && length > i) {
                    --length;
                    // Retail bug: These ranges can overlap.
                    memcpy((*it) + i + 1, (*it) + i + 2, length - i);
                }
            }
        }
    }
}

VA(0x005bbdd0, 0x4D)
DC_ADDRESS(0x1639a4, 0x46)
MAC_ADDRESS(0x1b0d8c, 0x8c)
OD_ADDRESS(0x6cb5a0, 0x7a)
DC_LOC(143, 4)
TTextResource::~TTextResource()
{
    if (Data)
        delete[] Data;
}

// Retail bug: Each string contributes just one byte to the estimate,
// regardless of its length. The pointer storage also goes uncounted.
// Nothing in the game asks for the estimate.
VA(0x005bbe20, 0x1B)
MAC_ADDRESS(0x1b0e18, 0xc)
OD_ADDRESS(0x6cb640, 0x21)
int TTextResource::get_memory_usage() const
{
    return sizeof(*this) + Text.size();
}

// Dead in retail (never called; SoD 3.1 /Od 0x6cb670, unconfirmed in Complete):
// Construct an empty spreadsheet outside the cache.
DC_ADDRESS(0x1639ec, 0x84)
OD_ADDRESS(0x6cb670, 0x88)
DC_LOC(177, 2)
TSpreadsheetResource::TSpreadsheetResource()
    : resource(NULL, RType_null), Spreadsheet(0), Data(NULL)
{
    m_dataSize = 0;
}

VA_COMPGEN(0x005bbe40, 0x21, SCALAR_DELETING_DTOR, TSpreadsheetResource)

// Each row owns a vector of pointers into Data. Tabs separate cells
// even inside quotes. Consecutive and trailing tabs produce empty cells.
//
//     File       A TAB TAB B TAB CR LF
//     Row        A  |   |  B  |  ""
//     Column     0    1    2     3
VA(0x005bbe70, 0x2E6)
DC_ADDRESS(0x163a70, 0x1c0)
MAC_ADDRESS(0x1b0ea8, 0x270)
OD_ADDRESS(0x6cb770, 0x335)
DC_LOC(182, 106)
TSpreadsheetResource::TSpreadsheetResource(const char* name, int size,
                                            const char* data)
    : resource(name, RType_text)
{
    char* next;
    int numRows;
    int i;

    m_dataSize = size;
    Data = new char[size];
    if (!Data)
        return;
    memcpy(Data, data, size);

    numRows = 0;
    next = Data;
    for (i = 0; i < size; i++) {
        if (*next == '\r')
            ++numRows;
        ++next;
    }
    Spreadsheet.resize(numRows, NULL);

    next = Data;
    for (TArray::iterator row_it = Spreadsheet.begin();
         row_it != Spreadsheet.end(); ++row_it) {
        TStringVector* row = new TStringVector;
        *row_it = row;

        int numColumns = 0;
        for (char* scan = next; *scan != '\r'; ++scan) {
            if (*scan == '\t')
                ++numColumns;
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
                        // Retail bug: These ranges can overlap.
                        memcpy((*cell) + i + 1, (*cell) + i + 2,
                               length - i);
                    }
                }
            }
        }
        ++next;
    }
}

// The estimate includes the file contents and omits the row vectors.
VA(0x005bc160, 0x7)
MAC_ADDRESS(0x1b1118, 0xc)
OD_ADDRESS(0x6cbb80, 0x1c)
int TSpreadsheetResource::get_memory_usage() const
{
    return sizeof(*this) + m_dataSize;
}

VA(0x005bc170, 0x7F)
DC_ADDRESS(0x163c30, 0xc8)
MAC_ADDRESS(0x1b1124, 0xe4)
OD_ADDRESS(0x6cbbb0, 0xd3)
DC_LOC(292, 7)
TSpreadsheetResource::~TSpreadsheetResource()
{
    for (TStringVector** it = Spreadsheet.begin(); it != Spreadsheet.end();
         ++it) {
        delete *it;
    }
    if (Data)
        delete[] Data;
}

VA_COMPGEN(0x005bc1f0, 0x33, VECTOR_ERASE, char_ptr_vector_ptr)
