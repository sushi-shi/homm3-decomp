// Immersion iFeel mouse support.

#include "forcefeedback.h"

#include <stdio.h>
#include <string>
#include <vector>

#include "resourcemanager.h"
#include "Platform/File.h"

// Try the project in the data directory first. If the file cannot be
// opened, read the same name from the bitmap archive.
static bool PLATFORM_CALL ReadShadowProject(std::vector<char>* project)
{
    static const char shadowProjectName[] = "H3Shad.ifr";
    FILE* file = platform::openFile((std::string("data\\") + shadowProjectName).c_str(), "rb");
    if (file) {
        fseek(file, 0, SEEK_END);
        project->resize(ftell(file));
        fseek(file, 0, SEEK_SET);
        fread(&(*project)[0], 1, project->size(), file);
        fclose(file);
        return true;
    }

    LODFile* resource = ResourceManager::PointToBitmapResource(shadowProjectName);
    if (resource == NULL)
        return false;
    project->resize(ResourceManager::GetBitmapResourceSize(shadowProjectName));
    ResourceManager::ReadFromResource(resource, &(*project)[0], project->size());
    return true;
}

// AppMain calls this after creating the game window.
void force_feedback::initialize(platform::ProgramHandle instance, platform::WindowHandle hwnd)
{
    platform::openForceFeedback(instance, hwnd, ReadShadowProject);
}

bool force_feedback::start_effect(const char* effectName, i32 count)
{
    return platform::startForceEffect(effectName, count);
}

force_feedback::t_enclosure::t_enclosure(const RECT& rect, i32 wallStiffness,
                                         u32 wallWidth,
                                         u32 wallSaturation,
                                         bool innerWalls,
                                         bool outerWalls)
{
    platform::EnclosureWalls walls;
    walls.stiffness = wallStiffness;
    walls.width = wallWidth;
    walls.saturation = wallSaturation;
    walls.inner = innerWalls;
    walls.outer = outerWalls;
    m_enclosure = platform::createEnclosure(rect, walls);
    if (!m_enclosure)
        throw t_create_failure();
}

force_feedback::t_enclosure::~t_enclosure()
{
    platform::releaseEnclosure(m_enclosure);
}

bool force_feedback::t_enclosure::start()
{
    return platform::startEnclosure(m_enclosure);
}

void force_feedback::t_enclosure::stop()
{
    platform::stopEnclosure(m_enclosure);
}
