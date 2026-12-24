// Loads every asset of an installed game and fails when one does not
// come out as its file says it should. Comparing two runs of the port
// cannot find a sound that both leave out; this checks each against its
// own header, and the game's sounds against FFmpeg's decoder too.
//
//     homm3_assets sounds|movies|music|graphics /path/to/Heroes3
//     homm3_assets loud|silent mix.wav from to
//
//   sounds    .snd archives: every WAVE file decodes to the samples
//             FFmpeg gives for it, as many as its data holds, not silent;
//             for an FFmpeg that rounds ADPCM otherwise, see checkAdpcm
//   movies    .vid archives: every frame of every movie decodes, the
//             picture is not black throughout, and its sound lasts as long
//   music     mp3/: every file decodes to more than a second of sound
//   graphics  .lod archives: every picture, sprite, font and palette
//             loads through the game's own readers
//
// The second form checks a session's rendered sound between two times in
// milliseconds: that something is heard there, or nothing.
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "../../src/Platform/Hosted/Audio.h"
#include "../../src/Platform/Hosted/Host.h"
#include "../../src/Platform/Hosted/Movie.h"
#include "Platform/File.h"
#include "bitmap16.h"
#include "bitmap24.h"
#include "bitmap816.h"
#include "csprite.h"
#include "font.h"
#include "lodfile.h"
#include "palette.h"
#include "resourcemanager.h"

namespace {

i32 g_checked = 0;
i32 g_failed = 0;

void check(bool passed, const std::string& name, const char* what)
{
    if (passed)
        return;
    printf("FAIL %s: %s\n", name.c_str(), what);
    ++g_failed;
}

std::string resolved(const std::string& path)
{
    char buffer[4096];
    return platform::resolvePath(path.c_str(), buffer, sizeof(buffer)) ? buffer : "";
}

u32 little(const u8* bytes)
{
    return bytes[0] | bytes[1] << 8 | bytes[2] << 16 | static_cast<u32>(bytes[3]) << 24;
}

struct Member {
    std::string name;
    u32 offset;
    u32 size;
};

// A .snd entry is a 40-byte name, an offset and a size; a .vid entry has
// no size. A sound's name is a stem, a zero and its extension.
std::vector<Member> members(i32 file, bool sizes)
{
    std::vector<Member> list;
    u8 bytes[48];
    if (pread(file, bytes, 4, 0) != 4)
        return list;
    const u32 count = little(bytes);
    const i32 length = sizes ? 48 : 44;
    for (u32 i = 0; i < count; ++i) {
        if (pread(file, bytes, length, 4 + static_cast<off_t>(i) * length) != length)
            return std::vector<Member>();
        Member member;
        member.name = reinterpret_cast<const char*>(bytes);
        member.offset = little(bytes + 40);
        member.size = sizes ? little(bytes + 44) : 0;
        list.push_back(member);
    }
    return list;
}

template <class Check>
void eachMember(const std::string& data, const char* const (&archives)[2], bool sizes, Check one)
{
    for (const char* archive : archives) {
        const std::string path = resolved(data + "/" + archive);
        const i32 file = path.empty() ? -1 : open(path.c_str(), O_RDONLY);
        check(file >= 0, archive, "cannot open the archive");
        if (file < 0)
            continue;
        const std::vector<Member> list = members(file, sizes);
        check(!list.empty(), archive, "no members");
        for (const Member& member : list) {
            ++g_checked;
            one(file, member);
        }
        close(file);
    }
}

bool silent(const std::vector<std::int16_t>& samples)
{
    for (std::int16_t sample : samples) {
        if (sample > 64 || sample < -64)
            return false;
    }
    return true;
}

// The samples of an IMA ADPCM file (WAVE format 17), or nothing for another
// format. A code of four bits, sign and d = 0..7, moves the sample by
// about (2d + 1) / 8 of a step. The format adds up parts of the step,
// each rounded down; FFmpeg 7.1 multiplies first, and 8.1 does not:
//
//     d = 3, step 7    format   7/8 + 7/4 + 7/2 = 0 + 1 + 3 = 4
//                      FFmpeg   7 * 7 / 8                   = 6
std::vector<std::int16_t> adpcmSamples(const std::vector<u8>& file, bool multiply)
{
    std::vector<i32> steps;
    for (i32 step : { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
                      50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
                      253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
                      1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
                      3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
                      11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
                      32767 })
        steps.push_back(step);
    std::vector<std::int16_t> samples;
    std::size_t channels = 0;
    std::size_t block = 0;
    for (std::size_t at = 12; at + 8 <= file.size();) {
        const u8* body = &file[at] + 8;
        const std::size_t length = std::min<std::size_t>(little(&file[at + 4]), file.size() - at - 8);
        if (memcmp(&file[at], "fmt ", 4) == 0 && length >= 16) {
            if (body[0] != 17)
                return samples;
            channels = body[2];
            block = body[12] | body[13] << 8;
        } else if (memcmp(&file[at], "data", 4) == 0) {
            const std::size_t word = 4 * channels;
            for (std::size_t start = 0; word && start + word <= length; start += block) {
                const std::size_t words = std::min(block, length - start) / word;
                const std::size_t first = samples.size();
                samples.resize(first + (1 + (words - 1) * 8) * channels);
                for (std::size_t channel = 0; channel < channels; ++channel) {
                    const u8* head = body + start + 4 * channel;
                    i32 sample = static_cast<std::int16_t>(head[0] | head[1] << 8);
                    i32 index = head[2];
                    samples[first + channel] = static_cast<std::int16_t>(sample);
                    for (std::size_t i = 0; i < (words - 1) * 8; ++i) {
                        const i32 byte = head[word * (1 + i / 8) + i % 8 / 2];
                        const i32 code = i % 2 ? byte >> 4 : byte & 15;
                        const i32 d = code & 7;
                        const i32 step = steps[static_cast<std::size_t>(index)];
                        const i32 move = multiply ? (2 * d + 1) * step / 8
                            : step / 8 + (d & 1) * (step / 4) + (d >> 1 & 1) * (step / 2)
                                + (d >> 2) * step;
                        sample = std::max(-32768, std::min(32767, code & 8 ? sample - move : sample + move));
                        index = std::max(0, std::min(88, index + (d < 4 ? -1 : 2 * (d - 3))));
                        samples[first + (1 + i) * channels + channel] = static_cast<std::int16_t>(sample);
                    }
                }
            }
            return samples;
        }
        at += 8 + length + (length & 1);
    }
    return samples;
}

i32 g_otherRounding = 0;

// Whether two decoders that differ do so by FFmpeg's rounding alone: ours
// gives the format's samples, and FFmpeg's are those of the same codes
// multiplied first.
bool checkAdpcm(const std::vector<u8>& file, const std::vector<std::int16_t>& ours,
                const std::vector<std::int16_t>& ffmpeg)
{
    const std::vector<std::int16_t> multiplied = adpcmSamples(file, true);
    const std::size_t shared = std::min(multiplied.size(), ffmpeg.size());
    if (!shared || ours != adpcmSamples(file, false)
        || !std::equal(multiplied.begin(), multiplied.begin() + static_cast<i32>(shared),
                       ffmpeg.begin()))
        return false;
    ++g_otherRounding;
    return true;
}

void checkSound(i32 file, const Member& member)
{
    std::vector<u8> bytes(member.size);
    if (pread(file, bytes.data(), bytes.size(), member.offset)
        != static_cast<ssize_t>(bytes.size())) {
        check(false, member.name, "the archive is short");
        return;
    }
    platform::audio::SoundPointer sound = platform::audio::decodeWave(bytes.data(), bytes.size());
    check(sound != nullptr, member.name, "does not decode");
    if (!sound)
        return;
    check(!silent(sound->samples), member.name, "is silent");

    char path[] = "/tmp/homm3-sound-XXXXXX";
    const i32 copy = mkstemp(path);
    if (copy < 0 || write(copy, bytes.data(), bytes.size()) != static_cast<ssize_t>(bytes.size())) {
        check(false, member.name, "cannot write its copy for FFmpeg");
        return;
    }
    close(copy);
    platform::audio::SoundPointer other = platform::audio::decodeFile(path);
    unlink(path);
    check(other != nullptr, member.name, "FFmpeg does not decode it");
    if (!other)
        return;
    check(sound->rate == other->rate && sound->channels == other->channels, member.name,
          "its rate or channels differ from FFmpeg's");
    // The last block may be cut short; both decoders take what is there.
    const std::size_t shared = std::min(sound->samples.size(), other->samples.size());
    const std::size_t longer = std::max(sound->samples.size(), other->samples.size());
    check(longer - shared <= 2048, member.name, "its length differs from FFmpeg's");
    check(std::equal(sound->samples.begin(), sound->samples.begin() + static_cast<i32>(shared),
                     other->samples.begin())
              || checkAdpcm(bytes, sound->samples, other->samples),
          member.name, "its samples differ from FFmpeg's");
}

i32 g_silentMovies = 0;

void checkMovie(i32 file, const Member& member)
{
    char kind[4] = {};
    if (pread(file, kind, 3, member.offset) != 3 || lseek(file, member.offset, SEEK_SET) < 0) {
        check(false, member.name, "the archive is short");
        return;
    }
    std::unique_ptr<platform::movie::Movie> movie = platform::movie::open(
        file, strcmp(kind, "SMK") == 0 ? platform::movie::Format::Smacker
                                       : platform::movie::Format::Bink);
    check(movie != nullptr, member.name, "does not open");
    if (!movie)
        return;
    const platform::movie::Info& info = movie->info();
    std::vector<std::uint16_t> picture(static_cast<std::size_t>(info.width) * info.height);
    check(!picture.empty() && info.frames > 0, member.name, "has no picture");
    bool lit = false;
    for (i32 frame = 0; frame < info.frames; ++frame) {
        if (!movie->decode(frame)) {
            check(false, member.name, "a frame does not decode");
            break;
        }
        if (!lit && (frame % 8 == 0 || frame + 1 == info.frames)) {
            movie->copyTo(picture.data(), info.width * 2, info.width, info.height, 0, 0);
            for (std::uint16_t pixel : picture)
                lit = lit || pixel != 0;
        }
    }
    check(lit, member.name, "is black throughout");
    const platform::movie::Audio& audio = movie->audio();
    // Bink counts its sound tracks at byte 40; Smacker flags the first of
    // its seven in the top bits of the word at byte 72.
    u8 track[4] = {};
    const bool bink = strcmp(kind, "BIK") == 0;
    check(pread(file, track, 4, member.offset + (bink ? 40 : 72)) == 4, member.name, "is short");
    const bool declared = bink ? little(track) != 0 : (little(track) & 0x40000000u) != 0;
    check(declared == !audio.samples.empty(), member.name,
          "has sound where its header has none, or none where it has");
    if (audio.samples.empty()) {
        ++g_silentMovies;
        return;
    }
    // The sound as the game plays it is the whole one, then silence.
    platform::audio::SoundPointer played = movie->sound();
    check(played && played->rate == audio.rate && played->channels == audio.channels, member.name,
          "its sound opens with another rate or number of channels");
    if (played) {
        std::unique_ptr<platform::audio::Reader> reader = played->encoded->reader();
        const std::size_t channels = static_cast<std::size_t>(audio.channels);
        const std::size_t frames = audio.samples.size() / channels;
        bool same = played->frames() >= frames;
        for (std::size_t frame = 0; same && frame < frames; ++frame)
            same = memcmp(reader->frame(frame), &audio.samples[frame * channels], 2 * channels) == 0;
        check(same, member.name, "its sound plays different from its file");
    }
    const double seconds = static_cast<double>(audio.samples.size()) / audio.channels / audio.rate;
    const double picturesSeconds = info.frames * (info.frameMicroseconds / 1e6);
    if (seconds < picturesSeconds - 1.5 || seconds > picturesSeconds + 1.5) {
        printf("  %s: %.1f s of sound, %.1f s of pictures\n", member.name.c_str(), seconds,
               picturesSeconds);
        check(false, member.name, "its sound and pictures differ in length");
    }
}

// The music as the game plays it, frame by frame, against the file decoded
// whole; then from places within it, as when a track is taken up again.
// The player rounds each sample to the nearest number. FFmpeg's converter,
// which makes the whole file's, rounds otherwise in its code for ARM64, so
// they may be one step apart.
void checkMp3(const std::string& path, const std::string& name, const platform::audio::Sound& whole)
{
    platform::audio::SoundPointer music = platform::audio::openMp3(path.c_str());
    check(music != nullptr, name, "does not open");
    if (!music)
        return;
    check(music->frames() == whole.frames() && music->rate == whole.rate
              && music->channels == whole.channels,
          name, "its length, rate or channels differ from the whole file's");
    const std::size_t frames = std::min(music->frames(), whole.frames());
    const std::size_t channels = static_cast<std::size_t>(whole.channels);
    std::unique_ptr<platform::audio::Reader> reader = music->encoded->reader();
    auto same = [&](std::size_t from, std::size_t until) {
        for (std::size_t frame = from; frame < std::min(until, frames); ++frame) {
            const std::int16_t* played = reader->frame(frame);
            for (std::size_t channel = 0; channel < channels; ++channel) {
                if (std::abs(played[channel] - whole.samples[frame * channels + channel]) > 1) {
                    printf("  %s: frame %zu of %zu\n", name.c_str(), frame, frames);
                    return false;
                }
            }
        }
        return true;
    };
    check(same(0, frames), name, "sounds different from the whole file");
    for (i32 part = 7; part >= 0; --part)
        check(same(frames / 8 * part + 100, frames / 8 * part + 5000), name,
              "sounds different when taken up within");
}

void checkMusic(const std::string& root)
{
    const std::string folder = resolved(root + "/mp3");
    DIR* listing = folder.empty() ? nullptr : opendir(folder.c_str());
    check(listing != nullptr, "mp3", "no such folder");
    while (const dirent* entry = listing ? readdir(listing) : nullptr) {
        const std::string name = entry->d_name;
        if (name.size() < 4 || strcasecmp(name.c_str() + name.size() - 4, ".mp3") != 0)
            continue;
        ++g_checked;
        platform::audio::SoundPointer sound =
            platform::audio::decodeFile((folder + "/" + name).c_str());
        check(sound && sound->frames() > static_cast<std::size_t>(sound->rate), name,
              "does not decode to a second of sound");
        check(sound && !silent(sound->samples), name, "is silent");
        if (sound)
            checkMp3(folder + "/" + name, name, *sound);
    }
    if (listing)
        closedir(listing);
}

void checkPicture(LODFile& archive, LODEntry& entry)
{
    // A picture starts with its size in bytes, width and height; one with
    // three bytes a pixel has no palette.
    i32 header[3] = {};
    if (!archive.pointAt(entry.name) || entry.size < static_cast<i32>(sizeof(header))) {
        check(false, entry.name, "is no picture");
        return;
    }
    std::vector<u8> bytes(static_cast<std::size_t>(entry.size));
    archive.read(bytes.data(), entry.size);
    memcpy(header, bytes.data(), sizeof(header));
    if (header[0] == header[1] * header[2] * 3) {
        Bitmap16Bit* picture = ResourceManager::GetBitmap16(entry.name);
        check(picture && picture->GetWidth() == header[1] && picture->GetHeight() == header[2]
                  && picture->GetMap(0, 0),
              entry.name, "does not load in its size");
        ResourceManager::Dispose(picture);
    } else {
        Bitmap816* picture = ResourceManager::GetBitmap816(entry.name);
        check(picture && picture->GetWidth() == header[1] && picture->GetHeight() == header[2]
                  && picture->GetMap(0, 0),
              entry.name, "does not load in its size");
        ResourceManager::Dispose(picture);
    }
}

void checkGraphics(const std::string& data)
{
    ResourceManager::SetPath((data + "/").c_str());
    ResourceManager::SetPixelFormat(0xf800, 0x07e0, 0x001f);
    ResourceManager::t_open_errors error = ResourceManager::openErrorGeneric;
    if (!ResourceManager::Open(true, true, &error)) {
        check(false, data, "the resource manager does not open");
        return;
    }
    i32 kinds[4] = {};
    for (const char* name : { "h3bitmap.lod", "h3ab_bmp.lod", "h3sprite.lod", "h3ab_spr.lod" }) {
        std::unique_ptr<LODFile> archive(new LODFile);
        if (archive->open(resolved(data + "/" + name).c_str(), 1) != 0) {
            check(false, name, "cannot open the archive");
            continue;
        }
        for (LODEntry& entry : archive->subindex) {
            const char* dot = strrchr(entry.name, '.');
            const std::string kind = dot ? dot : "";
            if (strcasecmp(kind.c_str(), ".pcx") == 0) {
                ++kinds[0];
                checkPicture(*archive, entry);
            } else if (strcasecmp(kind.c_str(), ".def") == 0) {
                ++kinds[1];
                CSprite* sprite = ResourceManager::GetSprite(entry.name);
                i32 frames = 0;
                for (i32 i = 0; sprite && i < sprite->GetNumSeqs(); ++i)
                    frames += sprite->GetNumFrames(i);
                check(sprite && sprite->GetWidth() > 0 && sprite->GetHeight() > 0 && frames > 0,
                      entry.name, "loads no frames");
                ResourceManager::Dispose(sprite);
            } else if (strcasecmp(kind.c_str(), ".fnt") == 0) {
                ++kinds[2];
                font* face = ResourceManager::GetFont(entry.name);
                check(face && face->fs.height > 0 && face->GetCharacterWidth('A') > 0, entry.name,
                      "has no letters");
                ResourceManager::Dispose(face);
            } else if (strcasecmp(kind.c_str(), ".pal") == 0) {
                ++kinds[3];
                TPalette16* palette = ResourceManager::GetPalette(entry.name);
                check(palette != nullptr, entry.name, "does not load");
                ResourceManager::Dispose(palette);
            }
        }
    }
    for (i32 count : kinds) {
        g_checked += count;
        check(count > 0, data, "a kind of graphics is missing altogether");
    }
    printf("%d pictures, %d sprites, %d fonts, %d palettes\n", kinds[0], kinds[1], kinds[2],
           kinds[3]);
}

}

// The mix is 16-bit stereo at 44.1 kHz after a 44-byte header.
i32 checkWave(bool loud, const char* path, i32 from, i32 to)
{
    FILE* file = fopen(path, "rb");
    if (!file) {
        printf("cannot open %s\n", path);
        return 1;
    }
    std::vector<std::int16_t> samples(static_cast<std::size_t>(to - from) * 441 / 10 * 2);
    fseek(file, 44 + from * 441 / 10 * 4, SEEK_SET);
    const std::size_t got = fread(samples.data(), 2, samples.size(), file);
    fclose(file);
    i32 peak = 0;
    std::size_t clipped = 0;
    for (std::size_t i = 0; i < got; ++i) {
        peak = std::max(peak, std::abs(static_cast<i32>(samples[i])));
        clipped += samples[i] == 32767 || samples[i] == -32768;
    }
    printf("%s %d to %d ms: peak %d, %zu of %zu samples at the limit\n", path, from, to, peak,
           clipped, got);
    if (got != samples.size())
        return 1;
    return loud ? peak < 1000 : peak != 0;
}

i32 main(i32 argc, char** argv)
{
    if (argc == 5)
        return checkWave(strcmp(argv[1], "loud") == 0, argv[2], atol(argv[3]), atol(argv[4]));
    if (argc < 3 || !argv[2][0]) {
        printf("skipped: name an installed game (HOMM3_DATA) to load its assets\n");
        return 77;
    }
    const std::string what = argv[1];
    std::string root = argv[2];
    std::string data = resolved(root + "/Data");
    if (data.empty()) {
        data = root;
        root += "/..";
    }
    static const char* const kSounds[2] = { "Heroes3.snd", "H3ab_ahd.snd" };
    static const char* const kMovies[2] = { "VIDEO.VID", "H3ab_ahd.vid" };
    if (what == "sounds")
        eachMember(data, kSounds, true, checkSound);
    else if (what == "movies")
        eachMember(data, kMovies, false, checkMovie);
    else if (what == "music")
        checkMusic(root);
    else if (what == "graphics")
        checkGraphics(data);
    check(g_checked > 0, what, "nothing was checked");
    if (g_silentMovies)
        printf("%d movies have no sound track\n", g_silentMovies);
    if (g_otherRounding)
        printf("%d sounds are the format's, which this FFmpeg rounds otherwise\n", g_otherRounding);
    printf("%s: %d checked, %d failures%s\n", what.c_str(), g_checked, g_failed,
           platform::host::reported() ? ", and the port made a report" : "");
    return g_failed || platform::host::reported() ? 1 : 0;
}
