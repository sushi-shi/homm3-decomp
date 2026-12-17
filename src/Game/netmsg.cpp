// netmsg.cpp - the complex wire-message bridge: the serializable message
// base t_complex_net_message and the in-memory stream it serializes
// through.

// THIS COMPILAND IS ABSENT FROM THE DREAMCAST ROSTER, and its NAME is an
// inference the link order bounds rather than proves. Retail's .text is
// laid out in strict alphabetical compiland order - all 116 identified
// units are in order, mousemgr < multiplayerwindow < ... < newgame <
// objecttype < overview - so this object's name sorts strictly between
// `multiplayerwindow` and `newgame`. It serializes CNetMsg, which DC homes
// in E:\gamedcs\netmsg.h; the new complex-message base itself is not named
// by CodeView. That header supplies the inferred module spelling.

// The compiland's whole .text contribution is the nine bodies below,
// bracketed by two cinit runs of the same shape (32/89/96/97 bytes then
// eight ~95-byte initializers at 0x5126e0..0x512a70, and the same run
// again at 0x512ec0..0x513250). Those are the excluded initializer class
// and are not claimed.
#include "va.h"

#include <string.h>

#include "netmsg.h"

#include "abstractfile.h"
#include "remote.h"
#include "remotedlg.h"
#include "terrain.h"

// Complete adds this module-local memory stream to the wire-message bridge.
// Mac RTTI names t_net_file (type_info of vtable data+0x5c108).
// Retail vtable 0x640264 proves the three TAbstractFile slots.
class t_net_file : public TAbstractFile {
public:
    t_net_file();
    t_net_file(CNetMsg* netMsg);
    virtual ~t_net_file();
    virtual unsigned int read(void* data, unsigned int size);
    virtual unsigned int write(const void* data, unsigned int size);

    // The two accessors both transmits call in the /Od SoD 3.1 game
    // (0x5c4ae0, 0x5c4b00, behind transmit); Complete expands them. The
    // buffer starts with the wire message's header.
    //
    // Evidence: get_net_message fits the SoD 3.1 jump table; get_size's
    // name is ours.
    unsigned int get_size() const { return m_position; }
    CNetMsg* get_net_message() const { return (CNetMsg*)m_buffer; }

    bool m_ownsBuffer;  // +0x04
    char* m_buffer;              // +0x08
    // UNSIGNED, from the growth test's `jbe` in both members: a signed
    // `position + size > capacity` could only emit `jg`.
    unsigned int m_capacity;     // +0x0c
    unsigned int m_position;     // +0x10
};
SIZE(t_net_file, 0x14);

// SoD 3.1 emits both constructors (0x5c4600, 0x5c4700) before the
// destructor at 0x5c4770, as does Mac. Complete expands both, but their
// vtable still puts the deleting wrapper before the destructor.
MAC_ADDRESS(0x223168, 0x64)
t_net_file::t_net_file()
{
    m_ownsBuffer = true;
    m_buffer = new char[100];
    m_capacity = 100;
    m_position = 0;
}

// Capacity comes from netMsg+0xc.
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
MAC_ADDRESS(0x223398, 0x2c)  // anchor-vtable 0x640270; anchor-caller 0x5887a0
OD_ADDRESS(0x5c4980, 0x31)
t_complex_net_message::t_complex_net_message()
    : m_netmsg(RS_GAME_TRANSMIT_INIT, 0)
{
}

VA(0x00512c50, 0x27)
MAC_ADDRESS(0x2233c4, 0x28)  // anchor-vtable 0x640270; anchor-caller 0x4aeb50
OD_ADDRESS(0x5c49c0, 0x32)
t_complex_net_message::t_complex_net_message(eRS_Messages subType)
    : m_netmsg(subType, 0)
{
}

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

// Evidence: the player-addressed overload's name and bool result fit the
// SoD 3.1 jump table.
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
