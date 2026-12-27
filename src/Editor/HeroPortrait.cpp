// The large portraits of the heroes. The original draws all of them when a
// page is made; here each is read when it is shown.
#include "Editor/common.h"

#include "bitmap816.h"
#include "herotraits.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "Editor/HeroPortrait.h"
#include "Editor/T16bppBitmap.h"

dialogs::Image heroPortrait(i32 portrait)
{
    TResourcePtr<Bitmap816> pBitmap(ResourceManager::GetBitmap816(akHeroTraits[portrait].m_large_portrait_name));
    if (!pBitmap.get())
        throw TRuntimeError();
    T16bppBitmap picture(pBitmap->GetWidth(), pBitmap->GetHeight());
    pBitmap->Draw(0, 0, pBitmap->GetWidth(), pBitmap->GetHeight(), picture.getPixels(), 0, 0, picture.getWidth(),
                  picture.getHeight(), picture.getPitch(), false);
    return dialogs::imageFrom15Bit(picture.getPixels(), picture.getWidth(), picture.getHeight(),
                                   picture.getPitch() / sizeof(u16));
}

void widenPortrait(dialogs::Picture& portrait, const dialogs::Spin& spin)
{
    dialogs::Rect rect = portrait.rect();
    rect.width = spin.rect().x - rect.x;
    rect.height = spin.rect().bottom() - rect.y;
    portrait.setRect(rect);
}
