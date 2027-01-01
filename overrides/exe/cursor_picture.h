// The pictures of an animated cursor (*.ani) side by side, for 3D screens (f_00664730).
#pragma once
#include "Engine/Textures.h"

namespace Engine {

struct CursorPicture {
    int width = 0, height = 0; // of one picture
    int hotX = 0, hotY = 0;    // where it points
    int frames = 0;
    float speed = 0;           // in frames a second
    TextureFile texture;
};

// False if it isn't an animated cursor with 32-bit pictures.
bool ReadCursorPicture(const std::string& data, CursorPicture* cursor);

}
