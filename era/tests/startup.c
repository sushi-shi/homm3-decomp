/* watch PROGRAM SECONDS: starts it, writes the texts of each message box and presses OK, writes how it ended.
   A program that opens another window has started. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static DWORD g_process;
static HWND g_box, g_window;

static BOOL CALLBACK text(HWND part, LPARAM unused)
{
    char kind[40], line[600];
    (void)unused;
    GetClassNameA(part, kind, sizeof(kind));
    GetWindowTextA(part, line, sizeof(line));
    if (*line) printf("  %s: %s\n", kind, line);
    return TRUE;
}

static BOOL CALLBACK find(HWND window, LPARAM unused)
{
    char kind[40];
    DWORD process;
    (void)unused;
    GetWindowThreadProcessId(window, &process);
    GetClassNameA(window, kind, sizeof(kind));
    if (process == g_process && IsWindowVisible(window)) *(strcmp(kind, "#32770") ? &g_window : &g_box) = window;
    return TRUE;
}

int main(int count, char** words)
{
    STARTUPINFOA start = {sizeof(start)};
    PROCESS_INFORMATION game;
    DWORD code, until = GetTickCount() + atoi(words[2]) * 1000;
    if (count != 3 || !CreateProcessA(NULL, words[1], NULL, NULL, FALSE, 0, NULL, NULL, &start, &game)) {
        printf("cannot start\n");
        return 1;
    }
    g_process = game.dwProcessId;
    while (WaitForSingleObject(game.hProcess, 200) == WAIT_TIMEOUT) {
        g_box = NULL;
        EnumWindows(find, 0);
        if (g_box) {
            char title[200];
            GetWindowTextA(g_box, title, sizeof(title));
            printf("message box \"%s\"\n", title);
            EnumChildWindows(g_box, text, 0);
            PostMessageA(g_box, WM_COMMAND, IDOK, 0);
            WaitForSingleObject(game.hProcess, 3000);
        }
        if (g_window) {
            char title[200], kind[40];
            GetWindowTextA(g_window, title, sizeof(title));
            GetClassNameA(g_window, kind, sizeof(kind));
            printf("started: window \"%s\" of class %s\n", title, kind);
            if (WaitForSingleObject(game.hProcess, 8000) != WAIT_TIMEOUT) break;
            printf("still runs 8 seconds later, ended here\n");
            TerminateProcess(game.hProcess, 99);
            return 0;
        }
        if ((LONG)(GetTickCount() - until) > 0) {
            printf("no window and no end\n");
            TerminateProcess(game.hProcess, 99);
            return 0;
        }
    }
    GetExitCodeProcess(game.hProcess, &code);
    printf("exit code %lu\n", code);
    return 0;
}
