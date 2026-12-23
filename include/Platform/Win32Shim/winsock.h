// Temporary: the Windows Sockets 1.1 calls with which the TCP/IP set-up
// shows the local address (multiplayerwindow.cpp). The Berkeley calls are
// the host's own; the Windows names are added here. The port has no
// network play yet, so WSAStartup reports that no network is ready and
// none of the others is reached.
#ifndef HOMM3_PLATFORM_WIN32SHIM_WINSOCK_H
#define HOMM3_PLATFORM_WIN32SHIM_WINSOCK_H

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

typedef int SOCKET;
// The BSD name that glibc gives with its defaults and musl only on request.
typedef unsigned long u_long;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define FIONBIO 0x8004667E
#define WSASYSNOTREADY 10091
#define MAKEWORD(low, high) ((unsigned short)(((low) & 0xff) | (((high) & 0xff) << 8)))

typedef struct WSAData {
    unsigned short wVersion;
    unsigned short wHighVersion;
    char szDescription[257];
    char szSystemStatus[129];
    unsigned short iMaxSockets;
    unsigned short iMaxUdpDg;
    char* lpVendorInfo;
} WSADATA;

#ifdef __cplusplus
extern "C" {
#endif
int WSAStartup(unsigned short version, WSADATA* data);
int WSACleanup(void);
int ioctlsocket(SOCKET socket, long command, unsigned long* argument);
int closesocket(SOCKET socket);
#ifdef __cplusplus
}
#endif

#endif
