// abstractfile.h - the common three-slot game stream interface.
#ifndef HOMM3_ABSTRACTFILE_H
#define HOMM3_ABSTRACTFILE_H

class TAbstractFile {
public:
    virtual ~TAbstractFile() {}
    virtual int read(void* data, int size) = 0;
    virtual int write(const void* data, int size) = 0;
};

// Complete native serialization: the output-reference overload reads one
// scalar into caller-owned storage and preserves the actual int byte count,
// including short reads and errors. The existing value reader owns its local
// and intentionally discards that count.
template <class T>
inline int writeValue(TAbstractFile* outfile, T value)
{
    return outfile->write(&value, sizeof(value));
}

// Caller-owned scalar storage: saveString's writer passes its length slot
// directly, so the later length tests reload that same local.
template <class T>
int writeScalar(TAbstractFile* outfile, T& value)
{
    return writeValue<T&>(outfile, value);
}

// A range preserves the actual byte count and the caller's guards.
template <class T, class Count>
int readValues(TAbstractFile* infile, T* values, Count count)
{
    return infile->read(values, count * sizeof(T));
}

template <class T>
inline int readValue(TAbstractFile* infile, T& value)
{
    return infile->read(&value, sizeof(value));
}

// The value readers call the stream directly.
template <class T>
inline T readValue(TAbstractFile* infile)
{
    T value;
    infile->read(&value, sizeof(value));
    return value;
}

// Map records encode integer scalars little endian. The scalar helper still
// owns the read/count contract.
template <class T>
inline int readLittleEndianValue(TAbstractFile* infile, T& value)
{
    int count = readValue(infile, value);
    return count;
}

// Value readers intentionally discard the byte count, like readValue<T>.
template <class T>
inline T readLittleEndianValue(TAbstractFile* infile)
{
    T value;
    infile->read(&value, sizeof(value));
    return value;
}

// RMG object and campaign writers encode a fresh wire value with a reversed
// store, then write that slot directly.
template <class T>
inline int writeLittleEndianCopy(TAbstractFile* outfile, T value)
{
    return outfile->write(&value, sizeof(value));
}

// Windows passes the caller slot.
template <class T>
inline int writeLittleEndianValue(TAbstractFile* outfile, const T& value)
{
    return writeScalar(outfile, value);
}

#endif
