// Serialize complex network messages through a memory buffer.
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

    unsigned int get_size() const { return m_position; }
    CNetMsg* get_net_message() const { return reinterpret_cast<CNetMsg*>(m_buffer); }

    bool m_ownsBuffer;
    char* m_buffer;
    unsigned int m_capacity;
    unsigned int m_position;
};

t_net_file::t_net_file()
{
    m_ownsBuffer = true;
    m_buffer = new char[100];
    m_capacity = 100;
    m_position = 0;
}

t_net_file::t_net_file(CNetMsg* netMsg)
{
    m_ownsBuffer = false;
    m_buffer = static_cast<char*>(static_cast<void*>(netMsg));
    m_capacity = netMsg->m_size;
    m_position = 0;
}

t_net_file::~t_net_file()
{
    if (m_ownsBuffer) {
        delete[] m_buffer;
    }
}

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

t_complex_net_message::t_complex_net_message()
    : m_netmsg(RS_GAME_TRANSMIT_INIT, 0)
{
}

t_complex_net_message::t_complex_net_message(eRS_Messages subType)
    : m_netmsg(subType, 0)
{
}

// Finish writing before taking a pointer to the header. The buffer
// may have moved while writing the payload.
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

bool t_complex_net_message::receive(CNetMsg* netMsg)
{
    t_net_file infile(netMsg);
    infile.read(&m_netmsg, sizeof(CNetMsg));
    if (!read(&infile)) {
        return false;
    }
    return true;
}
