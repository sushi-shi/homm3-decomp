#ifndef HOMM3_ABSTRACTFILE_H
#define HOMM3_ABSTRACTFILE_H

// The caller supplies the buffer. Both operations return the number
// of bytes transferred.
class TAbstractFile {
public:
    virtual ~TAbstractFile() {}
    virtual unsigned int read(void* data, unsigned int size) = 0;
    virtual unsigned int write(const void* data, unsigned int size) = 0;
};

#endif
