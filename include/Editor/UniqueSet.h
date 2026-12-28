// Give each distinct item a number on its first insertion. The map
// owns the items. The vector keeps them in insertion order by iterator.
#ifndef HOMM3_UNIQUESET_H
#define HOMM3_UNIQUESET_H

#include <assert.h>
#include <map>
#include <stddef.h>
#include <vector>

template <class T>
class TUniqueSet {
    typedef std::map<T, size_t> TMap;
    typedef typename TMap::value_type TMapItem;
    typedef typename TMap::iterator TMapIterator;

public:
    size_t add(const T& item);
    size_t numItems() const { return _m_idMap.size(); }
    const T& get(size_t id) const;

private:
    TMap _m_map;
    std::vector<typename TMap::const_iterator> _m_idMap;
};

// These two follow the in-class rounds together, before the stream
// operators.
template <class T>
size_t TUniqueSet<T>::add(const T& item)
{
    TMapIterator pItem = _m_map.find(item);
    if (pItem == _m_map.end()) {
        std::pair<TMapIterator, bool> insResult =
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

#endif
