#include "platform.h"

#include "screenbuffers.h"

#include "bitmap16.h"
#include "mousemgr.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "smackmgr.h"
#include "wingraph.h"
#include "winmgr.h"

static const u32 RED_MASK_565 = 0xf800;
static const u32 GREEN_MASK_565 = 0x07e0;
static const u32 BLUE_MASK_565 = 0x001f;

bool ClipToScreen(const RECT& rect, RECT& clipped)
{
    const RECT screen = {0, 0, gScreen.width, gScreen.height};
    return IntersectRect(&clipped, &rect, &screen) != 0;
}

TScreenBuffers::TScreenBuffers() : m_back(NULL), m_front(NULL), m_shown(NULL)
{
}

TScreenBuffers::~TScreenBuffers()
{
    Close();
}

void TScreenBuffers::Open()
{
    if (m_back)
        return;
    PixelFormat.dwRGBBitCount = 16;
    PixelFormat.dwRBitMask = RED_MASK_565;
    PixelFormat.dwGBitMask = GREEN_MASK_565;
    PixelFormat.dwBBitMask = BLUE_MASK_565;
    ResourceManager::SetPixelFormat(RED_MASK_565, GREEN_MASK_565, BLUE_MASK_565);
    SmackManager::SetPixelFormat(RED_MASK_565, GREEN_MASK_565, BLUE_MASK_565);

    m_back = new Bitmap16Bit(gScreen.width, gScreen.height);
    m_front = new Bitmap16Bit(gScreen.width, gScreen.height);
    m_shown = new Bitmap16Bit(gScreen.width, gScreen.height);
    m_back->FillRect(0, 0, gScreen.width, gScreen.height, 0);
    m_front->FillRect(0, 0, gScreen.width, gScreen.height, 0);
    m_shown->FillRect(0, 0, gScreen.width, gScreen.height, 0);

    InitWin.reference(m_back->GetWidth(), m_back->GetHeight(),
                      m_back->GetPitch(), m_back->GetMap());
    if (gpWindowManager && gpWindowManager->screenBitmap) {
        gpWindowManager->screenBitmap->reference(
            m_back->GetWidth(), m_back->GetHeight(), m_back->GetPitch(),
            m_back->GetMap());
    }
}

void TScreenBuffers::Close()
{
    delete m_shown;
    delete m_front;
    delete m_back;
    m_shown = m_front = m_back = NULL;
}

bool TScreenBuffers::Take(const RECT& rect, RECT& changed)
{
    if (!m_back || !ClipToScreen(rect, changed))
        return false;
    m_back->Draw(changed.left, changed.top, changed.right - changed.left,
                 changed.bottom - changed.top, m_front, changed.left, changed.top, false);
    return true;
}

const Bitmap16Bit& TScreenBuffers::Compose(const RECT& rect)
{
    m_front->Draw(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, m_shown,
                  rect.left, rect.top, false);
    if (gpMouseManager)
        gpMouseManager->DrawOver(*m_shown, rect);
    return *m_shown;
}
