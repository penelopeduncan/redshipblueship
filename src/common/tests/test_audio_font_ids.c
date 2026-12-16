/**
 * @file test_audio_font_ids.c
 * @brief ROM-free row AudioFontIds: sound font ids in 16 bits in both games (#1743, SoH 9308ba794; #1467 item 1,
 *        2Ship 818e7a6bb).
 *
 * Until this change both games carried a sound font id in 8 bits (SequenceData.fonts, defaultFont,
 * SequenceChannel.fontId, NotePlaybackState.fontId), with 0xFF meaning "no font". Custom fonts are numbered after
 * the game's own (38 in Ocarina of Time, 41 in Majora's Mask), so a large music pack's 218th (OoT) or 215th (MM)
 * custom font got id 255 and played silent, and later ones wrapped onto the game's own instruments.
 *
 * Included at FILE SCOPE by test_runner.cpp (compiled as C++). Every game function it calls is declared below with
 * C linkage; no game header is included (both games' z64audio.h would collide here).
 *
 * THE LEGS. Each names the production line whose loss turns it red.
 *   L1 custom font ids pass 255 (Oot/MM_AudioLoad_CustomFontId, called by both AudioLoad_Init custom-font loops).
 *   L2 a font id of 256 / 300 / 0xFFFE survives SequenceData.fonts -> defaultFont -> SequenceChannel.fontId ->
 *      NotePlaybackState.fontId in each game (a field narrowed back to u8 gives 0 / 44 / 254).
 *   L3 the "no font" value is 0xFFFF in both games and a real id of 255 is not it.
 *   L4 the streamed-track CRC64 is rebuilt from the low byte of fonts[0..7] (a memcpy of the 16-bit array reads the
 *      zero high bytes and finds no font).
 *   L7 MM's permanent cache: capacity is fonts + sequences, and the refusal bound is index < capacity.
 *   L8 SequenceData has one layout in both games (OoT returns it by value to MM).
 *   L9 a font id indexes the font map only when it is not FONT_ID_NONE and lies inside the map.
 *   L5 (resources) an XML sequence's FontIdx 300 arrives as 300 through the one shared factory, in OoT's object and
 *      through MM's by-value GetFontsForSequence; a streamed XML sequence's eight FontIdx rebuild its CRC.
 *   L6 (resources) a binary V2 sequence with numFonts 0xFFFFFFFF (2Ship's CRC form) reads its four words into
 *      fonts[0..7] byte by byte, and a plain binary sequence still reads one byte per font.
 *   L10 (resources, #1973) Ocarina of Time's GetFontsForSequence, through func_800E5E84 (the wrapper
 *      OoT_Audio_PlayFanfare calls twice before it compares the two first fonts), copies into the caller's buffer:
 *      two sequences with different first fonts come back different with both lookups alive, the same sequence
 *      comes back equal, outNumFonts is written, and an id equal to sequenceMapSize gives NULL. Upstream returned
 *      the fonts array of a local, so both lookups pointed into a dead frame and outNumFonts was never written.
 */

#include <zip.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <ship/Context.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/archive/Archive.h>
#include <ship/resource/archive/ArchiveManager.h>

#include "../test_scratch.h"

extern "C" {
// games/oot/src/code/audio_load.c
int32_t OoT_AudioLoad_FontIdInMapFor(int32_t fontId, size_t mapSize);
int32_t OoT_AudioLoad_CustomFontId(int32_t gameFontCount, int32_t customIndex);
uint64_t OoT_AudioLoad_StreamedFontCrc(const uint16_t* fonts);
uint32_t OoT_AudioLoad_FontIdStoreProbe(uint32_t id);
uint32_t OoT_AudioLoad_FontIdNone(void);
size_t OoT_AudioLoad_SequenceDataFontsLayout(size_t* outOffset, size_t* outSize);
// games/mm/src/audio/lib/load.c and heap.c
int32_t MM_AudioLoad_FontIdInMapFor(int32_t fontId, size_t mapSize);
int32_t MM_AudioLoad_CustomFontId(int32_t gameFontCount, int32_t customIndex);
uint64_t MM_AudioLoad_StreamedFontCrc(const uint16_t* fonts);
uint32_t MM_AudioLoad_FontIdStoreProbe(uint32_t id);
uint32_t MM_AudioLoad_FontIdNone(void);
size_t MM_AudioLoad_SequenceDataFontsLayout(size_t* outOffset, size_t* outSize);
size_t MM_AudioLoad_PermanentCacheCapacityFor(size_t fontMapSize, size_t seqMapSize);
int32_t MM_AudioHeap_PermanentIndexFits(int32_t index, int32_t capacity);
uint16_t* MM_AudioLoad_GetFontsForSequence(int32_t seqId, uint32_t* outNumFonts, uint16_t* buff);
extern char** gSequenceMap;
extern size_t gSequenceMapSize;
// games/oot/src/code/code_800E4FE0.c (calls OoT_AudioLoad_GetFontsForSequence) and audio_load.c
uint16_t* func_800E5E84(int32_t seqId, uint32_t* outNumFonts, uint16_t* buff);
extern char** sequenceMap;
extern size_t sequenceMapSize;
// games/oot/soh/oot_audio_font_ids_test.cpp
int OoT_AudioFontIdsTest_RegisterSequenceFactories(void);
void OoT_AudioFontIdsTest_UseCollection(int install);
}

namespace {

int sAfiFailures = 0;

void AfiExpect(bool cond, const char* leg, const char* what) {
    if (!cond) {
        printf("[audio-font-ids] FAIL %s: %s\n", leg, what);
        fflush(stdout);
        sAfiFailures++;
    }
}

constexpr uint64_t kAfiCrc = 0x0123456789ABCDEFull;
// The CRC's bytes in memory order on a little-endian host, as a streamed resource stores them.
constexpr uint8_t kAfiCrcBytes[8] = { 0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01 };

bool AfiHostIsLittleEndian(void) {
    const uint16_t one = 1;
    uint8_t firstByte = 0;
    memcpy(&firstByte, &one, 1);
    return firstByte == 1;
}

// The pure legs. Returns nothing; failures accumulate in sAfiFailures.
void AfiRunPureLegs(void) {
    // L1. OoT has 38 game fonts and MM 41; the custom font at 0-based index 217 (OoT) / 214 (MM) is the one that
    // used to land on 255, "no font".
    AfiExpect(OoT_AudioLoad_CustomFontId(38, 217) == 255, "L1", "OoT custom font 218 is not id 255");
    AfiExpect(OoT_AudioLoad_CustomFontId(38, 218) == 256, "L1", "OoT custom font 219 is not id 256");
    AfiExpect(OoT_AudioLoad_CustomFontId(38, 219) == 257, "L1", "OoT custom font 220 is not id 257");
    AfiExpect(MM_AudioLoad_CustomFontId(41, 214) == 255, "L1", "MM custom font 215 is not id 255");
    AfiExpect(MM_AudioLoad_CustomFontId(41, 215) == 256, "L1", "MM custom font 216 is not id 256");

    // L2. The four widened fields, in the order a font id travels.
    const uint32_t probes[] = { 256, 300, 0xFFFE };
    for (uint32_t id : probes) {
        char what[128];
        snprintf(what, sizeof(what), "OoT font id %u arrives at the note as %u", (unsigned)id,
                 (unsigned)OoT_AudioLoad_FontIdStoreProbe(id));
        AfiExpect(OoT_AudioLoad_FontIdStoreProbe(id) == id, "L2", what);
        snprintf(what, sizeof(what), "MM font id %u arrives at the note as %u", (unsigned)id,
                 (unsigned)MM_AudioLoad_FontIdStoreProbe(id));
        AfiExpect(MM_AudioLoad_FontIdStoreProbe(id) == id, "L2", what);
    }

    // L3. One 16-bit sentinel in both games, never a real id.
    AfiExpect(OoT_AudioLoad_FontIdNone() == 0xFFFF, "L3", "OoT FONT_ID_NONE is not 0xFFFF");
    AfiExpect(MM_AudioLoad_FontIdNone() == 0xFFFF, "L3", "MM FONT_ID_NONE is not 0xFFFF");
    AfiExpect(OoT_AudioLoad_FontIdStoreProbe(255) != OoT_AudioLoad_FontIdNone(), "L3",
              "OoT font id 255 equals FONT_ID_NONE");
    AfiExpect(MM_AudioLoad_FontIdStoreProbe(255) != MM_AudioLoad_FontIdNone(), "L3",
              "MM font id 255 equals FONT_ID_NONE");

    // L4. The streamed CRC, from the low bytes only (high bytes set in the second array must not matter).
    if (AfiHostIsLittleEndian()) {
        uint16_t plain[16] = { 0 };
        uint16_t dirty[16] = { 0 };
        for (int b = 0; b < 8; b++) {
            plain[b] = kAfiCrcBytes[b];
            dirty[b] = (uint16_t)(0x0100u * (unsigned)(b + 1) + kAfiCrcBytes[b]);
        }
        AfiExpect(OoT_AudioLoad_StreamedFontCrc(plain) == kAfiCrc, "L4", "OoT streamed CRC is not rebuilt bytewise");
        AfiExpect(MM_AudioLoad_StreamedFontCrc(plain) == kAfiCrc, "L4", "MM streamed CRC is not rebuilt bytewise");
        AfiExpect(OoT_AudioLoad_StreamedFontCrc(dirty) == kAfiCrc, "L4", "OoT streamed CRC reads the high bytes");
        AfiExpect(MM_AudioLoad_StreamedFontCrc(dirty) == kAfiCrc, "L4", "MM streamed CRC reads the high bytes");
    } else {
        printf("[audio-font-ids] note: big-endian host, L4 skipped (the streamed CRC form is little-endian only)\n");
    }

    // L7. MM's permanent cache (2Ship sizes it fonts + sequences; it was a fixed 512 here).
    AfiExpect(MM_AudioLoad_PermanentCacheCapacityFor(741, 543) == 1284, "L7", "capacity is not fonts + sequences");
    AfiExpect(MM_AudioHeap_PermanentIndexFits(1283, 1284) != 0, "L7", "the last slot is refused");
    AfiExpect(MM_AudioHeap_PermanentIndexFits(1284, 1284) == 0, "L7", "a slot past the table is accepted");
    AfiExpect(MM_AudioHeap_PermanentIndexFits(0, 0) == 0, "L7", "an empty (failed) table accepts slot 0");
    AfiExpect(MM_AudioHeap_PermanentIndexFits(-1, 10) == 0, "L7", "a negative slot is accepted");

    // L8. SequenceData crosses from OoT's ResourceMgr_LoadSeqByName to MM's audio code by value.
    size_t ootOffset = 0;
    size_t ootFontsSize = 0;
    size_t mmOffset = 0;
    size_t mmFontsSize = 0;
    const size_t ootSize = OoT_AudioLoad_SequenceDataFontsLayout(&ootOffset, &ootFontsSize);
    const size_t mmSize = MM_AudioLoad_SequenceDataFontsLayout(&mmOffset, &mmFontsSize);
    AfiExpect(ootSize == mmSize, "L8", "OoT and MM SequenceData differ in size");
    AfiExpect(ootOffset == mmOffset, "L8", "OoT and MM SequenceData.fonts differ in offset");
    AfiExpect(ootFontsSize == 32 && mmFontsSize == 32, "L8", "SequenceData.fonts is not 16 x 16 bits in both games");

    // L9. The bound every font-map read now goes through.
    AfiExpect(OoT_AudioLoad_FontIdInMapFor(40, 41) != 0, "L9", "OoT refuses the last font of the map");
    AfiExpect(MM_AudioLoad_FontIdInMapFor(40, 41) != 0, "L9", "MM refuses the last font of the map");
    AfiExpect(OoT_AudioLoad_FontIdInMapFor(300, 301) != 0, "L9", "OoT refuses a 16-bit id inside the map");
    AfiExpect(MM_AudioLoad_FontIdInMapFor(300, 301) != 0, "L9", "MM refuses a 16-bit id inside the map");
    AfiExpect(OoT_AudioLoad_FontIdInMapFor(41, 41) == 0, "L9", "OoT accepts an id one past the map");
    AfiExpect(MM_AudioLoad_FontIdInMapFor(41, 41) == 0, "L9", "MM accepts an id one past the map");
    AfiExpect(OoT_AudioLoad_FontIdInMapFor(0, 0) == 0, "L9", "OoT accepts an id of an empty map");
    AfiExpect(MM_AudioLoad_FontIdInMapFor(0, 0) == 0, "L9", "MM accepts an id of an empty map");
    AfiExpect(OoT_AudioLoad_FontIdInMapFor(-1, 41) == 0, "L9", "OoT accepts a negative id");
    AfiExpect(MM_AudioLoad_FontIdInMapFor(-1, 41) == 0, "L9", "MM accepts a negative id");
    AfiExpect(OoT_AudioLoad_FontIdInMapFor(0xFFFF, 70000) == 0, "L9", "OoT treats FONT_ID_NONE as a font");
    AfiExpect(MM_AudioLoad_FontIdInMapFor(0xFFFF, 70000) == 0, "L9", "MM treats FONT_ID_NONE as a font");
}

// ---- resource legs -------------------------------------------------------------------------------------------

constexpr const char* kAfiSeqData = "rsbs-test/audio-font-ids/seqdata";
constexpr const char* kAfiPlainXml = "rsbs-test/audio-font-ids/t_plain";
constexpr const char* kAfiStreamXml = "rsbs-test/audio-font-ids/t_stream";
constexpr const char* kAfiCrcBin = "rsbs-test/audio-font-ids/t_bin_crc";
constexpr const char* kAfiPlainBin = "rsbs-test/audio-font-ids/t_bin_plain";
// Neither 0 (the booted game's owner) nor main.cpp's other-game owner.
constexpr uintptr_t kAfiOwner = 0x41464944u; // "AFID"

void AfiPut32(std::string& s, uint32_t v) {
    for (int i = 0; i < 4; i++) {
        s.push_back((char)((v >> (8 * i)) & 0xFF));
    }
}

// One binary O2R AudioSequence V2 resource, little-endian: the 64-byte header (byte order, custom flag, two unused
// bytes, type 'OSEQ', version 2, id), then u32 seqDataSize, the data, u8 seqNumber, u8 medium, u8 cachePolicy,
// u32 numFonts and the font bytes as given.
std::string AfiBinarySequence(uint32_t numFonts, const std::vector<uint8_t>& fontBytes) {
    std::string f(64, '\0');
    f[0] = 0; // Endianness::Little
    const uint32_t type = 0x4F534551u;
    const uint32_t version = 2;
    for (int i = 0; i < 4; i++) {
        f[4 + i] = (char)((type >> (8 * i)) & 0xFF);
        f[8 + i] = (char)((version >> (8 * i)) & 0xFF);
    }
    const std::string data = "seqdata!";
    AfiPut32(f, (uint32_t)data.size());
    f += data;
    f.push_back(0); // seqNumber
    f.push_back(2); // medium (cart)
    f.push_back(0); // cachePolicy
    AfiPut32(f, numFonts);
    for (uint8_t b : fontBytes) {
        f.push_back((char)b);
    }
    return f;
}

std::string AfiXmlSequence(bool streamed, const std::vector<int>& fontIdx) {
    std::string x = "<Sequence Version=\"0\" Medium=\"Cart\" CachePolicy=\"Temporary\" Size=\"8\" Index=\"0\"";
    x += streamed ? " Streamed=\"true\"" : "";
    x += std::string(" Path=\"") + kAfiSeqData + "\"><FontIndicies>";
    for (int idx : fontIdx) {
        x += "<Font FontIdx=\"" + std::to_string(idx) + "\"/>";
    }
    x += "</FontIndicies></Sequence>";
    return x;
}

bool AfiWriteZip(const std::string& path, const std::vector<std::pair<std::string, std::string>>& entries) {
    std::error_code ec;
    std::filesystem::remove(path, ec);
    int err = 0;
    zip_t* za = zip_open(path.c_str(), ZIP_CREATE | ZIP_TRUNCATE, &err);
    if (za == nullptr) {
        return false;
    }
    for (const auto& entry : entries) {
        zip_source_t* src = zip_source_buffer(za, entry.second.data(), entry.second.size(), 0);
        if (src == nullptr || zip_file_add(za, entry.first.c_str(), src, ZIP_FL_ENC_UTF_8) < 0) {
            if (src != nullptr) {
                zip_source_free(src);
            }
            zip_discard(za);
            return false;
        }
    }
    return zip_close(za) == 0;
}

// Reads one sequence's fonts through MM's by-value path (MM_AudioLoad_GetFontsForSequence calls OoT's
// ResourceMgr_LoadSeqByName with MM's SequenceData), from the four-slot gSequenceMap the caller installed.
uint32_t AfiMmFonts(int32_t slot, uint16_t* buf) {
    uint32_t numFonts = 0xA5A5A5A5u;
    for (int i = 0; i < 16; i++) {
        buf[i] = 0xAAAA;
    }
    MM_AudioLoad_GetFontsForSequence(slot, &numFonts, buf);
    return numFonts;
}

// One OoT lookup into a buffer filled with a value no leg expects, so a lookup that does not copy shows.
uint16_t* AfiOotFonts(int32_t seqId, uint32_t* numFonts, uint16_t* buf) {
    *numFonts = 0xA5A5A5A5u;
    for (int i = 0; i < 16; i++) {
        buf[i] = 0xAAAA;
    }
    return func_800E5E84(seqId, numFonts, buf);
}

// L10 (#1973). Uses the plain XML sequence (fonts 300, 7) as id 0 and the plain binary one (fonts 5, 9) as id 1:
// neither id is in the Audio Editor's collection, so the lookup's replacement step leaves both alone. Puts back
// sequenceMap, sequenceMapSize and AudioCollection::Instance.
void AfiRunOotFontLookupLegs(void) {
    char** const savedMap = sequenceMap;
    const size_t savedMapSize = sequenceMapSize;
    OoT_AudioFontIdsTest_UseCollection(1);
    char* mapSlots[2] = { (char*)kAfiPlainXml, (char*)kAfiPlainBin };
    sequenceMap = mapSlots;
    sequenceMapSize = 2;

    uint16_t bufA[16];
    uint16_t bufB[16];
    uint32_t numA = 0;
    uint32_t numB = 0;

    // Both lookups alive at once, as OoT_Audio_PlayFanfare holds them.
    uint16_t* a = AfiOotFonts(0, &numA, bufA);
    uint16_t* b = AfiOotFonts(1, &numB, bufB);
    AfiExpect(a == bufA && b == bufB, "L10", "OoT's GetFontsForSequence does not return the caller's buffer");
    AfiExpect(bufA[0] == 300 && bufA[1] == 7 && bufB[0] == 5 && bufB[1] == 9, "L10",
              "OoT's GetFontsForSequence does not copy 300, 7 and 5, 9 into the caller's buffers");
    AfiExpect(a == bufA && b == bufB && a[0] != b[0], "L10",
              "two sequences with different first fonts do not come back different");
    AfiExpect(numA == 2 && numB == 2, "L10", "OoT's GetFontsForSequence does not write outNumFonts");

    // The same sequence twice.
    a = AfiOotFonts(0, &numA, bufA);
    b = AfiOotFonts(0, &numB, bufB);
    AfiExpect(a == bufA && b == bufB && a[0] == 300 && b[0] == 300, "L10",
              "the same sequence looked up twice does not come back equal");

    // An id equal to the map's size: slot 1 still holds a real sequence, so a lookup that reads it returns fonts.
    sequenceMapSize = 1;
    a = AfiOotFonts(1, &numA, bufA);
    AfiExpect(a == nullptr, "L10", "an id equal to sequenceMapSize is looked up past the map");

    sequenceMap = savedMap;
    sequenceMapSize = savedMapSize;
    OoT_AudioFontIdsTest_UseCollection(0);
}

// Returns 0 on pass. The caller has done the display-free shared bring-up.
int AfiRunResourceLegs(void) {
    auto ctx = Ship::Context::GetInstance();
    auto rm = ctx ? ctx->GetResourceManager() : nullptr;
    if (rm == nullptr || rm->GetArchiveManager() == nullptr) {
        printf("[audio-font-ids] FAIL: no ResourceManager/ArchiveManager after the bring-up\n");
        return 1;
    }
    if (OoT_AudioFontIdsTest_RegisterSequenceFactories() != 0) {
        printf("[audio-font-ids] FAIL: the AudioSequence factories are not registered\n");
        return 1;
    }
    if (!AfiHostIsLittleEndian()) {
        printf("[audio-font-ids] note: big-endian host, resource legs skipped\n");
        return 0;
    }

    const std::filesystem::path dir = rsbs::test::ScratchDir("audio-font-ids");
    const std::string zipPath = (dir / "afi.o2r").string();
    const std::vector<uint8_t> crcBytes(kAfiCrcBytes, kAfiCrcBytes + 8);
    std::vector<int> crcIdx;
    for (uint8_t b : crcBytes) {
        crcIdx.push_back((int)b);
    }
    const std::vector<std::pair<std::string, std::string>> entries = {
        { kAfiSeqData, "seqdata!" },
        { kAfiPlainXml, AfiXmlSequence(false, { 300, 7 }) },
        { kAfiStreamXml, AfiXmlSequence(true, crcIdx) },
        { kAfiCrcBin, AfiBinarySequence(0xFFFFFFFFu, crcBytes) },
        { kAfiPlainBin, AfiBinarySequence(2, { 5, 9 }) },
    };
    if (!AfiWriteZip(zipPath, entries)) {
        printf("[audio-font-ids] FAIL: could not write %s\n", zipPath.c_str());
        return 1;
    }
    if (rm->GetArchiveManager()->AddArchive(zipPath) == nullptr) {
        printf("[audio-font-ids] FAIL: AddArchive refused %s\n", zipPath.c_str());
        return 1;
    }

    const uintptr_t savedOwner = rm->GetDefaultCacheOwner();
    char** const savedMap = gSequenceMap;
    const size_t savedMapSize = gSequenceMapSize;
    rm->SetDefaultCacheOwner(kAfiOwner);

    // Parse each resource once under the private owner (the bridge then reaches them as cache hits).
    const char* const paths[] = { kAfiPlainXml, kAfiStreamXml, kAfiCrcBin, kAfiPlainBin };
    bool allLoaded = true;
    for (const char* path : paths) {
        if (rm->LoadResourceProcess(path) == nullptr) {
            printf("[audio-font-ids] FAIL: no resource at %s\n", path);
            allLoaded = false;
        }
    }

    if (allLoaded) {
        // L5, Ocarina of Time's object: the factory's store, read at OoT's SequenceData.fonts offset.
        size_t fontsOffset = 0;
        size_t fontsSize = 0;
        OoT_AudioLoad_SequenceDataFontsLayout(&fontsOffset, &fontsSize);
        const char* plainRaw = (const char*)rm->GetResourceRawPointer(kAfiPlainXml);
        uint16_t ootFonts[2] = { 0, 0 };
        if (plainRaw != nullptr) {
            memcpy(ootFonts, plainRaw + fontsOffset, sizeof(ootFonts));
        }
        AfiExpect(plainRaw != nullptr && ootFonts[0] == 300 && ootFonts[1] == 7, "L5",
                  "OoT's object for <Font FontIdx=\"300\"/> does not hold 300, 7");

        // L5 / L6, Majora's Mask's by-value path.
        char* mapSlots[4] = { (char*)kAfiPlainXml, (char*)kAfiStreamXml, (char*)kAfiCrcBin, (char*)kAfiPlainBin };
        gSequenceMap = mapSlots;
        gSequenceMapSize = 4;
        uint16_t buf[16];

        uint32_t n = AfiMmFonts(0, buf);
        AfiExpect(n == 2 && buf[0] == 300 && buf[1] == 7, "L5",
                  "MM's GetFontsForSequence does not give 2 fonts 300, 7 for the plain XML sequence");

        n = AfiMmFonts(1, buf);
        AfiExpect(n == 0xFFFFFFFFu, "L5", "the streamed XML sequence's numFonts is not -1");
        AfiExpect(MM_AudioLoad_StreamedFontCrc(buf) == kAfiCrc && OoT_AudioLoad_StreamedFontCrc(buf) == kAfiCrc, "L5",
                  "the streamed XML sequence's eight FontIdx do not rebuild its CRC");

        n = AfiMmFonts(2, buf);
        AfiExpect(n == 0xFFFFFFFFu, "L6", "the binary CRC sequence's numFonts is not -1");
        AfiExpect(buf[0] == 0xEF && buf[1] == 0xCD && buf[7] == 0x01 && buf[8] == 0, "L6",
                  "the binary CRC sequence's words are not split into one byte per element");
        AfiExpect(MM_AudioLoad_StreamedFontCrc(buf) == kAfiCrc, "L6",
                  "the binary CRC sequence does not rebuild its CRC");

        n = AfiMmFonts(3, buf);
        AfiExpect(n == 2 && buf[0] == 5 && buf[1] == 9 && buf[2] == 0, "L6",
                  "the plain binary sequence does not read one byte per font");

        AfiRunOotFontLookupLegs();
    } else {
        sAfiFailures++;
    }

    gSequenceMap = savedMap;
    gSequenceMapSize = savedMapSize;
    rm->UnloadResources(
        Ship::ResourceFilter({ kAfiPlainXml, kAfiStreamXml, kAfiCrcBin, kAfiPlainBin }, {}, kAfiOwner, nullptr));
    rm->SetDefaultCacheOwner(savedOwner);
    return 0;
}

} // namespace

// The row's body after the wrapper's bring-up (Test_AudioFontIds in test_runner.cpp). Returns 0 on pass.
static int AudioFontIds_Run(void) {
    sAfiFailures = 0;
    AfiRunPureLegs();
    if (AfiRunResourceLegs() != 0) {
        sAfiFailures++;
    }
    if (sAfiFailures != 0) {
        printf("[audio-font-ids] %d assertion(s) failed\n", sAfiFailures);
        fflush(stdout);
        return 1;
    }
    printf("[audio-font-ids] PASS: 16-bit sound font ids hold in both games, through the shared factory and the "
           "by-value SequenceData\n");
    fflush(stdout);
    return 0;
}
