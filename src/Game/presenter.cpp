#include "platform.h"

#include "presenter.h"

#include "hdoptions.h"
#include "kbwin.h"

TPresenter* gpPresenter = NULL;

TPresenter::~TPresenter()
{
}

RECT TPresenter::PictureRect() const
{
    RECT rect;
    GetClientRect(hwndApp, &rect);
    return rect;
}

// Every mode is shown through DirectDraw for now.
void CreatePresenter()
{
    gpPresenter = NewDirectDrawPresenter();
}
