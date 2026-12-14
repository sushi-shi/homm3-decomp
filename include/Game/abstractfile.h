// abstractfile.h - the common three-slot game stream interface.
#ifndef HOMM3_ABSTRACTFILE_H
#define HOMM3_ABSTRACTFILE_H

// Retail's vtable at 0x63dac0 names slot 0 as the deleting destructor;
// virtual calls use slot 1 to read and slot 2 to write (this in ECX,
// (buffer, size) on the stack). Keep that three-slot ABI canonical for every
// consumer rather than substituting an opaque pure-virtual placeholder.
class TAbstractFile {
public:
    // Retail expands this body in TGzFile::~TGzFile (0x4d6d60) and
    // t_net_file::~t_net_file (0x512b00). Their constructor cleanups
    // also emit it out of line, identical in bytes AND vftable relocation
    // to the implicit stream/resource-adapter destructors folded at
    // 0x487e00. A retained copy therefore does not imply an ordinary
    // declaration. Defined only in customcampaign.cpp, it would be called by
    // the two derived destructors instead.
    virtual ~TAbstractFile() {}
    virtual int read(void* data, int size) = 0;
    virtual int write(const void* data, int size) = 0;
};

// The scalar writer and reader every record's save and load goes through,
// one body per scalar type. The writer takes the value by value, so the
// parameter's type, not the member's, fixes the width written; it reports
// whether the whole value was written. The reader discards the byte count;
// a caller that tests it reads through the stream itself. Both are inline:
// CodeWarrior -O1 expands only inline functions, and Mac's record readers
// and writers expand each scalar into the stream call.
//
// Evidence: the Chinese SoD 3.1 debug build keeps one writer per type (char
// 0x4f49b0, unsigned char 0x4f49f0, short 0x4f6a80, unsigned short
// 0x4f6ac0, int 0x528430, unsigned int 0x4f4a30), each returning the
// comparison as a byte, and one reader per type (unsigned char 0x4ec750,
// short 0x4ec780, unsigned short 0x4ece50, char 0x4eddf0, int 0x4ede20,
// unsigned int 0x4ef830, float 0x56b490). Its callers that decode a
// little-endian field on the Mac call these same bodies, and the count
// tests in load_vector (0x562230) call the stream's read directly.
template <class T>
inline bool writeValue(TAbstractFile* outfile, T value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

template <class T>
inline T readValue(TAbstractFile* infile)
{
    T value;
    infile->read(&value, sizeof(value));
    return value;
}

#endif  /* HOMM3_ABSTRACTFILE_H */
