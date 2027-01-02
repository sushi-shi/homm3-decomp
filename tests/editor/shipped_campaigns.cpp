#include "shipped_campaigns.h"
#include "utf8_fields.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <sstream>

#include <zlib.h>

#include "lodfile.h"
#include "text_compare.h"
#include "CampaignEditor/CampaignFile.h"
#include "Platform/File.h"

i32 g_checked = 0;
i32 g_failed = 0;

bool check(bool passed, const std::string& name, const std::string& what)
{
    ++g_checked;
    if (!passed) {
        printf("FAIL %s: %s\n", name.c_str(), what.c_str());
        ++g_failed;
    }
    return passed;
}

std::string readBytes(const utf8::Text& path)
{
    FILE* file = platform::openFile(path.c_str(), "rb");
    fseek(file, 0, SEEK_END);
    std::string data(static_cast<size_t>(ftell(file)), '\0');
    rewind(file);
    data.resize(fread(&data[0], 1, data.size(), file));
    fclose(file);
    return data;
}

void writeBytes(const utf8::Text& path, const std::string& data)
{
    FILE* file = platform::openFile(path.c_str(), "wb");
    fwrite(data.data(), 1, data.size(), file);
    fclose(file);
}

// --- the installed game ----------------------------------------------------

static const char* const g_archiveNames[] = { "H3bitmap.lod", "H3ab_bmp.lod" };

std::vector<TShippedCampaign> readShippedCampaigns(const std::string& dataFolder)
{
    std::vector<TShippedCampaign> campaigns;
    for (const char* archiveName : g_archiveNames) {
        LODFile archive;
        if (!check(archive.open(utf8::Text::fromBytes(dataFolder + archiveName), 1) == 0, archiveName, "cannot open"))
            continue;
        for (const LODEntry& entry : archive.subindex) {
            const std::string name = entry.name.c_str();
            if (name.size() < 4 || compareIgnoringCase(name.c_str() + name.size() - 4, ".h3c") != 0)
                continue;
            TShippedCampaign campaign = { std::string(archiveName) + "/" + name, std::string(entry.size, '\0') };
            archive.pointAt(entry.name);
            archive.read(&campaign.m_data[0], entry.size);
            campaigns.push_back(campaign);
        }
    }
    check(!campaigns.empty(), dataFolder, "no campaigns");
    return campaigns;
}

// loadCampaign looks a file's version up in kFileVersions, which is 3, 5 and
// 6: one for each game that the editor makes campaigns for. This is a draft
// of Neutral1.h3c, the campaign that the game plays, in version 4.
static const TRefusedCampaign g_refusedCampaigns[] = { { "H3ab_bmp.lod/Neutral.h3c", 4 } };

const TRefusedCampaign* findRefused(const std::string& name)
{
    for (const TRefusedCampaign& refused : g_refusedCampaigns) {
        if (name == refused.m_name)
            return &refused;
    }
    return NULL;
}

// --- a campaign file as the tests read it -----------------------------------

u32 numberAt(const std::string& data, size_t at)
{
    u32 number = 0;
    for (i32 i = 3; i >= 0; --i)
        number = number << 8 | static_cast<u8>(data[at + i]);
    return number;
}

// The header of ten bytes has no optional
// fields and the trailer has the CRC and the length. False if the bytes are
// anything else.
bool splitMembers(const std::string& data, std::vector<TMember>& members)
{
    size_t at = 0;
    while (at < data.size()) {
        if (data.size() - at < 18 || data.compare(at, 4, std::string("\x1f\x8b\x08\x00", 4)) != 0)
            return false;
        z_stream stream;
        memset(&stream, 0, sizeof(stream));
        stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data() + at + 10));
        stream.avail_in = data.size() - at - 10;
        if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
            return false;
        TMember member;
        i32 result = Z_OK;
        while (result == Z_OK) {
            char buffer[4096];
            stream.next_out = reinterpret_cast<Bytef*>(buffer);
            stream.avail_out = sizeof(buffer);
            result = inflate(&stream, Z_NO_FLUSH);
            member.m_plain.append(buffer, sizeof(buffer) - stream.avail_out);
        }
        const size_t size = 10 + stream.total_in + 8;
        inflateEnd(&stream);
        if (result != Z_STREAM_END || data.size() - at < size)
            return false;
        const Bytef* plain = reinterpret_cast<const Bytef*>(member.m_plain.data());
        if (numberAt(data, at + size - 8) != crc32(crc32(0, NULL, 0), plain, member.m_plain.size())
            || numberAt(data, at + size - 4) != member.m_plain.size())
            return false;
        member.m_packed = data.substr(at, size);
        members.push_back(member);
        at += size;
    }
    return true;
}

bool checkSame(const std::string& name, const std::string& original, const std::string& saved)
{
    std::vector<TMember> expected;
    std::vector<TMember> actual;
    if (!check(splitMembers(original, expected), name, "the original is not a row of gzip members")
        || !check(splitMembers(saved, actual), name, "the saved file is not a row of gzip members")
        || !check(actual.size() == expected.size(), name, "another number of members"))
        return false;
    expectUtf8Fields(expected.front().m_plain, actual.front().m_plain);
    for (size_t member = 0; member < expected.size(); ++member) {
        const std::string& left = expected[member].m_plain;
        const std::string& right = actual[member].m_plain;
        if (left != right) {
            const size_t shorter = std::min(left.size(), right.size());
            const size_t at = std::mismatch(left.begin(), left.begin() + shorter, right.begin()).first - left.begin();
            char text[160];
            snprintf(text, sizeof(text), "member %zu differs at byte %zu: %02x, saved %02x; %zu bytes, saved %zu", member,
                     at, at < left.size() ? static_cast<u8>(left[at]) : 0,
                     at < right.size() ? static_cast<u8>(right[at]) : 0, left.size(), right.size());
            return check(false, name, text);
        }
        if (member > 0 && !check(actual[member].m_packed == expected[member].m_packed, name, "a map is packed anew"))
            return false;
    }
    return check(true, name, "");
}

// --- the library ---------------------------------------------------------------

TLoadedCampaign load(const std::string& data)
{
    std::stringbuf buffer(data, std::ios::in);
    return loadCampaign(&buffer, textimport::Map::fromData(data));
}

std::string save(const TCampaign& campaign, i32 version)
{
    std::stringbuf buffer;
    saveCampaign(campaign, version, &buffer);
    return buffer.str();
}

u32 countMaps(const TCampaign& campaign)
{
    u32 count = 0;
    for (i32 scenario = 0; scenario < getNumRegions(campaign.getMapTraits()); ++scenario) {
        if (campaign.getScenario(scenario).getMap() != NULL)
            ++count;
    }
    return count;
}

std::vector<TOpenCampaign> openShippedCampaigns(const std::string& dataFolder)
{
    std::vector<TOpenCampaign> campaigns;
    for (const TShippedCampaign& shipped : readShippedCampaigns(dataFolder)) {
        if (findRefused(shipped.m_name) != NULL)
            continue;
        const TLoadedCampaign loaded = load(shipped.m_data);
        campaigns.push_back({ shipped.m_name, shipped.m_data, loaded.first, loaded.second });
    }
    return campaigns;
}
