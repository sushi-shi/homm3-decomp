// The maps that were open last, for the File menu, newest first. They are kept
// with the editor's settings, under the names that MFC gave them.
#ifndef HOMM3_EDITOR_RECENTFILES_H
#define HOMM3_EDITOR_RECENTFILES_H

#include <string>
#include <vector>

class TRecentFiles {
public:
    enum { s_kMaxFiles = 4 };

    void load();
    void save() const;
    // The newest one from now on.
    void add(const std::string& pathName);
    void remove(const std::string& pathName);
    const std::vector<std::string>& getPathNames() const { return _m_pathNames; }

private:
    std::vector<std::string> _m_pathNames;
};

#endif
