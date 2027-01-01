// What the renderers need to draw the interface with the original's shaders: where those are, what they read, and its shapes.
#pragma once
#include "Engine/Drawing.h"
#include <cstddef>

namespace Engine {
namespace UI {

// Addresses in CivilizationV_DX11.exe, for hardware of level 10.0, 10.1 and 11
struct ShaderPair {
    unsigned int vertex[3], pixel[3];
};
enum { SHADER_BASE = 0x400000 }; // where the original is loaded

// A part of a vertex. The shaders number them in this order.
struct VertexPart {
    const char* name;
    unsigned int index;
    unsigned int format; // DXGI_FORMAT
    unsigned int offset;
};
enum { VERTEX_PARTS = 4 };

struct InterfaceProgram {
    int number;
    const ShaderPair* pairs;
    size_t count;
    const VertexPart* vertex; // VERTEX_PARTS of them
    unsigned int vertexSize;
    unsigned int constants, camera; // their sizes
};
enum { INTERFACE_PROGRAMS = 3 };
extern const InterfaceProgram g_interfacePrograms[INTERFACE_PROGRAMS];

// With Direct3D's numbers
struct SamplerSettings {
    int filter, address;
    unsigned int steps;
    int compare;
};
enum { SAMPLERS = 13 };
extern const SamplerSettings g_samplers[SAMPLERS];

struct GridVertex {
    Vec3 place;
    Vec2 texture;
    unsigned int color;
    unsigned char part, second, first, unused;
};
static_assert(sizeof(GridVertex) == 0x1c, "The shader's layout");

// SQUARE and GRID_SQUARES
struct InterfaceShapes {
    InterfaceShapes();
    LineVertex square[4];
    unsigned int squareIndices[6] = {2, 1, 0, 3, 1, 2};
    GridVertex grid[GridConstants::PARTS * 4];
    unsigned int gridIndices[GridConstants::PARTS * 6];
};

}
}
