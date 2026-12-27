// The socket names that the game's TCP/IP set-up uses. Windows' own headers
// clash with the shim's types, and WSAStartup already answers that there is no
// network, so that none of these is reached (Win32Shim/winsock.h).
#ifndef HOMM3_WINDOWSSDL3_INET_H
#define HOMM3_WINDOWSSDL3_INET_H

#define AF_INET 2
#define SOCK_DGRAM 2
#define INADDR_ANY 0u

struct in_addr {
    unsigned int s_addr;
};
struct sockaddr {
    unsigned short sa_family;
    char sa_data[14];
};
struct sockaddr_in {
    unsigned short sin_family;
    unsigned short sin_port;
    in_addr sin_addr;
    char sin_zero[8];
};
struct hostent {
    char** h_addr_list;
};

inline int socket(int, int, int) { return -1; }
inline int bind(int, const sockaddr*, int) { return -1; }
inline int gethostname(char*, int) { return -1; }
inline hostent* gethostbyname(const char*) { return nullptr; }
inline const char* inet_ntoa(in_addr) { return ""; }
inline unsigned short htons(unsigned short value)
{
    return static_cast<unsigned short>(value << 8 | value >> 8);
}
inline unsigned int htonl(unsigned int value) { return __builtin_bswap32(value); }

#endif
