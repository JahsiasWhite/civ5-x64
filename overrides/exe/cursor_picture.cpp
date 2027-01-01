#include "cursor_picture.h"
#include <cstring>

namespace Engine {

// f_00664730. The original doesn't look whether what the file says fits.
bool ReadCursorPicture(const std::string& data, CursorPicture* cursor)
{
    static const unsigned int LIMIT = 64, LARGEST = 32, RGBA = 28; // DXGI_FORMAT_R8G8B8A8_UNORM
    size_t at = 0;
    bool good = true;
    const auto read = [&](void* to, size_t size) {
        good = good && size <= data.size() - at;
        if (good) {
            std::memcpy(to, data.data() + at, size);
            at += size;
        }
    };
    const auto skip = [&](size_t size) {
        good = good && size <= data.size() - at;
        if (good)
            at += size;
    };
    const auto isTag = [](const char (&tag)[4], const char* wanted) { return std::memcmp(tag, wanted, 4) == 0; };

    char tag[4];
    unsigned int size, width = 0, height = 0, frames = 0, steps = 0, rates[LIMIT], order[LIMIT];
    bool hasRates = false, hasOrder = false;
    std::vector<std::string> pictures;
    read(tag, 4);
    if (!good || !isTag(tag, "RIFF"))
        return false;
    read(&size, 4);
    read(tag, 4);
    if (!good || !isTag(tag, "ACON"))
        return false;
    while (good && at < data.size()) {
        read(tag, 4);
        read(&size, 4);
        if (!good)
            break;
        if (isTag(tag, "anih")) {
            unsigned int header[9]; // its size, frames, steps, width, height, bits, ...
            read(header, sizeof(header));
            if (!good || !header[3] || !header[4] || header[5] != 32)
                return false;
            frames = header[1];
            steps = header[2];
            width = header[3];
            height = header[4];
            if (!frames || frames > LIMIT || !steps || steps > LIMIT || width > LARGEST || height > LARGEST)
                return false;
        } else if (isTag(tag, "rate")) {
            read(rates, steps * 4);
            hasRates = true;
        } else if (isTag(tag, "seq ")) {
            read(order, steps * 4);
            hasOrder = true;
        } else if (isTag(tag, "LIST")) {
            read(tag, 4);
            if (!good || size < 4)
                break;
            if (!isTag(tag, "fram")) {
                skip(size - 4);
                continue;
            }
            for (unsigned int i = 0; good && i < frames; ++i) {
                read(tag, 4);
                read(&size, 4);
                if (!good || !isTag(tag, "icon"))
                    return false;
                unsigned short hot[2];
                skip(6 + 4);
                read(hot, sizeof(hot));
                skip(8 + 40); // the rest of its place, and the bitmap's header
                cursor->hotX = hot[0];
                cursor->hotY = hot[1];
                const size_t row = width * 4;
                std::string picture(row * height, '\0');
                for (unsigned int y = height; y-- > 0;) // the last row is first in the file
                    read(&picture[y * row], row);
                pictures.push_back(std::move(picture));
                skip(width * height / 8); // its mask
            }
        } else {
            skip(size);
        }
    }
    if (!good || pictures.size() != frames || !frames || !hasRates || !hasOrder)
        return false;
    for (unsigned int i = 0; i < steps; ++i) {
        if (!rates[i] || order[i] >= frames)
            return false;
    }

    // The time of a frame. A step that lasts longer takes several.
    unsigned int time = rates[0];
    for (unsigned int i = 1; i < steps; ++i) {
        if (rates[i] % time != 0)
            time = time % rates[i] == 0 ? rates[i] : 1;
    }
    unsigned int copies = 0;
    for (unsigned int i = 0; i < steps; ++i)
        copies += rates[i] / time;
    const size_t row = width * 4, pitch = row * copies;
    TextureFile& texture = cursor->texture;
    texture = TextureFile();
    texture.width = width * copies;
    texture.height = height;
    texture.format = RGBA;
    texture.levels = {{texture.width, height, (unsigned int)pitch, 0}};
    texture.data.resize(pitch * height);
    size_t place = 0;
    for (unsigned int i = 0; i < steps; ++i) {
        for (unsigned int j = 0; j < rates[i] / time; ++j, place += row) {
            for (unsigned int y = 0; y < height; ++y)
                std::memcpy(&texture.data[y * pitch + place], &pictures[order[i]][y * row], row);
        }
    }
    for (size_t i = 0; i < texture.data.size(); i += 4) // the file has blue first
        std::swap(texture.data[i], texture.data[i + 2]);
    cursor->width = (int)width;
    cursor->height = (int)height;
    cursor->frames = (int)copies;
    cursor->speed = 60.0f / (float)(int)time;
    return true;
}

}
