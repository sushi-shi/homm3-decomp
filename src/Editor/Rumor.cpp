// A map rumor: its name and text, the map text's entry and the map file's
// record. A text keeps at most 300 characters.
#include "Editor/common.h"

#include <algorithm>
#include <istream>
#include <ostream>

#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/RawStream.h"
#include "Editor/StringUtil.h"

void TRumor::setNameAndText(const string& newName, const string& newText)
{
    _m_name = newName;
    _m_text = newText;
}

void TRumor::importText(istream* pIStream, EGameVersion version)
{
    string line;
    getline(*pIStream, line);
    if (line != string(kNameStr) + ':')
        throw TImportTextFailure();
    getline(*pIStream, line);
    replace(line.begin(), line.end(), '\t', ' ');
    string name = line;
    getline(*pIStream, line);
    if (line != string(kTextStr) + ':')
        throw TImportTextFailure();
    getline(*pIStream, line);
    replace(line.begin(), line.end(), '\t', '\n');
    if (line.size() > s_kMaxTextLen)
        line.erase(s_kMaxTextLen);
    string text = line;
    if (_isspace(name) || _isspace(text))
        throw TImportTextFailure();
    setNameAndText(name, text);
}

void TRumor::exportText(ostream* pOStream, EGameVersion version) const
{
    *pOStream << kNameStr << ':' << '\n' << _m_name << '\n';
    string text = _m_text;
    replace(text.begin(), text.end(), '\n', '\t');
    *pOStream << kTextStr << ':' << '\n' << text << '\n';
}

TRawIStream& operator>>(TRawIStream& stream, TRumor& rumor)
{
    string name;
    string text;
    stream >> name >> text;
    if (text.size() > TRumor::s_kMaxTextLen)
        text.erase(TRumor::s_kMaxTextLen);
    rumor.setNameAndText(name, text);
    return stream;
}

TRawOStream& operator<<(TRawOStream& stream, const TRumor& rumor)
{
    stream << rumor.getName() << rumor.getText();
    return stream;
}
