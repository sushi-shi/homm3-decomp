// Starts the original game with feelprobe.dll inside it, before its first
// instruction:  launch.exe HEROES3.EXE feelprobe.dll [arguments]
#include <windows.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char** argv)
{
    char command[2048];
    char library[MAX_PATH];
    STARTUPINFOA start;
    PROCESS_INFORMATION process;
    HANDLE thread;
    void* remote;
    DWORD status = 0;
    int i;
    if (argc < 3) {
        fprintf(stderr, "launch.exe <game> <probe> [arguments]\n");
        return 2;
    }
    GetFullPathNameA(argv[2], sizeof(library), library, NULL);
    snprintf(command, sizeof(command), "\"%s\"", argv[1]);
    for (i = 3; i < argc; ++i) {
        strncat(command, " ", sizeof(command) - strlen(command) - 1);
        strncat(command, argv[i], sizeof(command) - strlen(command) - 1);
    }
    memset(&start, 0, sizeof(start));
    start.cb = sizeof(start);
    if (!CreateProcessA(argv[1], command, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &start,
                        &process)) {
        fprintf(stderr, "cannot start %s: %lu\n", argv[1], GetLastError());
        return 2;
    }
    remote = VirtualAllocEx(process.hProcess, NULL, MAX_PATH, MEM_COMMIT, PAGE_READWRITE);
    WriteProcessMemory(process.hProcess, remote, library, strlen(library) + 1, NULL);
    thread = CreateRemoteThread(process.hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)LoadLibraryA,
                                remote, 0, NULL);
    WaitForSingleObject(thread, INFINITE);
    GetExitCodeThread(thread, &status);
    if (!status) {
        fprintf(stderr, "the probe %s does not load\n", library);
        TerminateProcess(process.hProcess, 2);
        return 2;
    }
    ResumeThread(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &status);
    return (int)status;
}
