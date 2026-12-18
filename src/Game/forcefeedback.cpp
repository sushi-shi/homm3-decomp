// forcefeedback.cpp - the Immersion iFeel integration, retail-only.

// COMPILAND PROVEN BY RTTI, not by link order: the two throw records in
// this block name their own source file. 0x64cc18's type descriptor
// (0x6778c0) reads `.?AVt_initialize_failure@t_initializer@?%C:\Dev\
// Heroes 3 Exp 2\Game\ForceFeedback.cpp210603558@@` and 0x64cde8's
// (0x65f2b0) reads `.?AVt_create_failure@t_enclosure@force_feedback@@`.
// That is the whole span between font.obj's tail and game.obj's
// InitializeRandomTavernText - the `font..game` admission bracket - and
// every import it uses comes from IFC20.dll (IAT 0x63a03c..0x63a0a0).

// The Chinese jump table separates the public handle from the
// implementation that manages the SDK enclosure. See od-structure.md.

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

// The enclosures and the client origin share screen coordinates.
//
// The map constructor is at 0x4b61b0. Window moves and enclosure insertion
// both use its head pointer at 0x696d64, four bytes into the map.
namespace {
DATA(0x00696d60) std::map<CImmEnclosure*, RECT> g_enclosureRects;
VA_COMPGEN(0x004b61f0, 0x6e, IMPLICIT_DTOR, map)
DATA(0x00696d70) POINT g_immWindowOrigin;

// The initializer borrows the game window and owns the device and project.
// The project creates and destroys each current effect.
//
// Chinese SoD 3.1 puts the local at 0x823e69, three bytes before the
// four initially null pointers. None fits inside the object. Class
// statics are inferred from the lifetime and the guard order across
// Windows builds. See docs/reference/header-boundaries.md for the
// equally matching compiler numbers from a forced prefix.
class t_initializer {
public:
    // `.?AVt_initialize_failure@t_initializer@...@@` (0x6778c0), a 28-byte
    // runtime_error with no members of its own - the same shape as
    // t_enclosure::t_create_failure, and thrown the same way, with a
    // DEFAULT-constructed string handed to the base.
    // SoD 0x534750 emits the deleting destructor before the implicit
    // destructor at 0x5347a0. With precompiled standard headers, the
    // first runtime_error references from that destructor keep its
    // wrapper at 0x4b66d0 separate from t_create_failure's at 0x41bed0.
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

// COMDAT pairing: `??_Gt_create_failure`, the scalar deleting destructor of
// the thrown failure type.
VA_COMPGEN(0x0041bed0, 0x21, SCALAR_DELETING_DTOR, t_create_failure)

// The initializer and its nested failure type belong to the unnamed namespace.
// All three project lookups share the name in read-only storage immediately
// before the failure vtable (0x63e600, 0x63e60c). VC6 puts a pooled literal
// next to the writable directory prefix instead. Chinese SoD 3.1 /Od
// likewise uses a single address (0x7c2a98) at 0x534257, 0x5343cc and
// 0x5343fe. The shared address alone does not distinguish the two forms.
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

// COMDAT pairings the constructor above forces out: the throw type's own
// scalar deleting destructor and the copy constructor `throw` needs, and
// the client-side `??_G` for the dllimported CImmMouse.
VA_COMPGEN(0x004b66d0, 0x21, SCALAR_DELETING_DTOR, t_initialize_failure)

VA_COMPGEN(0x004b6700, 0x22, SCALAR_DELETING_DTOR, CImmMouse)

VA_COMPGEN(0x004b6730, 0x157, IMPLICIT_COPY_CTOR, t_initialize_failure)

// The local static in initialize registers this cleanup on first use.
// Complete expands it in the exit thunk at 0x4b6910. SoD emits it
// directly behind the initializer constructor at 0x534860.
t_initializer::~t_initializer()
{
    s_project->Close();
    delete s_project;
    delete s_device;
}

// WinMain calls this after creating the game window. Report failure if
// the once-only initialization throws.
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

// The compiler inlines ~t_initializer in the registered teardown.
VA_COMPGEN(0x004b6910, 0x3A, STATIC_DTOR, initializer)

// force_feedback::on_window_moved: re-derives the client origin via ClientToScreen and
// offsets every tracked effect rect in the map by the delta; AppWndProc's
// WM_MOVE callee.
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

// The map records the boundary of each live enclosure in screen coordinates.
//
// Evidence: the constructor at 0x4b6a50 sets auto_ptr's ownership bit
// and pointer. The destructor at 0x4b7020 reads the same two fields.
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

// One tracked enclosure. `new CImmEnclosure` lands in the auto_ptr member
// straight from the new-expression; the rectangle is copied into a local
// and offset by the window origin BEFORE Initialize sees it, and the same
// offset copy is what goes into the map. The three wall properties apply to
// both wall pairs (top/bottom, left/right); the two flags select the inner
// and outer walls of the stiffness mask. Parameter names follow the IFC
// CImmEnclosure::Initialize(LPCRECT, ...) formals they feed, the same
// rectangle overload in both SDKs.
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

// SoD 0x534fa0 erases the registry entry before the auto_ptr member
// destroys the enclosure. Complete expands this in the outer destructor.
force_feedback::t_enclosure::t_impl::~t_impl()
{
    g_enclosureRects.erase(m_enclosure.get());
}

// The enclosure's rectangle in window coordinates: the map keeps it offset
// by the window origin, as the constructor stored it. No retail body: nothing
// calls it, so `/OPT:REF` drops it. The Simplified Chinese SoD 3.1 game, an
// unoptimized link that keeps every body (versions/sod-chs-2000, 0x535020),
// has it right behind the destructor: a const_iterator from map::find, the
// rectangle copied out and offset back.
RECT force_feedback::t_enclosure::t_impl::get_boundary() const
{
    std::map<CImmEnclosure*, RECT>::const_iterator it =
        g_enclosureRects.find(m_enclosure.get());
    RECT rect = it->second;
    OffsetRect(&rect, -g_immWindowOrigin.x, -g_immWindowOrigin.y);
    return rect;
}

// Moves the enclosure: the new rectangle is offset by the window origin,
// handed to CImmEnclosure::SetRect, and on success stored over the map's
// entry. No retail body (unreferenced); the /Od SoD 3.1 build's 0x5350e0.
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

// The constructor's parameters again, through CImmEnclosure::ChangeParameters
// (its clipping mask, inside effect and angle left IMM_EFFECT_DONT_CHANGE).
// No retail body: nothing calls it and `/OPT:REF` drops it, but its object
// still names `?ChangeParameters@CImmEnclosure@@QAEHPBUtagRECT@@JJKKKKKKPAVCImmEffect@@J@Z`,
// the IFC20 import Complete's table keeps with no caller, first named behind
// `??_GCImmEnclosure` (docs/reference/link-layout.md, "The four that were
// left"). The /Od SoD 3.1 build's 0x5351c0, reached only from the holder's
// unreferenced 0x535570.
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

// The enclosure's own virtuals, `?Start@CImmEnclosure@@UAEHK@Z` and
// `?Stop@CImmEnclosure@@UAEHXZ`. Inline: the /Od SoD 3.1 build emits each
// right behind its first caller, force_feedback::t_enclosure::start and ::stop.
inline bool force_feedback::t_enclosure::t_impl::start()
{
    return m_enclosure->Start(0) != 0;
}

inline void force_feedback::t_enclosure::t_impl::stop()
{
    m_enclosure->Stop();
}

// The holder TAdventureMapWindow owns at +0x9c; the EH frame is the
// enclosure new-expression's.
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

// The holder's forwarders to its enclosure. get_boundary, move and
// change_parameters have no retail body (nothing calls them; `/OPT:REF`
// drops them); the /Od SoD 3.1 build keeps them at 0x5353f0, 0x535530 and
// 0x535570, in this order around start and stop.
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

bool force_feedback::t_enclosure::move(const RECT& rect)
{
    return m_impl->move(rect);
}

bool force_feedback::t_enclosure::change_parameters(const RECT& rect, long wallStiffness,
                                                    unsigned long wallWidth,
                                                    unsigned long wallSaturation,
                                                    bool innerWalls, bool outerWalls)
{
    return m_impl->change_parameters(rect, wallStiffness, wallWidth,
                                    wallSaturation, innerWalls, outerWalls);
}

// Dinkumware red-black-tree members the insert above and the holder
// teardown reach, claimed below in this same compiland.
VA_COMPGEN(0x004b6f60, 0xBE, CLASS_CTOR, map)

VA_COMPGEN(0x004b7020, 0x13, IMPLICIT_DTOR, CImmEnclosure_auto_ptr)

// ...then the project buffer's TAutoArrayPtr<char> destructor (no element
// destructor) and the CImmProject auto_ptr one, which calls the dllimported
// `??1CImmProject` before freeing.
VA_COMPGEN(0x004b7040, 0x10, IMPLICIT_DTOR, TAutoArrayPtr)

VA_COMPGEN(0x004b7050, 0x21, IMPLICIT_DTOR, CImmProject_auto_ptr)

// COMDAT pairing: basic_filebuf<char>::close, the one <fstream> member of
// this TU. It closes the initializer's H3Shad.ifr file buffer.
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
