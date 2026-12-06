// Include it only in the TUs that actually call these.
#ifndef HOMM3_CRT_STDIO_H
#define HOMM3_CRT_STDIO_H

extern "C" {
struct _iobuf;
typedef struct _iobuf FILE;
FILE* __cdecl fopen(const char* filename, const char* mode);
int __cdecl fseek(FILE* stream, long offset, int origin);
long __cdecl ftell(FILE* stream);
int __cdecl fclose(FILE* stream);
int __cdecl sprintf(char* buffer, const char* format, ...);
int __cdecl vsprintf(char* buffer, const char* format, char* arguments);
void* __cdecl memset(void* dest, int fill, unsigned int count);
char* __cdecl getcwd(char* buffer, int maxlen);
int __cdecl strcmpi(const char* lhs, const char* rhs);
char* __cdecl strcat(char* dest, const char* src);
char* __cdecl strcpy(char* dest, const char* src);
unsigned int __cdecl strlen(const char* text);
}

#define SEEK_SET 0
#define SEEK_END 2

#endif
