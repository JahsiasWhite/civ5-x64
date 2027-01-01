// Draws the interface with WebGPU and the game's own shaders. renderer.js does what only the page can.
#pragma once
#include "Engine/InterfaceShaders.h"
#include "Engine/Textures.h"
#include <string>
#include <vector>

class Renderer {
public:
    // Reads the shaders from the game's folder. False, with a message, if it can't.
    bool Open(const std::string& game, void (*log)(const char* text));
    void AddTexture(unsigned int record, const Engine::TextureFile& file);
    void Draw(const Engine::UI::InterfaceFrame& frame);

private:
    // As renderer.js reads it
    struct Entry {
        int program, flags;
        unsigned int constants, camera; // where they are in the constants
        int vertices, indices;
        int line; // where its vertices are in the lines', or -1
        int count; // of corners
        int textureCount;
        int textures[4], samplers[4];
    };
    unsigned int AddConstants(const void* data, size_t size);

    std::vector<unsigned char> m_constants;
    std::vector<Engine::UI::LineVertex> m_lines;
    std::vector<Entry> m_entries;
};
