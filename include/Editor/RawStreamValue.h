// Scalar reading shared by both editors. Include it after the editor's own
// TRawIStream is defined; the stream classes stay separate.
#ifndef HOMM3_EDITOR_RAWSTREAM_VALUE_H
#define HOMM3_EDITOR_RAWSTREAM_VALUE_H

// Return one scalar in the file's width; callers then widen or convert it.
template <class T>
inline T readValue(TRawIStream& stream)
{
    T value;
    stream >> value;
    return value;
}

#endif  /* HOMM3_EDITOR_RAWSTREAM_VALUE_H */
