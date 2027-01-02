#include "textresource.h"

#include <set>

utf8::View ResourceManager::KeepText(utf8::View text)
{
    static std::set<utf8::Text, std::less<>> retained;
    return *retained.emplace(text).first;
}

// The files use CR LF for a row break. A bare LF belongs to the text.
// Excel quotes a cell by enclosing it in quotes and doubling each quote.
static utf8::Text cellText(std::string_view cell)
{
    if (!cell.empty() && cell.front() == '"')
        cell = cell.substr(1, cell.size() - 2);
    std::string value(cell);
    for (auto at = value.find("\"\""); at != std::string::npos; at = value.find("\"\"", at))
        value.erase(at, 1);
    return utf8::Text::fromBytes(std::move(value));
}

template<class Row>
static void readRows(utf8::View data, Row row)
{
    auto bytes = data.bytes();
    while (!bytes.empty()) {
        const auto end = bytes.find('\r');
        if (end == std::string_view::npos)
            break;
        row(bytes.substr(0, end));
        bytes.remove_prefix(end + 1);
        if (!bytes.empty() && bytes.front() == '\n')
            bytes.remove_prefix(1);
    }
}

TTextResource::TTextResource(utf8::View name, utf8::View data)
    : resource(name, RType_text)
{
    readRows(data, [this](std::string_view row) {
        while (!row.empty() && row.back() == '\t')
            row.remove_suffix(1);
        Text.push_back(cellText(row));
    });
}

i32 TTextResource::get_memory_usage() const
{
    return sizeof(*this) + Text.size();
}

// Tabs separate cells even inside quotes. Consecutive and trailing tabs
// produce empty cells.
TSpreadsheetResource::TSpreadsheetResource(utf8::View name, utf8::View data)
    : resource(name, RType_text), m_dataSize(data.size())
{
    readRows(data, [this](std::string_view row) {
        auto& cells = Spreadsheet.emplace_back();
        for (;;) {
            const auto tab = row.find('\t');
            cells.push_back(cellText(row.substr(0, tab)));
            if (tab == std::string_view::npos)
                break;
            row.remove_prefix(tab + 1);
        }
    });
}

i32 TSpreadsheetResource::get_memory_usage() const
{
    return sizeof(*this) + m_dataSize;
}
