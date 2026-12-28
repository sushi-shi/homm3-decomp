#include "Editor/SplashWnd.h"

#include "Dialogs/Desktop.h"

namespace {
const dialogs::DialogTemplate kSplash = { 0, "TSplashWnd", 0, 0, dialogs::kNoTitle, "", {} };
}

TSplashWnd::TSplashWnd(const dialogs::Image& picture) : Dialog(kSplash)
{
    if (picture.pixels.empty())
        return;
    const dialogs::Rect rect = { 0, 0, picture.width, picture.height };
    dialogs::Control& control = adopt(dialogs::makeControl({ dialogs::Kind::Picture, IDC_STATIC, {}, 0, "" }));
    control.setRect(rect);
    static_cast<dialogs::Picture&>(control).setImage(picture);
    setRect(rect);
    open();
    dialogs::Desktop::current().refresh();
}

void showIcon(dialogs::Picture& picture, const std::vector<dialogs::Image>& icon)
{
    for (const dialogs::Image& image : icon) {
        if (image.width != 32)
            continue;
        picture.setImage(image);
        picture.setRect({ picture.rect().x, picture.rect().y, image.width, image.height });
    }
}
