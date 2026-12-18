// resourceptr.h - canonical CodeView owner of TResourcePtr.
#ifndef HOMM3_RESOURCEPTR_H
#define HOMM3_RESOURCEPTR_H

#include "va.h"
#include "resourcemanager.h"

class TTextResource;

template<class T>
class TResourcePtr {
public:
    typedef T element_type;

    // Loki h3maped calls __check_eh_spec with an empty type list in
    // this constructor (0x833ff3a), get (0x833ffc3), operator-> (0x834004a)
    // and release (CSprite at 0x833ec25). The assignment and destructor
    // may call Dispose and have no corresponding check.
    DC_ADDRESS(0x05b284, 0xe)
    DC_LOC(36, 2)
    TResourcePtr(T* ptr = NULL) throw() : _m_bOwns(ptr != NULL), _m_ptr(ptr) {}
    // auto_ptr's transfer. The campaign editor expands it in its region
    // image vector (h3ccmped 0x41b4e0, under /O2 which expands only inline
    // functions).
    // The DC declaration survives, but no body source location does.
    // Header ownership is provisional; no source order is claimed.
    // @dc-declaration-only: 0x57a9
    TResourcePtr(const TResourcePtr& rhs) : _m_bOwns(rhs._m_bOwns), _m_ptr(rhs.release()) {}

    // CodeView ResourcePtr.h:44: ownership byte +0, pointer +4.
    // objnames' state-0 unwind calls this instance.
    // VA instance: TResourcePtr<TTextResource>::~TResourcePtr
    VA(0x0041bd90, 0x12)  // anchor-eh 0x627890 for 0x41b500
    DC_ADDRESS(0x05b294, 0x24)
    DC_LOC(44, 4)
    ~TResourcePtr()
    {
        if (_m_bOwns && _m_ptr)
            ResourceManager::Dispose(_m_ptr);
    }

    // auto_ptr's transfer: the source gives up ownership and the pointer.
    // The map editor's town sprite cache (GUIGameObject.cpp) and its quest
    // texts (QuestLocationPropsDlg.cpp) emit it; /OPT:ICF keeps the quest
    // texts' copy (h3maped 0x499b7e).
    // The DC declaration survives, but no body source location does.
    // Header ownership is provisional; no source order is claimed.
    // @dc-declaration-only: 0x57b0
    TResourcePtr& operator=(const TResourcePtr& rhs)
    {
        if (this != &rhs) {
            if (_m_ptr != rhs._m_ptr) {
                if (_m_bOwns && _m_ptr)
                    ResourceManager::Dispose(_m_ptr);
                _m_bOwns = rhs._m_bOwns;
            } else if (rhs._m_bOwns)
                _m_bOwns = true;
            _m_ptr = rhs.release();
        }
        return *this;
    }

    DC_ADDRESS(0x05b2b8, 0x4)
    DC_LOC(68, 1)  // DC stub
    T* get() const throw() { return _m_ptr; }

    // CodeView records the signature. The body and throw() follow operator->.
    // @dc-declaration-only: 0x57b4
    T& operator*() const throw() { return *get(); }

    DC_ADDRESS(0x05b2bc, 0x18)
    DC_LOC(71, 1)
    T* operator->() const throw() { return get(); }

    // auto_ptr's release: the pointer leaves with its ownership. Loki's
    // assignment calls it.
    // The DC declaration survives, but no body source location does.
    // Header ownership is provisional; no source order is claimed.
    // @dc-declaration-only: 0x57b2
    T* release() const throw()
    {
        _m_bOwns = false;
        return _m_ptr;
    }

private:
    // The ownership flag follows VC6 auto_ptr, as in TAutoArrayPtr.
    // CodeView 0x20 alone leaves bool and unsigned char open.
    mutable bool _m_bOwns;
    T* _m_ptr;
};

#endif
