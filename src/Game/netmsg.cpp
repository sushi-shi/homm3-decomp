// Serialize complex network messages through a memory buffer.
//
// Evidence: the module name follows Dreamcast's netmsg.h and the
// Windows object order between multiplayerwindow and newgame.
// Mac RTTI identifies the stream class as t_net_file.
#include "va.h"

#include <string.h>

#include "netmsg.h"

#include "abstractfile.h"
#include "remote.h"
#include "terrain.h"

// Outgoing messages own a growing buffer. Incoming messages borrow
// the received bytes. Position starts at the beginning of the header.
class t_net_file : public TAbstractFile {
public:
    t_net_file();
    t_net_file(CNetMsg* netMsg);
    virtual ~t_net_file();
    virtual unsigned int read(void* data, unsigned int size);
    virtual unsigned int write(const void* data, unsigned int size);

    // Evidence: Chinese SoD keeps these accessors at 0x5c4ae0 and
    // 0x5c4b00. Only get_net_message fits its jump table. The first
    // name remains uncertain.
    unsigned int get_size() const { return m_position; }
    CNetMsg* get_net_message() const { return reinterpret_cast<CNetMsg*>(m_buffer); }

    bool m_ownsBuffer;  // +0x04
    char* m_buffer;              // +0x08
    unsigned int m_capacity;     // +0x0c
    unsigned int m_position;     // +0x10
};
SIZE(t_net_file, 0x14);

MAC_ADDRESS(0x223168, 0x64)
t_net_file::t_net_file()
{
    m_ownsBuffer = true;
    m_buffer = new char[100];
    m_capacity = 100;
    m_position = 0;
}

MAC_ADDRESS(0x2231cc, 0x2c)
t_net_file::t_net_file(CNetMsg* netMsg)
{
    m_ownsBuffer = false;
    m_buffer = static_cast<char*>(static_cast<void*>(netMsg));
    m_capacity = netMsg->m_size;
    m_position = 0;
}

VA(0x00512b00, 0x24)
MAC_ADDRESS(0x2231f8, 0x78)
OD_ADDRESS(0x5c4770, 0x45)
t_net_file::~t_net_file()
{
    if (m_ownsBuffer) {
        delete[] m_buffer;
    }
}

VA(0x00512b30, 0x43)
MAC_ADDRESS(0x223270, 0x70)
OD_ADDRESS(0x5c47d0, 0x64)
unsigned int t_net_file::read(void* data, unsigned int size)
{
    if (m_position + size > m_capacity) {
        size = m_capacity - m_position;
    }
    memcpy(data, m_buffer + m_position, size);
    m_position += size;
    return size;
}

// Grow by at least 100 bytes at a time and keep the portion already written.
VA(0x00512b80, 0x9D)
MAC_ADDRESS(0x2232e0, 0xb8)
OD_ADDRESS(0x5c4850, 0xe8)
unsigned int t_net_file::write(const void* data, unsigned int size)
{
    if (m_position + size > m_capacity) {
        unsigned int grown = m_capacity + 100;
        if (m_position + size > grown) {
            grown = m_position + size;
        }
        char* buffer = new char[grown];
        memcpy(buffer, m_buffer, m_position);
        if (m_ownsBuffer) {
            delete[] m_buffer;
        }
        m_ownsBuffer = true;
        m_buffer = buffer;
        m_capacity = grown;
    }
    memcpy(m_buffer + m_position, data, size);
    m_position += size;
    return size;
}

VA(0x00512c20, 0x22)
MAC_ADDRESS(0x223398, 0x2c)
OD_ADDRESS(0x5c4980, 0x31)
t_complex_net_message::t_complex_net_message()
    : m_netmsg(RS_GAME_TRANSMIT_INIT, 0)
{
}

VA(0x00512c50, 0x27)
MAC_ADDRESS(0x2233c4, 0x28)
OD_ADDRESS(0x5c49c0, 0x32)
t_complex_net_message::t_complex_net_message(eRS_Messages subType)
    : m_netmsg(subType, 0)
{
}

// Finish writing before taking a pointer to the header. The buffer
// may have moved while writing the payload.
VA(0x00512c80, 0xBA)
MAC_ADDRESS(0x2233ec, 0xb4)
OD_ADDRESS(0x5c4a00, 0xaf)
bool t_complex_net_message::transmit(
    unsigned long dpid, bool compressMsg, bool guaranteed)
{
    t_net_file outfile;
    outfile.write(&m_netmsg, sizeof(CNetMsg));
    write(&outfile);
    CNetMsg* wire = outfile.get_net_message();
    wire->m_size = outfile.get_size();
    return TransmitRemoteDataDPID(wire, dpid, compressMsg, guaranteed) != 0;
}

VA(0x00512d40, 0xBA)
MAC_ADDRESS(0x2234a0, 0xb4)
bool t_complex_net_message::transmit(
    int toWho, bool compressMsg, bool guaranteed)
{
    t_net_file outfile;
    outfile.write(&m_netmsg, sizeof(CNetMsg));
    write(&outfile);
    CNetMsg* wire = outfile.get_net_message();
    wire->m_size = outfile.get_size();
    return TransmitRemoteData(wire, toWho, compressMsg, guaranteed) != 0;
}

VA(0x00512e00, 0xBF)
MAC_ADDRESS(0x223554, 0x84)
OD_ADDRESS(0x5c4c00, 0x9d)
bool t_complex_net_message::receive(CNetMsg* netMsg)
{
    t_net_file infile(netMsg);
    infile.read(&m_netmsg, sizeof(CNetMsg));
    if (!read(&infile)) {
        return false;
    }
    return true;
}

VA_COMPGEN(0x00512ad0, 0x21, SCALAR_DELETING_DTOR, t_net_file)
