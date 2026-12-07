/* homm3.vc6.shim/c1xx_heap.c - DIAGNOSTIC C1XX-slot shim (state-oracle.md).
 *
 * Forwards both CL pass exports to C1XX_real.dll (the pinned 12.00.8168
 * front end, copied into a separate overlay). With HOMM3_C1XX_HEAP_PAD=N
 * (decimal bytes, rounded up to 4) it inserts N bytes at the start of
 * heap 0, the sequential heap whose descriptor is at C1XX 0x104e77f0
 * ({current, limit, base, committed, config, reserve}; emission-order.md).
 * The heap's reset routine 0x1044efc6 sets current = limit = base; the
 * replacement below does the same and then adds N to current for heap 0
 * only. The first allocation then commits from base as usual, so every
 * later heap-0 object (identifiers, symbols, types, pool chunks) stands N
 * bytes higher than in an ordinary compile, which is what N more bytes of
 * front-end allocation before the first one would give.
 *
 * The C1XX hash of a class key is (address >> 2) & 0xFFF, so N moves the
 * address-ordered per-class batches and RTTI groups (emission-order.md);
 * the code of every function is unchanged. An object compiled through
 * this shim is never a matching artifact. Without the variable the shim
 * forwards only (objects identical to the pinned front end's).
 *
 * The second hook is on the `$S<n>` name maker (0x10424d6a: n = the counter
 * at 0x104d2ba0, post-incremented, formatted "$S%u" and interned). With
 * HOMM3_C1XX_SLOG=<file> every draw appends one line "draw counter caller"
 * (the draw's index, the number it takes, the caller's RVA in C1XX); with
 * HOMM3_C1XX_SSHIFT=<draw>:<delta>[,<draw>:<delta>...] the counter moves by
 * delta just before that draw, so every later number (and every later guard
 * name) is shifted as N more counter takers at that point would shift it.
 * The two are diagnostic knobs of the state oracle (docs/vc6/state-oracle.md).
 *
 * With HOMM3_C1XX_DUMP=PATH (a Windows path) the VirtualFree import (RVA
 * 0xbd238) becomes a no-op, so heap 0 survives the pass, and after the
 * pass the shim writes PATH: four words {image base, image size, heap 0
 * base, committed bytes}, the DLL's image, then heap 0. homm3 vc6
 * rtti-keys reads the class symbols out of it (emission-order.md, RTTI
 * groups). The pad applies as well when both are set.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef int (__stdcall *invoke_t)(int, char **, int);
typedef int (__stdcall *abort_t)(int);

static HMODULE g_real;
static invoke_t g_invoke;
static abort_t g_abort;
static unsigned long g_desc0;
static unsigned long g_pad;
static unsigned long g_base0;
static int g_dump;

static BOOL WINAPI keepFree(LPVOID address, SIZE_T size, DWORD type)
{
    (void)address; (void)size; (void)type;
    return TRUE;
}

static void dumpHeap(void)
{
    char path[MAX_PATH];
    MEMORY_BASIC_INFORMATION mi;
    unsigned long header[4];
    unsigned char *p;
    DWORD n, written;
    HANDLE h;
    n = GetEnvironmentVariableA("HOMM3_C1XX_DUMP", path, sizeof path);
    if (!n || n >= sizeof path || !g_base0) return;
    h = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    p = (unsigned char *)g_base0;
    while (VirtualQuery(p, &mi, sizeof mi) && mi.State == MEM_COMMIT) p += mi.RegionSize;
    header[0] = (unsigned long)g_real;
    header[1] = 0xe9000;
    header[2] = g_base0;
    header[3] = (unsigned long)(p - (unsigned char *)g_base0);
    WriteFile(h, header, sizeof header, &written, 0);
    WriteFile(h, g_real, header[1], &written, 0);
    if (header[3]) WriteFile(h, (void *)g_base0, header[3], &written, 0);
    CloseHandle(h);
}

static void __declspec(naked) resetHook(void)
{
    __asm {
        mov eax, dword ptr [ecx + 8]
        xor edx, edx
        mov dword ptr [ecx + 0ch], edx
        mov dword ptr [ecx], eax
        mov dword ptr [ecx + 4], eax
        mov dword ptr [ecx + 18h], edx
        cmp ecx, dword ptr [g_desc0]
        jne done
        mov edx, dword ptr [ecx + 8]
        mov dword ptr [g_base0], edx
        mov eax, dword ptr [g_pad]
        add dword ptr [ecx], eax
    done:
        ret
    }
}

static int installPad(void)
{
    static const unsigned char expected[] = {
        0x8b,0x41,0x08, 0x33,0xd2, 0x89,0x51,0x0c, 0x89,0x01,
        0x89,0x41,0x04, 0x89,0x51,0x18, 0xc3};
    char text[32];
    DWORD n = GetEnvironmentVariableA("HOMM3_C1XX_HEAP_PAD", text, sizeof text);
    unsigned long value = 0, i;
    unsigned char *code;
    DWORD old;
    g_dump = GetEnvironmentVariableA("HOMM3_C1XX_DUMP", 0, 0) != 0;
    if (n >= sizeof text) n = 0;
    if (!n && !g_dump) return 1;
    for (i = 0; i < n; ++i)
        if (text[i] >= '0' && text[i] <= '9') value = value * 10 + (unsigned long)(text[i] - '0');
    value = (value + 3) & ~3ul;
    if (!value && !g_dump) return 1;
    if (g_dump) {
        void **slot = (void **)((char *)g_real + 0xbd238);
        if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) return 0;
        *slot = (void *)keepFree;
        VirtualProtect(slot, 4, old, &old);
    }
    code = (unsigned char *)g_real + 0x4efc6;
    for (i = 0; i < sizeof expected; ++i) if (code[i] != expected[i]) return 0;
    g_desc0 = (unsigned long)g_real + 0xe77f0;
    g_pad = value;
    if (!VirtualProtect(code, 8, PAGE_EXECUTE_READWRITE, &old)) return 0;
    code[0] = 0xe9;
    *(long *)(code + 1) = (char *)resetHook - (char *)(code + 5);
    VirtualProtect(code, 8, old, &old);
    FlushInstructionCache(GetCurrentProcess(), code, 8);
    return 1;
}

static unsigned long *g_counter;
static void *g_sBack;
static HANDLE g_sLog = INVALID_HANDLE_VALUE;
static unsigned long g_draw;
static unsigned long g_shiftAt[16];
static long g_shiftBy[16];
static int g_shifts;

static char *hexOut(char *p, unsigned long v)
{
    int i;
    for (i = 28; i >= 0; i -= 4) *p++ = "0123456789abcdef"[(v >> i) & 15];
    return p;
}

static void __cdecl sNote(unsigned long ret)
{
    char line[40], *p = line;
    DWORD written;
    int i;
    for (i = 0; i < g_shifts; ++i)
        if (g_shiftAt[i] == g_draw) *g_counter += (unsigned long)g_shiftBy[i];
    if (g_sLog != INVALID_HANDLE_VALUE) {
        p = hexOut(p, g_draw); *p++ = ' ';
        p = hexOut(p, *g_counter); *p++ = ' ';
        p = hexOut(p, ret - (unsigned long)g_real); *p++ = '\n';
        WriteFile(g_sLog, line, (DWORD)(p - line), &written, NULL);
    }
    ++g_draw;
}

static void __declspec(naked) sHook(void)
{
    __asm {
        pushad
        push dword ptr [esp + 32]
        call sNote
        add esp, 4
        popad
        mov ecx, dword ptr [g_counter]
        mov eax, dword ptr [ecx]
        sub esp, 20h
        jmp dword ptr [g_sBack]
    }
}

static long parseLong(const char **q)
{
    long v = 0, sign = 1;
    if (**q == '-') { sign = -1; ++*q; } else if (**q == '+') ++*q;
    while (**q >= '0' && **q <= '9') { v = v * 10 + (**q - '0'); ++*q; }
    return v * sign;
}

static int installCounter(void)
{
    static const unsigned char expected[] = {0xa1, 0, 0, 0, 0, 0x83, 0xec, 0x20, 0x8b, 0xc8};
    char path[MAX_PATH], text[256];
    DWORD n = GetEnvironmentVariableA("HOMM3_C1XX_SLOG", path, sizeof path);
    DWORD m = GetEnvironmentVariableA("HOMM3_C1XX_SSHIFT", text, sizeof text);
    unsigned char *code;
    unsigned long i;
    DWORD old;
    if ((!n || n >= sizeof path) && (!m || m >= sizeof text)) return 1;
    code = (unsigned char *)g_real + 0x24d6a;
    g_counter = (unsigned long *)((unsigned char *)g_real + 0xd2ba0);
    for (i = 0; i < sizeof expected; ++i)
        if (i >= 1 && i <= 4) { if (*(unsigned long *)(code + 1) != (unsigned long)g_counter) return 0; }
        else if (code[i] != expected[i]) return 0;
    if (m && m < sizeof text) {
        const char *q = text;
        while (*q && g_shifts < 16) {
            g_shiftAt[g_shifts] = (unsigned long)parseLong(&q);
            if (*q == ':') ++q;
            g_shiftBy[g_shifts++] = parseLong(&q);
            if (*q == ',') ++q; else break;
        }
    }
    if (n && n < sizeof path)
        g_sLog = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                             OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    g_sBack = code + 8;
    if (!VirtualProtect(code, 8, PAGE_EXECUTE_READWRITE, &old)) return 0;
    code[0] = 0xe9;
    *(long *)(code + 1) = (char *)sHook - (char *)(code + 5);
    code[5] = 0x90; code[6] = 0x90; code[7] = 0x90;
    VirtualProtect(code, 8, old, &old);
    FlushInstructionCache(GetCurrentProcess(), code, 8);
    return 1;
}

static int resolveReal(void)
{
    static char path[MAX_PATH + 16];
    HMODULE self;
    DWORD n;
    int i, cut = -1;
    if (g_invoke && g_abort) return 1;
    self = GetModuleHandleA("C1XX.DLL");
    n = self ? GetModuleFileNameA(self, path, MAX_PATH) : 0;
    for (i = 0; i < (int)n; ++i)
        if (path[i] == '\\' || path[i] == '/' || path[i] == ':') cut = i;
    if (cut >= 0) { lstrcpyA(path + cut + 1, "C1XX_real.dll"); g_real = LoadLibraryA(path); }
    if (!g_real) g_real = LoadLibraryA("C1XX_real.dll");
    if (!g_real) return 0;
    g_invoke = (invoke_t)GetProcAddress(g_real, "_InvokeCompilerPass@12");
    g_abort = (abort_t)GetProcAddress(g_real, "_AbortCompilerPass@4");
    if (!g_invoke || !g_abort) return 0;
    return installPad() && installCounter();
}

int __stdcall InvokeCompilerPass(int argc, char **argv, int fLastTU)
{
    int result;
    if (!resolveReal()) return 2;
    result = g_invoke(argc, argv, fLastTU);
    if (g_dump) dumpHeap();
    return result;
}

int __stdcall AbortCompilerPass(int code)
{
    if (!resolveReal()) return 0;
    return g_abort(code);
}
