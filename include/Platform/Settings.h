#ifndef HOMM3_PLATFORM_SETTINGS_H
#define HOMM3_PLATFORM_SETTINGS_H

#include "fixed_ints.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace platform {

// A TOML file in the player's folder. Reads and edits use the in-memory
// copy. Save once at the end of a change, while the program is still running.
class Settings {
public:
    explicit Settings(const char* fileName);
    ~Settings();

    bool empty() const;
    std::optional<i32> number(const char* section, const std::string& name) const;
    bool flag(const char* section, const char* name, bool fallback) const;
    std::string text(const char* section, const char* name, const std::string& fallback = {}) const;
    std::vector<std::string> strings(const char* section, const char* name) const;

    void setNumber(const char* section, const std::string& name, i32 value);
    void setFlag(const char* section, const char* name, bool value);
    void setText(const char* section, const char* name, const std::string& value);
    void setStrings(const char* section, const char* name, const std::vector<std::string>& values);

    // Skip unchanged files. A failed write can be retried on the next save.
    bool save();

private:
    struct Data;
    std::unique_ptr<Data> data;
};

// Each program writes only its own file. Both editors can also consult
// the game's choices of map code pages.
Settings& gameSettings();
Settings& mapEditorSettings();
Settings& campaignEditorSettings();

}

#endif
