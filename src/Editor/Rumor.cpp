// A map rumor: its name and text, the map text's entry and the map file's
// record. A text keeps at most 300 characters.
#include "Editor/common.h"
#include "Platform/Utf8.h"

#include <algorithm>
#include <istream>
#include <ostream>

#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/RawStream.h"
#include "Editor/StringUtil.h"

void TRumor::setNameAndText(const utf8::Text& newName, const utf8::Text& newText)
{
    _m_name = newName;
    _m_text = newText;
}

void TRumor::importText(istream* pIStream, EGameVersion version)
{
    utf8::Text line;
    getline(*pIStream, line);
    if (line != utf8::Text(kNameStr) + ":")
        throw TImportTextFailure();
    getline(*pIStream, line);
    replaceAll(line, "\t", " ");
    utf8::Text name = line;
    getline(*pIStream, line);
    if (line != utf8::Text(kTextStr) + ":")
        throw TImportTextFailure();
    getline(*pIStream, line);
    replaceAll(line, "\t", "\n");
    line.truncate(s_kMaxTextLen);
    utf8::Text text = line;
    if (_isspace(name) || _isspace(text))
        throw TImportTextFailure();
    setNameAndText(name, text);
}

void TRumor::exportText(ostream* pOStream, EGameVersion version) const
{
    *pOStream << kNameStr << ':' << '\n' << _m_name << '\n';
    utf8::Text text = _m_text;
    replaceAll(text, "\n", "\t");
    *pOStream << kTextStr << ':' << '\n' << text << '\n';
}

TRawIStream& operator>>(TRawIStream& stream, TRumor& rumor)
{
    utf8::Text name;
    utf8::Text text;
    stream >> name >> text;
    text.truncate(TRumor::s_kMaxTextLen);
    rumor.setNameAndText(name, text);
    return stream;
}

TRawOStream& operator<<(TRawOStream& stream, const TRumor& rumor)
{
    stream << rumor.getName() << rumor.getText();
    return stream;
}
