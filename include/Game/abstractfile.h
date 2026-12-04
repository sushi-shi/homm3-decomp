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
    // t_memory_file::~t_memory_file (0x512b00). Their constructor cleanups
    // also emit it out of line, identical in bytes AND vftable relocation
    // to the implicit stream/resource-adapter destructors folded at
    // 0x487e00. A retained copy therefore does not imply an ordinary
    // declaration. Defined only in customcampaign.cpp, it would be called by
    // the two derived destructors instead.
    virtual ~TAbstractFile() {}
    virtual int read(void* data, int size) = 0;
    virtual int write(const void* data, int size) = 0;
};

// TODO: sweep the codebase for hand-rolled scalar read/write patterns and
// route them through these helpers. The shape to look for is a local staging
// scalar whose address is handed straight to read()/write() - e.g.
// `charBuffer = m_owner; outfile->write(&charBuffer, sizeof(charBuffer));` or
// the same with a braced scope per field. hero::save has 49 scalar helper
// calls and eleven direct buffer writes. The helper lifetimes reproduce
// retail's 0x8 frame; the earlier function-scope staging buffers used 0x1c.
// This is an inferred interface, not a recovered template declaration.
// The rmg record writers (78 braced fields) and the seer-hut quest writers
// (7) were such braced scopes: each is byte-identical as a writeValue call,
// where merely dropping the braces moves bytes.
// town::save, SavedGameHeader::Save, and the NewSMapHeader and mapcell
// readers still stage by hand, and several of them sit below 100%
// on frame-size residuals. Check each against its own retail bytes before
// converting - a staging local that is genuinely two distinct variables
// (town::load and town::save each need a SECOND char local for the position
// and dock fields) must stay two.

// Complete native serialization: the output-reference overload
// reads one native scalar into caller-owned storage and preserves the actual
// int byte count, including short reads and errors. The existing value reader
// owns its local and intentionally discards that count. This inferred API
// adds no virtual slot or conversion and claims no Dreamcast declaration.
// Its writing pair, absent until now. The value is taken BY VALUE on purpose:
// the parameter is the stack temp whose address Write() receives, so the
// PARAMETER's type - not the member's - fixes the width, which is what makes a
// record's write widths independent of its member widths. Inlined at every
// call, the instantiations reuse frame slots in hero::save. Dreamcast's
// per-width locals and nested scopes support short staging lifetimes, but
// do not distinguish a template from other original source spellings.
// Inline like the readers above, for the same reason: CodeWarrior -O1 expands
// only inline functions, and Mac's record writers (type_random_artifact::write
// 0x00533500 is byte-exact) stage each scalar in place with no writer call.
// Out of line, CodeWarrior keeps a call per field and the pair cannot be
// compared. VC6 /Ob2 output is unchanged in all eight units that use it.
template <class T>
inline int writeValue(TAbstractFile* outfile, T value)
{
    return outfile->write(&value, sizeof(value));
}

// Caller-owned scalar storage: saveString's retail writer passes its length
// slot directly, so the later length tests reload that same local.
template <class T>
int writeScalar(TAbstractFile* outfile, T& value)
{
    return writeValue<T&>(outfile, value);
}

// A native range preserves the actual byte count and the caller's guards.
// Deducing Count retains each serialized count's signed source type: char for
// black markets and short for vectors. This interface is inferred; it adds no
// stream virtual or special case.
template <class T, class Count>
int readValues(TAbstractFile* infile, T* values, Count count)
{
    return infile->read(values, count * sizeof(T));
}

// Mac TSeerHut::read 0x16aae8 (and the other native readers) expands each
// scalar read into the TAbstractFile virtual call; CodeWarrior -O1 only does
// that for inline functions, so these readers are inline (VC6 /Ob2 output is
// unchanged). Out of line, CW keeps 18 reader calls retail lacks.
template <class T>
inline int readValue(TAbstractFile* infile, T& value)
{
    return infile->read(&value, sizeof(value));
}

// The value readers call the stream directly. Mac type_quest::load/loadFromMap
// (0x164178/0x1642ac) give each read one local, byte-reverse it straight into
// the member and keep no copy slot; nesting the reference reader adds both.
template <class T>
inline T readValue(TAbstractFile* infile)
{
    T value;
    infile->read(&value, sizeof(value));
    return value;
}


// Map records encode integer scalars little endian. The native scalar helper
// still owns the read/count contract; PowerPC decodes the same caller slot.
// Mac readMapObjects 0x1272bc..0x1272f0 reads four bytes and then uses lwbrx.
template <class T>
inline int readLittleEndianValue(TAbstractFile* infile, T& value)
{
    int count = readValue(infile, value);
#if defined(__POWERPC__)
    // Retail tests the byte count before loading the complete scalar.
    if (count >= sizeof(value)) {
        if (sizeof(T) == sizeof(unsigned short))
            value = static_cast<T>(__lhbrx(&value, 0));
        else if (sizeof(T) == sizeof(unsigned long))
            value = static_cast<T>(__lwbrx(&value, 0));
    }
#endif
    return count;
}

// Value readers intentionally discard the native byte count, like readValue<T>.
// Mac quest load/loadFromMap decode their deadline immediately after read;
// neither native caller tests the count before lwbrx.
template <class T>
inline T readLittleEndianValue(TAbstractFile* infile)
{
    T value;
    infile->read(&value, sizeof(value));
#if defined(__POWERPC__)
    if (sizeof(T) == sizeof(unsigned short))
        return static_cast<T>(__lhbrx(&value, 0));
    else if (sizeof(T) == sizeof(unsigned long))
        return static_cast<T>(__lwbrx(&value, 0));
#endif
    return value;
}

// RMG object and campaign writers encode a fresh wire value with a reversed
// store (Mac 0x231a34, 0x250028, 0x099734), then write that slot directly.
template <class T>
inline int writeLittleEndianCopy(TAbstractFile* outfile, T value)
{
#if defined(__POWERPC__)
    if (sizeof(T) == sizeof(unsigned short))
        __sthbrx(value, &value, 0);
    else if (sizeof(T) == sizeof(unsigned long))
        __stwbrx(value, &value, 0);
#endif
    return outfile->write(&value, sizeof(value));
}

// Mac saveString 0xced70..0xced8c encodes an owned short while retaining the
// original length for its later checks. Windows passes the caller slot.
// Mac writeMapHeader expands its scalar writes, e.g. 0x24e840 and 0x24edd8.
// CodeWarrior -O2 retains calls to the ordinary template at those sites.
template <class T>
inline int writeLittleEndianValue(TAbstractFile* outfile, const T& value)
{
#if defined(__POWERPC__)
    T encoded = value;
    if (sizeof(T) == sizeof(unsigned short))
        encoded = static_cast<T>(__lhbrx(&encoded, 0));
    else if (sizeof(T) == sizeof(unsigned long))
        encoded = static_cast<T>(__lwbrx(&encoded, 0));
    return writeValue(outfile, encoded);
#else
    return writeScalar(outfile, value);
#endif
}

#endif  /* HOMM3_ABSTRACTFILE_H */
