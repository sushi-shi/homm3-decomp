// UniqueSet.h - a set that numbers its items in the order they were first
// added. Add returns the item's number; numItems and get read the
// numbering. The items keep their map order; the numbers keep the insertion
// order.
#ifndef HOMM3_UNIQUESET_H
#define HOMM3_UNIQUESET_H

#include <assert.h>
#include <map>
#include <stddef.h>
#include <vector>

template <class T>
class TUniqueSet {
    typedef std::map<T, size_t> TMap;
    typedef TMap::value_type TMapItem;

public:
    size_t add(const T& item)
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
    size_t numItems() const { return _m_idMap.size(); }
    const T& get(size_t id) const
    {
        assert(id < _m_idMap.size());
        assert(_m_idMap[id]->second == id);
        return _m_idMap[id]->first;
    }

private:
    std::map<T, size_t> _m_map;
    std::vector<std::map<T, size_t>::const_iterator> _m_idMap;
};

#endif
