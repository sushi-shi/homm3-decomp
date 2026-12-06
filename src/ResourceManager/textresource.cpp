#include <assert.h>
#include <string.h>
#include <string>

#include "textresource.h"

TTextResource::TTextResource() : resource(NULL, RType_null), Data(NULL)
{
}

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

TTextResource::~TTextResource()
{
    // Array delete for the character buffer.
    if (Data)
        delete[] Data;
}

unsigned int TTextResource::getSize() const
{
    return sizeof(*this) + Text.size();
}

TSpreadsheetResource::TSpreadsheetResource()
    : resource(NULL, RType_null), Data(NULL)
{
}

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

unsigned int TSpreadsheetResource::getSize() const
{
    return sizeof(*this) + m_dataSize;
}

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
// through Dinkumware erase(first, last).
