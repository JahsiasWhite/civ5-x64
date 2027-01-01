// Texture files (DDS), as the renderer takes them.
#pragma once
#include <string>
#include <vector>

namespace Engine {

struct TextureFile {
    struct Level {
        unsigned int width, height;
        unsigned int pitch; // bytes from one row to the next; of blocks, if the format has them
        size_t offset; // in the data
    };
    unsigned int width = 0, height = 0;
    unsigned int format = 0; // DXGI_FORMAT
    unsigned int tileSize = 0; // the picture is a set of tiles if it isn't 0; the file with "-index" in its name arranges them
    std::vector<Level> levels;
    std::string data;
};

// False if the file isn't a flat picture in a format that the game knows.
bool ReadTextureFile(std::string&& data, TextureFile* file);

}
