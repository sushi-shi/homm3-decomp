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
    if (!n || n >= sizeof text) return 1;
    for (i = 0; i < n; ++i)
        if (text[i] >= '0' && text[i] <= '9') value = value * 10 + (unsigned long)(text[i] - '0');
    value = (value + 3) & ~3ul;
    if (!value) return 1;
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
    return installPad();
}

int __stdcall InvokeCompilerPass(int argc, char **argv, int fLastTU)
{
    if (!resolveReal()) return 2;
    return g_invoke(argc, argv, fLastTU);
}

int __stdcall AbortCompilerPass(int code)
{
    if (!resolveReal()) return 0;
    return g_abort(code);
}
