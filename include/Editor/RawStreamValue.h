// SoD 3.1 raw string lengths. Include after the input stream definition.
#ifndef HOMM3_EDITOR_RAWSTREAM_VALUE_H
#define HOMM3_EDITOR_RAWSTREAM_VALUE_H

// The map stores a long. The game converts between that width and
// the string's size type through two separate helpers (0x5ce180 and
// 0x5ce2e0). Both leave error handling to the stream operators.
inline int readValue(TRawIStream& stream, std::string::size_type& size)
{
    long value;
    stream >> value;
    size = value;
    return 0;
}

#endif  /* HOMM3_EDITOR_RAWSTREAM_VALUE_H */
