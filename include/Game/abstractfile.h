#ifndef HOMM3_ABSTRACTFILE_H
#define HOMM3_ABSTRACTFILE_H

// The caller supplies the buffer. Both operations return the number
// of bytes transferred.
//
// Evidence: The vtable at 0x63dac0 has three slots. The gzip and network
// destructors at 0x4d6d60 and 0x512b00 inline the first. SoD confirms
// unsigned int for the byte counts on all five adapters.
class TAbstractFile {
public:
    virtual ~TAbstractFile() {}
    virtual unsigned int read(void* data, unsigned int size) = 0;
    virtual unsigned int write(const void* data, unsigned int size) = 0;
};

#endif  /* HOMM3_ABSTRACTFILE_H */
