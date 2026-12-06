#ifndef HOMM3_RESOURCEPTR_H
#define HOMM3_RESOURCEPTR_H

#include "resourcemanager.h"

class TTextResource;

template<class T>
class TResourcePtr {
public:
    typedef T element_type;

    TResourcePtr(T* ptr = NULL) : _m_bOwns(ptr != NULL), _m_ptr(ptr) {}
    // auto_ptr's transfer.
    TResourcePtr(const TResourcePtr& rhs) : _m_bOwns(rhs._m_bOwns), _m_ptr(rhs.release()) {}

    // Ownership byte +0, pointer +4.
    ~TResourcePtr()
    {
        if (_m_bOwns && _m_ptr)
            ResourceManager::Dispose(_m_ptr);
    }

    // auto_ptr's transfer: the source gives up ownership and the pointer.
    // The map editor's town sprite cache (GUIGameObject.cpp) and its quest
    // texts (QuestLocationPropsDlg.cpp) emit it.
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

    T* get() const { return _m_ptr; }

    T* operator->() const { return get(); }

    // auto_ptr's release: the pointer leaves with its ownership.
    T* release() const
    {
        _m_bOwns = false;
        return _m_ptr;
    }

private:
    mutable unsigned char _m_bOwns;
    T* _m_ptr;
};

#endif
