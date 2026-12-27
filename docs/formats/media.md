# Sounds, music, cinematics and force feedback

[Format index](README.md) | [SND and VID directories](archives.md#snd-and-vid)

The archive reader locates the bytes. A playback library interprets
them. The distinction matters when extracting a clip, replacing a sound
or looking for the right reader. Here are the file envelopes and the
last operation the game performs on each one.

```text
   loose file or SND span  -> whole sample in memory -> Miles sample
   MP3 path                -> open stream            -> Miles stream
   VID directory offset    -> seek archive handle    -> Smacker or Bink
   loose IFR or LOD member -> project in memory      -> Immersion
```

## WAV and 82M

[GetSample](../../src/ResourceManager/resourcemanager.cpp) tries a
loose file by name. Archive lookup drops the part beginning with the
first period and compares the remaining name without regard to case.
A request ending in `.82m` can therefore find the same sound as a
request ending in `.wav`. A missing sample can fall back to
`default.wav`.

[The sound manager](../../src/Game/soundmgr.cpp) passes the complete
sample to `AIL_set_sample_file`. The [installed SND survey](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/formats/resource-format-matrix.md)
found RIFF members. For a RIFF WAVE sample, walk chunks from byte 12.

```text
   byte 0    "RIFF"   size:u32   "WAVE"
       12    chunk ID[4]   n:u32   data[n]   [pad if n is odd]
       ...   repeat to 8 + size

   "fmt "    format:u16    channels:u16   samples per second:u32
             bytes per second:u32   block alignment:u16
             bits per sample:u16    [additional format bytes]
   "data"    encoded sample bytes
```

The space in `fmt ` is part of the four-byte ID. A chunk beginning at
12 with 17 data bytes puts the next header at 12 + 8 + 17 + 1 = 38.
A WAV can have chunks between the format and the sample data. Reading
the first 44 bytes as a fixed header would miss them. For PCM,
block alignment gives the byte width of one frame across all channels.

## MP3

```text
   music selection  ->  stem  ->  mp3\<stem>.mp3
                                     |
                                     +--> AIL_open_stream
```

The sound manager opens a path. There is no game directory entry,
sample header or game-specific byte prefix on the stream. Miles handles
any tags, compressed frames, seeking and playback. The music index
in a [campaign](campaigns.md#header) selects a name before this step.

## XMI

The original assets also contain extended MIDI. The
[container reader](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/tools/homm3-resource/src/iff.rs)
describes the IFF form below. This is a way to locate tracks on disc.
The Complete MP3 path above opens a different format.

```text
   IFF chunk   ID[4]   n:u32 BE   data[n]   [pad if n is odd]

   FORM   "XDIR"
     INFO       track count:u16 LE
   CAT    "XMID"
     FORM   "XMID"                        once per track
       [TIMB   timbre data]
       EVNT    event bytes
       [other chunks]
```

`CAT ` has a trailing space. The four-byte container type counts toward
its data length. Lengths use big-endian byte order, while the two bytes
inside INFO are little-endian. For one track the first chunk is

```text
   46 4F 52 4D  00 00 00 0E  58 44 49 52  49 4E 46 4F  00 00 00 02  01 00
      FORM         14           XDIR         INFO         2          1
```

Each track has one EVNT chunk. Its payload is input to the music
system. A chunk length tells you where the next chunk begins.

## SMK and BIK

[Smacker](../../src/Game/smackmgr.cpp) appends `.smk` and
[Bink](../../src/Game/binkmanager.cpp) appends `.bik`. Both compare
the complete name against VID directory entries, seek to the selected
offset and hand the open handle to the corresponding library. Unlike a
sound request, the extension participates in this lookup.

```text
   selected VID member
      | signature[4] | codec header and frames ... | next member or EOF
      ^                                           ^
      directory offset                            extent for extraction

      53 4D 4B 32   SMK2     Smacker
      42 49 4B 62   BIKb     Bink
      42 49 4B 69   BIKi     Bink
```

These signatures occur in the installed archives. Use the directory
to find the span. For example, the Bink search in the AB installation
tries the expansion archive first. Complete checks installed video,
then the disc if present, then the expansion archive. A duplicate name
can select a different occurrence depending on the installation.

## IFR

The original's force feedback initialization loads a single project. It
reads a loose file to EOF or uses the expanded byte count of the archive
member. New World has no force feedback and does not read this file.

```text
   data\H3Shad.ifr   found  -----+
       |                         |
       +-- missing -> bitmap LOD +--> LoadProjectFromMemory
                                           |
                                     CreateEffect(name)
```

The surveyed project occupies 36158 bytes. That is an observation about
one file. The game has no fixed IFR record length and parses no effect
directory of its own. Immersion owns the internal project format.
