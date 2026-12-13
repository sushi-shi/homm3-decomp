#ifndef HOMM3_MAP_IO_H
#define HOMM3_MAP_IO_H

#include "va.h"
#include "abstractfile.h"
#include <bitset>
#include <algorithm>
#include <string>

// Decode into an existing mask; the stream reader below owns its returned
// value and packed buffer. Both loops are expanded in the Mac callers.
template <size_t N>
inline void decodePackedBits(const unsigned char* packed, std::bitset<N>& result)
{
    for (unsigned int index = 0; index < N; ++index) {
        result[index] = (packed[index >> 3] & (1 << (index & 7))) != 0;
    }
}

// Complete's map and campaign readers deserialize packed planes through a
// returned bitset temporary. The source name and header location are inferred.
// Mac hero::load (-O1, 0xf3400..0xf3478) expands this reader and its decode
// loop, leaving the bitset<48>::set call: the reader is inline and owns the
// loop directly. An out-of-line reader leaves a readPackedBits call, and a
// nested decodePackedBits leaves that call instead of set. The owned loop
// takes VC6 hero::load 94.92 -> 100%, NewSMapHeader::Read 94.09 -> 97.03%,
// game::LoadMap 85.03 -> 88.60% and ScenarioStruct::read 84.44 -> 89.67%;
// the inline keyword alone is VC6 byte-flat.
// Probe (2026-10-08): result.set(index, bit) in the loop lifts LoadMap
// 88.60 -> 93.14 but drops NewSMapHeader::Read/load, ScenarioStruct::read
// and hero::load and leaves four retained set/reference bodies unemitted.
// The /Od SoD 3.1 bodies (0x4fce00, 0x4fcec0, 0x4fcf80 for ScenarioStruct::
// read) take the bit as index % 8; byte-flat at /O2 in every reader.
template <size_t N>
inline std::bitset<N> readPackedBits(TAbstractFile* infile)
{
    std::bitset<N> result;
    unsigned char packed[(N + 7) / 8];
    infile->read(packed, sizeof(packed));
    for (unsigned int index = 0; index < N; ++index)
        result[index] = (packed[index >> 3] & (1 << (index % 8))) != 0;
    return result;
}

// The same LSB-first writer expands in playerData::save (Mac 0xcd1f0)
// and hero::save (Mac 0xf3d84). Cross-TU use owns this shared header body.
// Scalar output uses the canonical writeValue in abstractfile.h. The retained
// editor writers at 0x4aed89..0x4af09b own their packed
// bytes, checked bit tests and stream write, then return whether the complete
// byte count was written. Loki's writeBitset independently keeps these three
// operations in one helper. The former separate encoder had no native claim
// or independent caller and incorrectly split that operation. All six editor
// instances match retail with the counted zero fill also expanded by Mac.
// Mac writeMapHeader expands all six writers (each test loop followed by
// the stream write) where an out-of-line template is called: the writer is
// inline as well. With it the Mac candidate's call stream equals retail's;
// VC6 is byte-flat in all six including units and the editor.
// Evidence: the SoD 3.1 /Od game calls this writer from playerData::save
// (0x562160), game::Save and NewSMapHeader::Save (0x562850), hero::save
// (0x57fcd0) and its RMG header writer (0x62b770..0x62bcf0). Those bodies
// return bool (sete, mov al) and take the bit as index % 8; byte-equal at
// /Od /ZI, retail and the editor's six bodies unchanged.
template <size_t N>
inline bool writePackedBits(TAbstractFile* outfile, const std::bitset<N>& bits)
{
    unsigned char packed[(N + 7) / 8];
    std::fill_n(packed, sizeof(packed), 0);
    for (unsigned int index = 0; index < N; ++index) {
        if (bits[index])
            packed[index >> 3] |= 1 << (index % 8);
    }
    return outfile->write(packed, sizeof(packed)) == sizeof(packed);
}

// The length-prefixed string reader shared by the hero, map, quest and
// campaign readers. The returned string's hidden pointer takes ECX and infile
// takes EDX, as hero::load's call proves. The semantic name is provisional;
// no Dreamcast symbol covers it. The body is the unoptimized SoD 3.1 game's
// (0x4ef6b0, byte for byte at /ZI): the length is the one running count, and
// each chunk's size is a conditional expression into a loop-scope local
// beside the chunk. Mac 0x93f80 decodes the word with lwbrx straight after
// the read.
// It is an inline header function: its /Od copy is the COMDAT emitted after
// its first referencing function (MapTextStruct::read, 0x4ef5e0) and before
// the readValue<int> it references in turn, and retail's out-of-line copy
// is customcampaign.obj's (the first in link order). Every caller still
// calls it, but /Ob2 budget-tests and charges its body at each site:
// ScenarioStruct::read's option constructors and type_quest's string
// cleanups take retail's inline decisions only with that charge.
VA(0x00485d90, 0x1BB)
MAC_ADDRESS(0x093f48, 0xe8)  // anchor-caller(ScenarioStruct::Read +0x2b), retail-only
inline std::string readLengthPrefixedString(TAbstractFile* infile)
{
    unsigned int remaining = readLittleEndianValue<unsigned int>(infile);
    std::string text;
    text.resize(remaining);
    std::string::iterator dest = text.begin();
    while (remaining > 0) {
        char chunk[512];
        unsigned int count = remaining < sizeof(chunk) ? remaining : sizeof(chunk);
        infile->read(chunk, count);
        std::copy(chunk, chunk + count, dest);
        dest += count;
        remaining -= count;
    }
    return text;
}

#endif
