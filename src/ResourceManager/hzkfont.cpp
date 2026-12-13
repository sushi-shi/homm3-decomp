#include "va.h"

#include <string>
#include "platform.h"

#include "hzkfont.h"

// The name is inferred from the HZK files and the object's position
// between hiscore and iconwdgt. SoD 0x5863b0 installs a one-slot vtable
// at 0x7c5478. Its deleting destructor calls 0x586510.
HzkFont::HzkFont(const char* filename, unsigned width, unsigned height)
{
    m_data = NULL;
    HANDLE file = CreateFile(filename, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        MessageBox(NULL, "Init Font Error", "HeroesIII", MB_OK);
        return;
    }
    DWORD size = GetFileSize(file, NULL);
    m_data = new unsigned char[size];
    SetFilePointer(file, 0, NULL, FILE_BEGIN);
    ReadFile(file, m_data, size, &size, NULL);
    CloseHandle(file);
    m_width = width;
    m_height = height;
}

HzkFont::~HzkFont()
{
    if (m_data) {
        delete[] m_data;
        m_data = NULL;
    }
}
