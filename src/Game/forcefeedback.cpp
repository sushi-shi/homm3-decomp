// Immersion iFeel mouse support.
//
// Evidence: The initialization exception's RTTI identifies ForceFeedback.cpp.
// SoD 3.1 separates t_enclosure from the private implementation that owns
// the SDK object.

#include "va.h"

#include <fstream>
#include <map>
#include <string>
#pragma hdrstop

#include <IFC.h>

#include "autoarrayptr.h"
#include "forcefeedback.h"
#include "resourcemanager.h"

// The SDK headers' layouts, as IFC20.dll 2.0.3 and the client vtables have them.
SIZE(CImmDevice, 0x24);
SIZE(CImmMouse, 0x2c);
SIZE(CImmEffect, 0xa4);
SIZE(CImmEnclosure, 0xe0);
SIZE(CImmProject, 0x10);

// The SDK and this map use screen coordinates. Callers use coordinates
// relative to the game window.
//
//   desktop (0,0)
//       +---- client origin (ox,oy)
//       |      +---- enclosure (x+ox,y+oy)
//       |      |                    |
//       |      +--------------------+
namespace {
DATA(0x00696d60) std::map<CImmEnclosure*, RECT> g_enclosureRects;
VA_COMPGEN(0x004b61f0, 0x6e, IMPLICIT_DTOR, map)
DATA(0x00696d70) POINT g_immWindowOrigin;

// The initializer borrows the game window and owns the device and project.
// The project creates and destroys each current effect.
//
// Evidence: The SoD 3.1 static initializer object at 0x823e69 precedes
// the four pointers. The pointers cannot be instance members.
class t_initializer {
public:
    // Evidence: SoD 3.1 emits the deleting destructor at 0x534750
    // before the implicit destructor at 0x5347a0. Precompiling the
    // standard headers keeps the two exception types' wrappers separate
    // at 0x4b66d0 and 0x41bed0 in Complete.
    class t_initialize_failure : public std::runtime_error {
    public:
        t_initialize_failure() : std::runtime_error(std::string()) {}
    };

    t_initializer(HINSTANCE instance, HWND hwnd);
    ~t_initializer();

    static HWND s_window;
    static CImmDevice* s_device;
    static CImmProject* s_project;
    static CImmCompoundEffect* s_currentEffect;
};

DATA(0x00696d7c) HWND t_initializer::s_window = NULL;
DATA(0x00696d80) CImmDevice* t_initializer::s_device = NULL;
DATA(0x00696d84) CImmProject* t_initializer::s_project = NULL;
DATA(0x00696d88) CImmCompoundEffect* t_initializer::s_currentEffect = NULL;

} // unnamed namespace

VA_COMPGEN(0x0041bed0, 0x21, SCALAR_DELETING_DTOR, t_create_failure)

// Try the project in the data directory first. If the file cannot be
// opened, read the same name from the bitmap archive. Transfer ownership
// only after the project has loaded.
//
// Evidence: Three SoD 3.1 lookups use one name at 0x7c2a98. Complete
// stores it with the read-only data at 0x63e600.
VA(0x004b6260, 0x462)
t_initializer::t_initializer(HINSTANCE instance, HWND hwnd)
{
    s_window = hwnd;
    g_immWindowOrigin.x = 0;
    g_immWindowOrigin.y = 0;
    ClientToScreen(s_window, &g_immWindowOrigin);
    IFC_SET_ERROR_HANDLING(IFC_OUTPUT_ERR_TO_DEBUG);

    std::auto_ptr<CImmMouse> mouse(new CImmMouse);
    if (!mouse->Initialize(instance, hwnd, IMM_COOPLEVEL_FOREGROUND))
        throw t_initialize_failure();

    DATA(0x0063e600) static const char shadowProjectName[] = "H3Shad.ifr";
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

VA_COMPGEN(0x004b66d0, 0x21, SCALAR_DELETING_DTOR, t_initialize_failure)

VA_COMPGEN(0x004b6700, 0x22, SCALAR_DELETING_DTOR, CImmMouse)

VA_COMPGEN(0x004b6730, 0x157, IMPLICIT_COPY_CTOR, t_initialize_failure)

// The local static in initialize registers this cleanup on first use.
t_initializer::~t_initializer()
{
    s_project->Close();
    delete s_project;
    delete s_device;
}

// WinMain calls this after creating the game window.
VA(0x004b6890, 0x7D)
bool force_feedback::initialize(HINSTANCE instance, HWND hwnd)
{
    try {
        DATA_COMPGEN_GUARD(0x00696d58, immMouseGuard, initializer)
        DATA(0x00696d78)
        static t_initializer initializer(instance, hwnd);
    } catch (const t_initializer::t_initialize_failure&) {
        return false;
    }
    return true;
}

VA_COMPGEN(0x004b6910, 0x3A, STATIC_DTOR, initializer)

// WM_MOVE shifts every enclosure by the change in client origin.
VA(0x004b6950, 0x9A)
void force_feedback::on_window_moved()
{
    POINT origin = { 0, 0 };
    ClientToScreen(t_initializer::s_window, &origin);

    long dx = origin.x - g_immWindowOrigin.x;
    long dy = origin.y - g_immWindowOrigin.y;
    if (dx != 0 || dy != 0) {
        g_immWindowOrigin.x = origin.x;
        g_immWindowOrigin.y = origin.y;
        for (std::map<CImmEnclosure*, RECT>::iterator it = g_enclosureRects.begin();
             it != g_enclosureRects.end(); ++it) {
            CImmEnclosure* enclosure = it->first;
            RECT* rect = &it->second;
            OffsetRect(rect, dx, dy);
            enclosure->SetRect(rect);
        }
    }
}

VA_COMPGEN(0x004B7330, 0xA3, TREE_CONST_ITERATOR_INC, CImmEnclosure)

VA(0x004b69f0, 0x5B)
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
VA(0x004b6a50, 0x185)
force_feedback::t_enclosure::t_impl::t_impl(const RECT& rect, long wallStiffness,
                                            unsigned long wallWidth,
                                            unsigned long wallSaturation,
                                            bool innerWalls,
                                            bool outerWalls)
    : m_enclosure(new CImmEnclosure)
{
    RECT bounds = rect;
    OffsetRect(&bounds, g_immWindowOrigin.x, g_immWindowOrigin.y);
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

VA_COMPGEN(0x004b6c30, 0x22, SCALAR_DELETING_DTOR, CImmEnclosure)

VA_COMPGEN(0x004b6c60, 0x157, IMPLICIT_COPY_CTOR, t_create_failure)

// Remove the entry before the owning pointer destroys the enclosure.
force_feedback::t_enclosure::t_impl::~t_impl()
{
    g_enclosureRects.erase(m_enclosure.get());
}

// Dead in retail (never called; SoD 3.1 /Od 0x535020, unconfirmed in Complete):
// Convert the stored rectangle back to client coordinates.
RECT force_feedback::t_enclosure::t_impl::get_boundary() const
{
    std::map<CImmEnclosure*, RECT>::const_iterator it =
        g_enclosureRects.find(m_enclosure.get());
    RECT rect = it->second;
    OffsetRect(&rect, -g_immWindowOrigin.x, -g_immWindowOrigin.y);
    return rect;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5350e0, unconfirmed in Complete):
// Update the saved boundary only if the device accepts the new one.
bool force_feedback::t_enclosure::t_impl::move(const RECT& rect)
{
    RECT bounds = rect;
    OffsetRect(&bounds, g_immWindowOrigin.x, g_immWindowOrigin.y);
    if (m_enclosure->SetRect(&bounds)) {
        std::map<CImmEnclosure*, RECT>::iterator it =
            g_enclosureRects.find(m_enclosure.get());
        it->second = bounds;
        return true;
    }
    return false;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5351c0, unconfirmed in Complete):
// The clipping mask, inner effect and angle retain their current settings.
//
// Evidence: The Complete import table still names ChangeParameters.
bool force_feedback::t_enclosure::t_impl::change_parameters(const RECT& rect,
                                                            long wallStiffness,
                                                            unsigned long wallWidth,
                                                            unsigned long wallSaturation,
                                                            bool innerWalls,
                                                            bool outerWalls)
{
    RECT bounds = rect;
    OffsetRect(&bounds, g_immWindowOrigin.x, g_immWindowOrigin.y);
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

// Evidence: SoD 3.1 emits start and stop after their respective callers.
inline bool force_feedback::t_enclosure::t_impl::start()
{
    return m_enclosure->Start(0) != 0;
}

inline void force_feedback::t_enclosure::t_impl::stop()
{
    m_enclosure->Stop();
}

VA(0x004b6dc0, 0x74)
force_feedback::t_enclosure::t_enclosure(const RECT& rect, long wallStiffness,
                                         unsigned long wallWidth,
                                         unsigned long wallSaturation,
                                         bool innerWalls,
                                         bool outerWalls)
    : m_impl(new t_impl(rect, wallStiffness, wallWidth, wallSaturation,
                        innerWalls, outerWalls))
{
}

VA(0x004b6e40, 0xE3)
force_feedback::t_enclosure::~t_enclosure()
{
}

// Dead in retail (never called; SoD 3.1 /Od 0x5353f0, unconfirmed in Complete):
// The game creates and activates enclosures without querying the bounds.
RECT force_feedback::t_enclosure::get_boundary() const
{
    return m_impl->get_boundary();
}

VA(0x004b6f30, 0x13)
bool force_feedback::t_enclosure::start()
{
    return m_impl->start();
}

VA(0x004b6f50, 0xB)
void force_feedback::t_enclosure::stop()
{
    m_impl->stop();
}

// Dead in retail (never called; SoD 3.1 /Od 0x535530, unconfirmed in Complete):
// Move this enclosure independently of the game window.
bool force_feedback::t_enclosure::move(const RECT& rect)
{
    return m_impl->move(rect);
}

// Dead in retail (never called; SoD 3.1 /Od 0x535570, unconfirmed in Complete):
// Change an existing enclosure's boundary and wall settings.
bool force_feedback::t_enclosure::change_parameters(const RECT& rect, long wallStiffness,
                                                    unsigned long wallWidth,
                                                    unsigned long wallSaturation,
                                                    bool innerWalls, bool outerWalls)
{
    return m_impl->change_parameters(rect, wallStiffness, wallWidth,
                                    wallSaturation, innerWalls, outerWalls);
}

VA_COMPGEN(0x004b6f60, 0xBE, CLASS_CTOR, map)

VA_COMPGEN(0x004b7020, 0x13, IMPLICIT_DTOR, CImmEnclosure_auto_ptr)

VA_COMPGEN(0x004b7040, 0x10, IMPLICIT_DTOR, TAutoArrayPtr)

VA_COMPGEN(0x004b7050, 0x21, IMPLICIT_DTOR, CImmProject_auto_ptr)

VA_COMPGEN(0x004b7400, 0x9C, FILEBUF_CLOSE, char)

VA_COMPGEN(0x004b70e0, 0x115, TREE_INSERT, CImmEnclosure)

VA_COMPGEN(0x004b7a50, 0x2F9, TREE_NODE_INSERT, CImmEnclosure)

VA_COMPGEN(0x004b7db0, 0xB3, TREE_CONST_ITERATOR_DEC, CImmEnclosure)

// COMDAT pairing: std::_Construct for the map's 20-byte
// pair<CImmEnclosure* const, tagRECT>.
VA_COMPGEN(0x004b7fe0, 0x14, STD_CONSTRUCT, CImmEnclosure_pair)

// COMDAT pairing: map<CImmEnclosure*, RECT>::erase, both overloads, emitted
// by the force_feedback::t_enclosure destructor above and the tree destructor.
VA_COMPGEN(0x004b7200, 0x121, TREE_ERASE_RANGE, CImmEnclosure)

VA_COMPGEN(0x004b74a0, 0x50F, TREE_ERASE_ITERATOR, CImmEnclosure)

// COMDAT pairing: the rest of map<CImmEnclosure*, RECT>'s out-of-line tree
// surface, reached from the force_feedback::t_enclosure destructor above.
VA_COMPGEN(0x004b73e0, 0x19, TREE_ITERATOR_EQUAL, CImmEnclosure)

VA_COMPGEN(0x004b79b0, 0x17, TREE_LOWER_BOUND, CImmEnclosure)

VA_COMPGEN(0x004b79d0, 0x7E, TREE_ERASE, CImmEnclosure)

VA_COMPGEN(0x004b7d50, 0x49, TREE_LBOUND, CImmEnclosure)

VA_COMPGEN(0x004b7da0, 0xE, TREE_CONST_ITERATOR_CTOR, CImmEnclosure)

VA_COMPGEN(0x004b7e70, 0x49, TREE_UBOUND, CImmEnclosure)
