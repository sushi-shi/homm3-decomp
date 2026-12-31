#ifndef HOMM3_ERA_CONFIG_EXPORT_H
#define HOMM3_ERA_CONFIG_EXPORT_H
#include "era_none.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace Era {

struct GenerationEntry;

enum ExportCategory {
    ExportBanks, ExportDwellings, ExportCreatures, ExportArtifacts, ExportObjects,
    ExportTowns, ExportHeroes, ExportSpells, ExportSkills, ExportCategories
};
enum ExportColumn { ExportOriginal, ExportMods, ExportText, ExportData, ExportColumns };

const char* exportCaption(const std::string& key);
const char* exportCategory(int category);

struct ExportOptions {
    bool selected[ExportCategories][ExportColumns];
    bool merge, ignoreDefaults;

    explicit ExportOptions(bool translations);
};

struct ExportCounts {
    int count[ExportColumns];
};

struct ExportFile {
    std::string name;       // relative to exportDirectory()
    std::string json;
};

// Several providers can contribute to one object. Keep its three sets of
// fields separate until the player has decided what the file should contain.
struct ExportRecord {
    typedef std::map<std::string, std::string> Fields;
    bool original;
    Fields words, data, defaults;

    ExportRecord() : original(false) {}

    void text(const std::string& key, const char* value, bool resource = false);
    void objectText(const std::string& prefix);
    void descriptions(const std::string& key, const char* const* values, int count);
    void number(const std::string& key, int value, bool standard = false);
    void numbers(const std::string& key, const int* values, int count);
};

class ConfigurationExport {
    // A type and a subtype identify a map object even if it has several DEF files.
    typedef std::map<std::pair<int, int>, ExportRecord> Records;
    Records m_rows[ExportCategories];
    int m_limits[ExportCategories];
    int m_fourLimit;

public:
    ConfigurationExport();
    ExportRecord& record(int category, int id, int objectType = NotSet);
    void mapObject(int type, int subtype, int lastOriginal, const std::vector<std::string>& properties,
                   const GenerationEntry* entry);
    ExportCounts counts(int category, const ExportOptions& options) const;
    std::vector<ExportFile> files(const ExportOptions& options) const;
};

void exportMapObjects(ConfigurationExport& output);
// In the player's folder.
const char* exportDirectory();
bool saveExports(const std::vector<ExportFile>& files, std::string& failed);

}
#endif
