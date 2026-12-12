// UniqueSet.h - a set that numbers its items in the order they were first
// added. Loki h3maped's TUniqueSet<T> (UniqueSet.h): add returns the item's
// number (h3maped 0x43438c for TObjectType, 0x491eed for std::string);
// numItems and get read the numbering. The items keep their map order; the
// numbers keep the insertion order.
#ifndef HOMM3_UNIQUESET_H
#define HOMM3_UNIQUESET_H

#include <assert.h>
#include <map>
#include <stddef.h>
#include <vector>

#include "va.h"

template <class T>
class TUniqueSet {
    typedef std::map<T, size_t> TMap;
    typedef TMap::value_type TMapItem;

public:
    size_t add(const T& item);
    size_t numItems() const { return _m_idMap.size(); }
    const T& get(size_t id) const;

private:
    std::map<T, size_t> _m_map;
    std::vector<std::map<T, size_t>::const_iterator> _m_idMap;
};

// SoD 3.1 emits numItems in the first round of template members
// (0x5c9360). These two follow the in-class rounds together at
// 0x5ce440 and 0x5ce560, before the stream operators.
template <class T>
MAC_ADDRESS(0x2268d0, 0xc4)
size_t TUniqueSet<T>::add(const T& item)
{
    std::map<T, size_t>::iterator pItem = _m_map.find(item);
    if (pItem == _m_map.end()) {
        std::pair<std::map<T, size_t>::iterator, bool> insResult =
            _m_map.insert(TMapItem(item, _m_idMap.size()));
        assert(insResult.second);
        pItem = insResult.first;
        _m_idMap.push_back(pItem);
    }
    return pItem->second;
}

template <class T>
const T& TUniqueSet<T>::get(size_t id) const
{
    assert(id < _m_idMap.size());
    assert(_m_idMap[id]->second == id);
    return _m_idMap[id]->first;
}

#endif  /* HOMM3_UNIQUESET_H */
