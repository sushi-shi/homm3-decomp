#include <fstream>
#include <map>
#include <string>

#include "forcefeedback.h"

#include "imm_mouse.h"
#include "resourcemanager.h"

// ForceFeedback.cpp owns the Immersion state. Window moves and enclosure
// construction use the same registry. The map's head pointer is at object
// +4 and the startup routine constructs the map.
namespace {
std::map<CImmEnclosure*, RECT> g_enclosureRects;
POINT g_immWindowOrigin;
HWND g_immWindow = NULL;
CImmDevice* g_immDevice = NULL;
CImmProject* g_immProject = NULL;
CImmCompoundEffect* g_currentImmEffect = NULL;
} // namespace

inline force_feedback::t_enclosure::~t_enclosure()
{
    g_enclosureRects.erase(m_enclosure.get());
}

namespace {
class t_initializer {
public:
    // `.?AVt_initialize_failure@t_initializer@...@@`, a 28-byte
    // runtime_error with no members of its own - the same shape as
    // t_enclosure::t_create_failure, and thrown the same way, with a
    // DEFAULT-constructed string handed to the base.
    class t_initialize_failure : public std::runtime_error {
    public:
        t_initialize_failure() : std::runtime_error(std::string()) {}
    };

    t_initializer(void* instance, void* hwnd);
    ~t_initializer()
    {
        g_immProject->Close();
        delete g_immProject;
        delete g_immDevice;
    }
};
} // unnamed namespace

// unnamed namespace, restored above with its nested failure type.
t_initializer::t_initializer(void* instance, void* hwnd)
{
    g_immWindow = static_cast<HWND>(hwnd);
    g_immWindowOrigin.x = 0;
    g_immWindowOrigin.y = 0;
    ClientToScreen(static_cast<HWND>(hwnd), &g_immWindowOrigin);
    CIFCErrors::SetErrorHandling(1);

    std::auto_ptr<CImmMouse> mouse(new CImmMouse);
    if (!mouse->Initialize(instance, hwnd, 4))
        throw t_initialize_failure();

    static const char shadowProjectName[] = "H3Shad.ifr";
    std::auto_ptr<char> project;
    try {
        std::filebuf file;
        if (file.open((std::string("data\\") + shadowProjectName).c_str(),
                      std::ios_base::in | std::ios_base::binary) == NULL)
            throw t_initialize_failure();
        int size = file.pubseekoff(0, std::ios_base::end);
        file.pubseekoff(0, std::ios_base::beg);
        project = std::auto_ptr<char>(new char[size]);
        file.sgetn(project.get(), size);
    } catch (const t_initialize_failure&) {
        LODFile* resource = ResourceManager::PointToBitmapResource(shadowProjectName);
        if (resource == NULL)
            throw t_initialize_failure();
        int size = ResourceManager::GetBitmapResourceSize(shadowProjectName);
        project = std::auto_ptr<char>(new char[size]);
        ResourceManager::ReadFromBitmapResource(resource, project.get(), size);
    }

    std::auto_ptr<CImmProject> immProject(new CImmProject);
    if (!immProject->LoadProjectFromMemory(project.get(), mouse.get()))
        throw t_initialize_failure();
    g_immDevice = mouse.release();
    g_immProject = immProject.release();
}

// InitImmMouse: once-guarded `static <ImmWrapper> obj(hInst, hwnd)`
// construction; WinMain's post-CreateWindow callee. Construction failure is
// caught and reported as false.
bool initImmMouse(void* instance, void* hwnd)
{
    try {
        static t_initializer immMouse(instance, hwnd);
        return true;
    } catch (const t_initializer::t_initialize_failure&) {
        return false;
    }
}

// ImmMouseWindowMoved: re-derives the client origin via ClientToScreen and
// offsets every tracked effect rect in the map by the delta; AppWndProc's
// WM_MOVE callee.
void immMouseWindowMoved()
{
    POINT origin = { 0, 0 };
    ClientToScreen(g_immWindow, &origin);

    long dx = origin.x - g_immWindowOrigin.x;
    long dy = origin.y - g_immWindowOrigin.y;
    if (dx == 0 && dy == 0)
        return;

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

bool playImmEffect(const char* effectName, int count)
{
    if (g_immProject == NULL)
        return false;
    if (g_currentImmEffect != NULL)
        g_immProject->DestroyEffect(g_currentImmEffect);
    g_currentImmEffect = g_immProject->CreateEffect(effectName, NULL, 0);
    return g_currentImmEffect != NULL && g_currentImmEffect->Start(count, 0) != 0;
}

// One tracked enclosure. `new CImmEnclosure` lands in the auto_ptr member
// straight from the new-expression; the rectangle is copied into a local
// and offset by the window origin BEFORE Initialize sees it, and the same
// offset copy is what goes into the map. The three wall properties apply to
// both wall pairs (top/bottom, left/right); the two flags select the inner
// and outer walls of the stiffness mask. Parameter names follow the IFC
// 2.0.3 CImmEnclosure::Initialize(LPCRECT, ...) formals they feed.
force_feedback::t_enclosure::t_enclosure(const RECT* rect, long wallStiffness,
                                         unsigned long wallWidth,
                                         unsigned long wallSaturation,
                                         bool innerWalls,
                                         bool outerWalls)
    : m_enclosure(new CImmEnclosure)
{
    RECT bounds = *rect;
    OffsetRect(&bounds, g_immWindowOrigin.x, g_immWindowOrigin.y);
    if (!m_enclosure->Initialize(g_immDevice, &bounds,
                                 wallStiffness, wallStiffness,
                                 wallWidth, wallWidth,
                                 wallSaturation, wallSaturation,
                                 (innerWalls ? FEELIT_FSTIFF_INNERANYWALL : 0)
                                 | (outerWalls ? FEELIT_FSTIFF_OUTERANYWALL : 0),
                                 FEELIT_FCLIP_NONE, NULL, 0, 0))
        throw t_create_failure();
    g_enclosureRects.insert(std::make_pair(m_enclosure.get(), bounds));
}

TImmMouseEffect::TImmMouseEffect(const RECT* rect, long wallStiffness,
                                 unsigned long wallWidth,
                                 unsigned long wallSaturation,
                                 bool innerWalls,
                                 bool outerWalls)
    : m_impl(new force_feedback::t_enclosure(rect, wallStiffness, wallWidth,
                                             wallSaturation, innerWalls,
                                             outerWalls))
{
}

TImmMouseEffect::~TImmMouseEffect()
{
}

bool TImmMouseEffect::start()
{
    bool started = m_impl->m_enclosure->Start(0) != 0;
    return started;
}

void TImmMouseEffect::stop()
{
    m_impl->m_enclosure->Stop();
}

// ...and the other two auto_ptr destructors: the char instantiation (no
// element destructor) and the CImmProject one, which calls the dllimported
// `??1CImmProject` before freeing.
