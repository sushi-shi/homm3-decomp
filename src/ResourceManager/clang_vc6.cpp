#define _WIN32_WINNT 0x0400
#include <windows.h>
#include <wincrypt.h>
#include <new>

// VC6 routes array storage through the scalar operators. Clang emits
// separate entry points and handles element construction and destruction.
void* __cdecl operator new[](size_t size)
{
    return ::operator new(size);
}

void __cdecl operator delete[](void* storage) noexcept
{
    ::operator delete(storage);
}

extern "C" {
unsigned int __security_cookie;

__declspec(noreturn) static void __cdecl stackCheckFailed()
{
    TerminateProcess(GetCurrentProcess(), 0xc0000409);
    __builtin_trap();
}

__declspec(safebuffers) void __fastcall __security_check_cookie(unsigned int cookie)
{
    if (cookie != __security_cookie)
        stackCheckFailed();
}

// VC6 predates /GS. The C initialization table runs before the first
// C++ static initializer, and before any Clang-compiled game routine.
__declspec(safebuffers) static void __cdecl initializeStackCookie()
{
    HCRYPTPROV provider;
    if (!CryptAcquireContextA(&provider, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT))
        stackCheckFailed();
    do {
        if (!CryptGenRandom(provider, sizeof(__security_cookie),
                reinterpret_cast<BYTE*>(&__security_cookie)))
            stackCheckFailed();
    } while (!__security_cookie);
    CryptReleaseContext(provider, 0);
}

#pragma section(".CRT$XIB", read)
__declspec(allocate(".CRT$XIB")) void (__cdecl *initializeCookie)(void) = initializeStackCookie;
}
