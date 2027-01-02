// The validation of every installed map, and the export and import of its
// texts.
#include "map_test.h"

#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

#include "Editor/MapDoc.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapFile.h"
#include "Editor/MapValidation.h"

namespace {

using map_test::check;
using map_test::checkSame;
using map_test::fail;
using map_test::unpackedBytes;

// The first line of each note, which says what is wrong and where. It is
// between quotes; the explanation that follows is not.
std::string headlines(const std::string& notes)
{
    std::string result;
    std::istringstream lines(notes);
    std::string line;
    while (std::getline(lines, line)) {
        if (line[0] == '"')
            result += line.substr(0, line.rfind('"') + 1) + "\n";
    }
    return result;
}

// The maps that have problems. The headlines follow the map's name.
std::map<std::string, std::string> expectedNotes(const std::string& path)
{
    std::map<std::string, std::string> maps;
    std::ifstream file(path, std::ios::binary);
    check(file.good(), "the expected notes, " + path);
    std::string line;
    std::string name;
    while (std::getline(file, line)) {
        if (line[0] == '"')
            maps[name] += line + "\n";
        else if (line[0] != '#')
            name = line;
    }
    return maps;
}

}

// Every map is validated, and validating changes nothing. The expected file
// has the maps with problems; the others have none.
void map_test::validation(const std::string& expectedPath)
{
    std::map<std::string, std::string> expected = expectedNotes(expectedPath);
    const std::size_t problems = expected.size();
    for (const std::string& name : installedMaps()) {
        const std::auto_ptr<TGameMap> map = load(name);
        const std::string before = unpackedBytes(*map);
        TMapValidationFunc validate(*map);
        const std::string notes = headlines(validate().bytes());
        checkSame(before, unpackedBytes(*map), name + " after its validation");
        const auto found = expected.find(name);
        const std::string wanted = found != expected.end() ? found->second : headlines(kThereAreNoProblemsWithMapStr.bytes());
        if (notes != wanted)
            fail("the notes of %s are\n%s", name.c_str(), notes.c_str());
        expected.erase(name);
    }
    check(expected.empty(), "every map with expected notes is installed");
    std::printf("%zu maps validated, %zu have problems\n", installedMaps().size(), problems);
}

namespace {

// The text with another line in place of one of its lines.
std::string withLine(const std::string& text, std::size_t line, const std::string& replacement)
{
    std::size_t start = 0;
    for (; line > 0; --line)
        start = text.find('\n', start) + 1;
    return text.substr(0, start) + replacement + text.substr(text.find("\r\n", start));
}

}

// A map's texts go out and come back without a change to the map, and only
// the map's own text fits it.
void map_test::texts()
{
    const utf8::Text path = "texts.txt";
    TMapDoc doc("autosave.map");
    std::string other;
    std::size_t bytes = 0;
    std::size_t refusals = 0;
    for (const std::string& name : installedMaps()) {
        doc.OnOpenDocument(mapPath(name));
        const std::string before = unpackedBytes(*doc.getPMap());
        doc.exportText(path);
        const std::string text = readFile(path);
        bytes += text.size();
        for (std::size_t at = text.find('\n'); at != std::string::npos; at = text.find('\n', at + 1))
            check(at > 0 && text[at - 1] == '\r', name + ": every line ends in CR LF");

        doc.importText(path);
        checkSame(before, unpackedBytes(*doc.getPMap()), name + " with its own texts");
        check(doc.IsModified() && doc.canUndo(), name + ": the import can be undone");

        // The second line is the map's name.
        writeFile(path, withLine(text, 1, "Łódź 世界 🍎"));
        doc.importText(path);
        check(doc.getPMap()->getName() == "Łódź 世界 🍎", name + " has a new name");
        doc.undo();
        checkSame(before, unpackedBytes(*doc.getPMap()), name + " without the new name");

        // The texts of the map before this one.
        if (!other.empty() && withLine(other, 1, "") != withLine(text, 1, "")) {
            writeFile(path, other);
            try {
                doc.importText(path);
            } catch (const TGameMap::TImportTextFailure&) {
                ++refusals;
                checkSame(before, unpackedBytes(*doc.getPMap()), name + " after another map's texts");
            }
        }
        other = text;
    }
    std::printf("the texts of %zu maps, %zu bytes; %zu refused another map's\n", installedMaps().size(), bytes,
                refusals);
}
