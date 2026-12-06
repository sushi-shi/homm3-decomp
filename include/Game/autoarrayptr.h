#ifndef HOMM3_AUTOARRAYPTR_H
#define HOMM3_AUTOARRAYPTR_H

template<class T>
class TAutoArrayPtr {
public:
    typedef T element_type;

    // The destructor has no such specification.
    TAutoArrayPtr(T* ptr = NULL) throw() : _m_bOwns(ptr != NULL), _m_ptr(ptr) {}
    // Current consumers construct directly from pointers.
    TAutoArrayPtr(const TAutoArrayPtr& rhs);

    ~TAutoArrayPtr() { if (_m_bOwns) delete [] _m_ptr; }

    // An empty exception specification, the self-assignment test and
    // release().
    TAutoArrayPtr& operator=(const TAutoArrayPtr& rhs) throw()
    {
        if (this != &rhs) {
            if (_m_ptr != rhs._m_ptr) {
                if (_m_bOwns)
                    delete [] _m_ptr;
                _m_bOwns = rhs._m_bOwns;
            } else if (rhs._m_bOwns) {
                _m_bOwns = 1;
            }
            _m_ptr = rhs.release();
        }
        return *this;
    }

    T* get() const throw() { return _m_ptr; }

    T* release() const throw() { _m_bOwns = 0; return _m_ptr; }

private:
    mutable unsigned char _m_bOwns;
    T* _m_ptr;
};

#endif
