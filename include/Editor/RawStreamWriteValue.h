// Scalar writing shared by both editors. Include it after the editor's own
// TRawOStream is defined. The value is copied into short-lived storage
// before it is passed to the stream's reference-taking operator.
#ifndef HOMM3_EDITOR_RAWSTREAM_WRITE_VALUE_H
#define HOMM3_EDITOR_RAWSTREAM_WRITE_VALUE_H

template <class T>
inline void writeValue(TRawOStream& stream, T value)
{
    stream << value;
}

#endif  /* HOMM3_EDITOR_RAWSTREAM_WRITE_VALUE_H */
