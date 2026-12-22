#include <assert.h>
#include <string.h>
#include <string>

#include "textresource.h"

// Never called.
// Construct an empty text resource outside the cache.
TTextResource::TTextResource() : resource(NULL, RType_null), Text(0), Data(NULL)
{
}

// Each carriage return ends one string. Skip the following line feed,
// but keep line feeds inside the string. Remove trailing tabs and the
// outer quotes, then collapse each run of double quotes to one.
//
//     File     "A""B" TAB CR LF  C CR LF
//     Text[0]   A"B
//     Text[1]                    C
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
                    // Retail bug: These ranges overlap. VC6's memcpy copies
                    // forward, which moves them as memmove does; other C
                    // libraries may copy them backward and garble the text.
                    memmove((*it) + i + 1, (*it) + i + 2, length - i);
                }
            }
        }
    }
}

TTextResource::~TTextResource()
{
    if (Data)
        delete[] Data;
}

// Retail bug: Each string contributes just one byte to the estimate,
// regardless of its length. The pointer storage also goes uncounted.
int TTextResource::get_memory_usage() const
{
    return sizeof(*this) + Text.size();
}

// Never called.
// Construct an empty spreadsheet outside the cache.
TSpreadsheetResource::TSpreadsheetResource()
    : resource(NULL, RType_null), Spreadsheet(0), Data(NULL)
{
    m_dataSize = 0;
}

// Each row owns a vector of pointers into Data. Tabs separate cells
// even inside quotes. Consecutive and trailing tabs produce empty cells.
//
//     File       A TAB TAB B TAB CR LF
//     Row        A  |   |  B  |  ""
//     Column     0    1    2     3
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
                        // Retail bug: These ranges overlap; memmove copies
                        // them as VC6's forward memcpy did (above).
                        memmove((*cell) + i + 1, (*cell) + i + 2,
                                length - i);
                    }
                }
            }
        }
        ++next;
    }
}

// The estimate includes the file contents and omits the row vectors.
int TSpreadsheetResource::get_memory_usage() const
{
    return sizeof(*this) + m_dataSize;
}

TSpreadsheetResource::~TSpreadsheetResource()
{
    for (TArray::iterator it = Spreadsheet.begin(); it != Spreadsheet.end();
         ++it) {
        delete *it;
    }
    if (Data)
        delete[] Data;
}
