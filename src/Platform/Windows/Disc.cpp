#include "PlatformTypes.h"
#include <mmsystem.h>

#include "Platform/Disc.h"

namespace platform {

bool PLATFORM_CALL isDiscDrive(i32 drive)
{
    char root[] = "A:\\";
    root[0] = static_cast<char>('A' + drive);
    return (GetLogicalDrives() & (1u << drive)) != 0 && GetDriveTypeA(root) == DRIVE_CDROM;
}

void PLATFORM_CALL readDiscIdentity(i32 drive)
{
    char command[64];
    char answer[256];
    wsprintfA(command, "open %c: type cdaudio alias CD", 'A' + drive);
    if (mciSendStringA(command, answer, sizeof(answer) - 1, NULL) != 0)
        return;
    mciSendStringA("info CD UPC wait", answer, sizeof(answer) - 1, NULL);
    mciSendStringA("info CD identity wait", answer, sizeof(answer) - 1, NULL);
    mciSendStringA("close CD", answer, sizeof(answer) - 1, NULL);
}

}
