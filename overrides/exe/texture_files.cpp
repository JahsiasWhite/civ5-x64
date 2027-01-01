// Reads DDS files. Read from the original: 0082f580 and its table at 0082e750.
#include "Engine/Textures.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace Engine {

struct PixelFormat {
    uint32_t size, flags, fourCC, bits, red, green, blue, alpha;
};
struct Header {
    uint32_t magic, size, flags, height, width, pitch, depth, levels, mark, unused[10];
    PixelFormat format;
    uint32_t caps, kind;
    char note[12];
};
static_assert(sizeof(Header) == 128, "The file's layout");

enum { FOURCC = 4, DX10 = 0x30315844 };
// The engine's own, for what DXGI lacks: these become RGBA.
enum { BGRA = 0x102, BGRX = 0x101, RGBA = 28 };

static const struct KnownFormat {
    uint32_t format, flags, fourCC, bits, red, green, blue, alpha, pixelBits;
} s_formats[] = {
    {11, 4, 0x24, 0, 0, 0, 0, 0, 64},
    {54, 4, 0x6f, 0, 0, 0, 0, 0, 16},
    {34, 4, 0x70, 0, 0, 0, 0, 0, 32},
    {10, 4, 0x71, 0, 0, 0, 0, 0, 64},
    {41, 4, 0x72, 0, 0, 0, 0, 0, 32},
    {2, 4, 0x74, 0, 0, 0, 0, 0, 128},
    {71, 4, 0x31545844, 0, 0, 0, 0, 0, 2}, // DXT1 to DXT5
    {74, 4, 0x32545844, 0, 0, 0, 0, 0, 4},
    {74, 4, 0x33545844, 0, 0, 0, 0, 0, 4},
    {77, 4, 0x34545844, 0, 0, 0, 0, 0, 4},
    {77, 4, 0x35545844, 0, 0, 0, 0, 0, 4},
    {BGRA, 0x41, 0, 32, 0xff0000, 0xff00, 0xff, 0xff000000, 32},
    {BGRX, 0x40, 0, 32, 0xff0000, 0xff00, 0xff, 0, 32},
    // The original reads 16 bits of red, green and blue as 32, past the end of the file. Left out, as are the formats
    // after it that it has no DXGI_FORMAT for.
    {65, 2, 0, 8, 0, 0, 0, 0xff, 8},
    {0x10f, 0x20000, 0, 8, 0xff, 0, 0, 0, 8},
    {0x111, 0x20000, 0, 16, 0xffff, 0, 0, 0, 16},
};

static const KnownFormat* FindFormat(const PixelFormat& wanted)
{
    const uint32_t flags = wanted.flags & FOURCC ? FOURCC : wanted.flags;
    for (const KnownFormat& known : s_formats) {
        if (known.flags == flags && (!(flags & FOURCC) || known.fourCC == wanted.fourCC)
            && (!(flags & 0xc0442) || known.bits == wanted.bits) && (!(wanted.flags & 0xe0040) || known.red == wanted.red)
            && (!(wanted.flags & 0xc0040) || known.blue == wanted.blue) && (!(wanted.flags & 0xc0440) || known.green == wanted.green)
            && (!(wanted.flags & 0x80003) || known.alpha == wanted.alpha))
            return &known;
    }
    return nullptr;
}

// 0082eb40
static void SwapRedAndBlue(std::string& data)
{
    for (size_t i = sizeof(Header); i + 4 <= data.size(); i += 4)
        std::swap(data[i], data[i + 2]);
}

bool ReadTextureFile(std::string&& data, TextureFile* file)
{
    Header header;
    if (data.size() < sizeof(header))
        return false;
    std::memcpy(&header, data.data(), sizeof(header));
    // Files with a DX10 header, cubes and solid textures aren't read: the interface has none.
    if (header.magic != 0x20534444 || header.format.size != sizeof(PixelFormat) || header.kind & 0xfc00 || header.depth > 1
        || (header.format.flags & FOURCC && header.format.fourCC == DX10))
        return false;
    const KnownFormat* const known = FindFormat(header.format);
    if (!known)
        return false;
    file->width = header.width;
    file->height = header.height;
    file->format = known->format == BGRA || known->format == BGRX ? (uint32_t)RGBA : known->format == 0x10f ? 61 : known->format == 0x111 ? 56 : known->format;
    file->tileSize = 0;
    if (header.mark == 0x54585446) { // "FTXT"
        header.note[11] = 0;
        std::sscanf(header.note, "BC%3x", &file->tileSize);
    }
    const unsigned int blockSize = known->format == 71 ? 8 : known->format == 74 || known->format == 77 ? 16 : 0;
    size_t offset = sizeof(header);
    file->levels.clear();
    for (unsigned int i = 0; i < std::max(header.levels, 1u); ++i) {
        TextureFile::Level level;
        level.width = i < 32 ? std::max(header.width >> i, 1u) : 1;
        level.height = i < 32 ? std::max(header.height >> i, 1u) : 1;
        level.pitch = blockSize ? (level.width + 3) / 4 * blockSize : known->pixelBits / 8 * level.width;
        level.offset = offset;
        offset += (size_t)level.pitch * (blockSize ? (level.height + 3) / 4 : level.height);
        if (offset > data.size()) // the original doesn't check
            return false;
        file->levels.push_back(level);
    }
    file->data = std::move(data);
    if (known->format == BGRA || known->format == BGRX)
        SwapRedAndBlue(file->data);
    return true;
}

}
