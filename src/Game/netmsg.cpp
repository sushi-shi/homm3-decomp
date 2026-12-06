// netmsg.cpp - the complex wire-message bridge: the serializable message
// base t_complex_net_message and the in-memory stream it serializes
// through.

#include <string.h>

#include "netmsg.h"

#include "abstractfile.h"
#include "remote.h"
#include "remotedlg.h"
#include "terrain.h"

class t_net_file : public TAbstractFile {
public:

    // The four members are assigned in the body, not a member-initialiser
    // list.
    t_net_file()
    {
        m_ownsBuffer = true;
        m_buffer = new char[100];
        m_capacity = 100;
        m_position = 0;
    }

    // Capacity comes from netMsg+0xc.
    t_net_file(CNetMsg* netMsg)
    {
        m_ownsBuffer = false;
        m_buffer = static_cast<char*>(static_cast<void*>(netMsg));
        m_capacity = netMsg->m_size;
        m_position = 0;
    }
    virtual ~t_net_file();
    virtual int read(void* data, int size);
    virtual int write(const void* data, int size);

    bool m_ownsBuffer;
    char* m_buffer;
    unsigned int m_capacity;
    unsigned int m_position;
};

t_net_file::~t_net_file()
{
    if (m_ownsBuffer) {
        delete[] m_buffer;
    }
}

int t_net_file::read(void* data, int size)
{
    if (m_position + size > m_capacity) {
        size = m_capacity - m_position;
    }
    memcpy(data, m_buffer + m_position, size);
    m_position += size;
    return size;
}

int t_net_file::write(const void* data, int size)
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
        m_buffer = buffer;
        m_ownsBuffer = true;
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

bool t_complex_net_message::sendToDPID(
    unsigned long dpid, bool compressMsg, bool guaranteed)
{
    t_net_file outfile;
    outfile.write(&m_netmsg, sizeof(CNetMsg));
    write(&outfile);
    CNetMsg* wire = static_cast<CNetMsg*>(static_cast<void*>(outfile.m_buffer));
    wire->m_size = outfile.m_position;
    return TransmitRemoteDataDPID(wire, dpid, compressMsg, guaranteed) != 0;
}

unsigned char t_complex_net_message::send(
    int toWho, bool compressMsg, bool guaranteed)
{
    t_net_file outfile;
    outfile.write(&m_netmsg, sizeof(CNetMsg));
    write(&outfile);
    CNetMsg* wire = static_cast<CNetMsg*>(static_cast<void*>(outfile.m_buffer));
    wire->m_size = outfile.m_position;
    return TransmitRemoteData(wire, toWho, compressMsg, guaranteed) != 0;
}

bool t_complex_net_message::readMessage(CNetMsg* netMsg)
{
    t_net_file infile(netMsg);
    infile.read(&m_netmsg, sizeof(CNetMsg));
    if (!read(&infile)) {
        return false;
    }
    return true;
}
