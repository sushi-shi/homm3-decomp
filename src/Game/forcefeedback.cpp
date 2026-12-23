// Immersion iFeel mouse support.

#include <fstream>
#include <map>
#include <string>
#pragma hdrstop

#ifdef _WIN32
#include <IFC.h>
#endif

#include "autoarrayptr.h"
#include "forcefeedback.h"
#include "resourcemanager.h"

#ifdef _WIN32
// The SDK headers' layouts, as IFC20.dll 2.0.3 and the client vtables have them.

// The SDK and this map use screen coordinates. Callers use coordinates
// relative to the game window.
//
//   desktop (0,0)
//       +---- client origin (ox,oy)
//       |      +---- enclosure (x+ox,y+oy)
//       |      |                    |
//       |      +--------------------+
namespace {
std::map<CImmEnclosure*, RECT> g_enclosureRects;
platform::ScreenPoint g_immWindowOrigin;

// The initializer borrows the game window and owns the device and project.
// The project creates and destroys each current effect.
class t_initializer {
public:
    class t_initialize_failure : public std::runtime_error {
    public:
        t_initialize_failure() : std::runtime_error(std::string()) {}
    };

    t_initializer(platform::ProgramHandle instance, platform::WindowHandle hwnd);
    ~t_initializer();

    static platform::WindowHandle s_window;
    static CImmDevice* s_device;
    static CImmProject* s_project;
    static CImmCompoundEffect* s_currentEffect;
};

platform::WindowHandle t_initializer::s_window = NULL;
CImmDevice* t_initializer::s_device = NULL;
CImmProject* t_initializer::s_project = NULL;
CImmCompoundEffect* t_initializer::s_currentEffect = NULL;
} // unnamed namespace

// Try the project in the data directory first. If the file cannot be
// opened, read the same name from the bitmap archive. Transfer ownership
// only after the project has loaded.
t_initializer::t_initializer(platform::ProgramHandle instance, platform::WindowHandle hwnd)
{
    s_window = hwnd;
    g_immWindowOrigin = platform::windowOrigin(s_window);
    IFC_SET_ERROR_HANDLING(IFC_OUTPUT_ERR_TO_DEBUG);

    std::auto_ptr<CImmMouse> mouse(new CImmMouse);
    if (!mouse->Initialize(instance, hwnd, IMM_COOPLEVEL_FOREGROUND))
        throw t_initialize_failure();

    static const char shadowProjectName[] = "H3Shad.ifr";
    TAutoArrayPtr<char> project;
    try {
        std::filebuf file;
        if (file.open((std::string("data\\") + shadowProjectName).c_str(),
                      std::ios_base::in | std::ios_base::binary) == NULL)
            throw t_initialize_failure();
        int size = file.pubseekoff(0, std::ios_base::end);
        file.pubseekoff(0, std::ios_base::beg);
        project = TAutoArrayPtr<char>(new char[size]);
        file.sgetn(project.get(), size);
    } catch (const t_initialize_failure&) {
        LODFile* resource = ResourceManager::PointToBitmapResource(shadowProjectName);
        if (resource == NULL)
            throw t_initialize_failure();
        int size = ResourceManager::GetBitmapResourceSize(shadowProjectName);
        project = TAutoArrayPtr<char>(new char[size]);
        ResourceManager::ReadFromResource(resource, project.get(), size);
    }

    std::auto_ptr<CImmProject> immProject(new CImmProject);
    if (!immProject->LoadProjectFromMemory(project.get(), mouse.get()))
        throw t_initialize_failure();
    s_device = mouse.release();
    s_project = immProject.release();
}

// The local static in initialize registers this cleanup on first use.
t_initializer::~t_initializer()
{
    s_project->Close();
    delete s_project;
    delete s_device;
}

// WinMain calls this after creating the game window.
bool force_feedback::initialize(platform::ProgramHandle instance, platform::WindowHandle hwnd)
{
    try {
        static t_initializer initializer(instance, hwnd);
    } catch (const t_initializer::t_initialize_failure&) {
        return false;
    }
    return true;
}

// WM_MOVE shifts every enclosure by the change in client origin.
void force_feedback::on_window_moved()
{
    platform::ScreenPoint origin = platform::windowOrigin(t_initializer::s_window);

    long dx = origin.x - g_immWindowOrigin.x;
    long dy = origin.y - g_immWindowOrigin.y;
    if (dx != 0 || dy != 0) {
        g_immWindowOrigin.x = origin.x;
        g_immWindowOrigin.y = origin.y;
        for (std::map<CImmEnclosure*, RECT>::iterator it = g_enclosureRects.begin();
             it != g_enclosureRects.end(); ++it) {
            CImmEnclosure* enclosure = it->first;
            RECT* rect = &it->second;
            platform::offsetRect(rect, dx, dy);
            enclosure->SetRect(rect);
        }
    }
}

bool force_feedback::start_effect(const char* effectName, int count)
{
    if (t_initializer::s_project == NULL)
        return false;
    if (t_initializer::s_currentEffect != NULL)
        t_initializer::s_project->DestroyEffect(t_initializer::s_currentEffect);
    t_initializer::s_currentEffect =
        t_initializer::s_project->CreateEffect(effectName, NULL, 0);
    return t_initializer::s_currentEffect != NULL &&
           t_initializer::s_currentEffect->Start(count, 0) != 0;
}

namespace force_feedback {
class t_enclosure::t_impl {
public:
    t_impl(const RECT& rect, long wallStiffness, unsigned long wallWidth,
           unsigned long wallSaturation, bool innerWalls, bool outerWalls);
    ~t_impl();
    RECT get_boundary() const;
    bool move(const RECT& rect);
    bool change_parameters(const RECT& rect, long wallStiffness,
                           unsigned long wallWidth, unsigned long wallSaturation,
                           bool innerWalls, bool outerWalls);
    bool start();
    void stop();

private:
    std::auto_ptr<CImmEnclosure> m_enclosure;
};
}  // namespace force_feedback

// The horizontal and vertical walls share the same stiffness, width and
// saturation. The mask selects which side of each wall resists the mouse.
force_feedback::t_enclosure::t_impl::t_impl(const RECT& rect, long wallStiffness,
                                            unsigned long wallWidth,
                                            unsigned long wallSaturation,
                                            bool innerWalls,
                                            bool outerWalls)
    : m_enclosure(new CImmEnclosure)
{
    RECT bounds = rect;
    platform::offsetRect(&bounds, g_immWindowOrigin.x, g_immWindowOrigin.y);
    if (!m_enclosure->Initialize(t_initializer::s_device, &bounds,
                                 wallStiffness, wallStiffness,
                                 wallWidth, wallWidth,
                                 wallSaturation, wallSaturation,
                                 (innerWalls ? FEELIT_FSTIFF_INNERANYWALL : 0)
                                 | (outerWalls ? FEELIT_FSTIFF_OUTERANYWALL : 0),
                                 FEELIT_FCLIP_NONE, NULL, 0, 0))
        throw t_create_failure();
    g_enclosureRects.insert(std::make_pair(m_enclosure.get(), bounds));
}

// Remove the entry before the owning pointer destroys the enclosure.
force_feedback::t_enclosure::t_impl::~t_impl()
{
    g_enclosureRects.erase(m_enclosure.get());
}

// Never called.
// Convert the stored rectangle back to client coordinates.
RECT force_feedback::t_enclosure::t_impl::get_boundary() const
{
    std::map<CImmEnclosure*, RECT>::const_iterator it =
        g_enclosureRects.find(m_enclosure.get());
    RECT rect = it->second;
    platform::offsetRect(&rect, -g_immWindowOrigin.x, -g_immWindowOrigin.y);
    return rect;
}

// Never called.
// Update the saved boundary only if the device accepts the new one.
bool force_feedback::t_enclosure::t_impl::move(const RECT& rect)
{
    RECT bounds = rect;
    platform::offsetRect(&bounds, g_immWindowOrigin.x, g_immWindowOrigin.y);
    if (m_enclosure->SetRect(&bounds)) {
        std::map<CImmEnclosure*, RECT>::iterator it =
            g_enclosureRects.find(m_enclosure.get());
        it->second = bounds;
        return true;
    }
    return false;
}

// Never called.
bool force_feedback::t_enclosure::t_impl::change_parameters(const RECT& rect,
                                                            long wallStiffness,
                                                            unsigned long wallWidth,
                                                            unsigned long wallSaturation,
                                                            bool innerWalls,
                                                            bool outerWalls)
{
    RECT bounds = rect;
    platform::offsetRect(&bounds, g_immWindowOrigin.x, g_immWindowOrigin.y);
    if (m_enclosure->ChangeParameters(&bounds,
                                      wallStiffness, wallStiffness,
                                      wallWidth, wallWidth,
                                      wallSaturation, wallSaturation,
                                      (innerWalls ? FEELIT_FSTIFF_INNERANYWALL : 0)
                                      | (outerWalls ? FEELIT_FSTIFF_OUTERANYWALL : 0))) {
        std::map<CImmEnclosure*, RECT>::iterator it =
            g_enclosureRects.find(m_enclosure.get());
        it->second = bounds;
        return true;
    }
    return false;
}

inline bool force_feedback::t_enclosure::t_impl::start()
{
    return m_enclosure->Start(0) != 0;
}

inline void force_feedback::t_enclosure::t_impl::stop()
{
    m_enclosure->Stop();
}

force_feedback::t_enclosure::t_enclosure(const RECT& rect, long wallStiffness,
                                         unsigned long wallWidth,
                                         unsigned long wallSaturation,
                                         bool innerWalls,
                                         bool outerWalls)
    : m_impl(new t_impl(rect, wallStiffness, wallWidth, wallSaturation,
                        innerWalls, outerWalls))
{
}

force_feedback::t_enclosure::~t_enclosure()
{
}

// Never called.
// The game creates and activates enclosures without querying the bounds.
RECT force_feedback::t_enclosure::get_boundary() const
{
    return m_impl->get_boundary();
}

bool force_feedback::t_enclosure::start()
{
    return m_impl->start();
}

void force_feedback::t_enclosure::stop()
{
    m_impl->stop();
}

// Never called.
// Move this enclosure independently of the game window.
bool force_feedback::t_enclosure::move(const RECT& rect)
{
    return m_impl->move(rect);
}

// Never called.
// Change an existing enclosure's boundary and wall settings.
bool force_feedback::t_enclosure::change_parameters(const RECT& rect, long wallStiffness,
                                                    unsigned long wallWidth,
                                                    unsigned long wallSaturation,
                                                    bool innerWalls, bool outerWalls)
{
    return m_impl->change_parameters(rect, wallStiffness, wallWidth,
                                    wallSaturation, innerWalls, outerWalls);
}

#else

// Immersion made its mice and their library for Windows alone. The game
// plays here as it does there without one.
bool force_feedback::initialize(platform::ProgramHandle, platform::WindowHandle)
{
    return false;
}

bool force_feedback::start_effect(const char*, int)
{
    return false;
}

class force_feedback::t_enclosure::t_impl {
};

force_feedback::t_enclosure::t_enclosure(const RECT&, long, unsigned long, unsigned long, bool,
                                         bool)
{
    throw t_create_failure();
}

force_feedback::t_enclosure::~t_enclosure()
{
}

bool force_feedback::t_enclosure::start()
{
    return false;
}

void force_feedback::t_enclosure::stop()
{
}
#endif
