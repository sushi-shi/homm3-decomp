#include "Browser.h"

std::unique_ptr<dialogs::Browser> dialogs::Browser::around()
{
    return nullptr;
}
