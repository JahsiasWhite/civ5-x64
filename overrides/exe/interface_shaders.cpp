#include "Engine/InterfaceShaders.h"

namespace Engine {
namespace UI {

// f_008218d0
enum { FLOATS3 = 6, FLOATS2 = 16, COLOR8 = 28, BYTES4 = 30 };
static const VertexPart s_pictureVertex[VERTEX_PARTS] = {{"POSITION", 0, FLOATS3, 0}, {"TEXCOORD", 0, FLOATS2, 12}, {"TEXCOORD", 1, FLOATS2, 20}, {"COLOR", 0, COLOR8, 28}};
static const VertexPart s_gridVertex[VERTEX_PARTS] = {{"POSITION", 0, FLOATS3, 0}, {"TEXCOORD", 0, FLOATS2, 12}, {"COLOR", 0, COLOR8, 20}, {"BLENDINDICES", 0, BYTES4, 24}};

// f_007e6640
static const ShaderPair s_pictureShaders[] = {
    {{0x664aee0, 0x664ab90, 0x664a840}, {0x664d588, 0x664d080, 0x664cb60}},
    {{0x664aee0, 0x664ab90, 0x664a840}, {0x664dca8, 0x664db98, 0x664da88}},
    {{0x664aee0, 0x664ab90, 0x664a840}, {0x664efd0, 0x664e6d8, 0x664ddb0}},
    {{0x664b9c8, 0x664b5f8, 0x664b228}, {0x66503a0, 0x664fe40, 0x664f8c8}},
    {{0x664aee0, 0x664ab90, 0x664a840}, {0x6651518, 0x6650f18, 0x6650900}},
    {{0x664aee0, 0x664ab90, 0x664a840}, {0x6651f58, 0x6651d38, 0x6651b18}},
    {{0x664aee0, 0x664ab90, 0x664a840}, {0x6653598, 0x6652ba0, 0x6652178}},
    {{0x664b9c8, 0x664b5f8, 0x664b228}, {0x6654c60, 0x6654600, 0x6653f88}},
    {{0x664c6c8, 0x664c230, 0x664bd98}, {0x664d588, 0x664d080, 0x664cb60}},
};
static const ShaderPair s_gridShaders[] = {
    {{0x662e6e0, 0x662e358, 0x662dfd0}, {0x662fce8, 0x662faf0, 0x662f8e8}},
    {{0x662e6e0, 0x662e358, 0x662dfd0}, {0x66304e8, 0x66301e8, 0x662fed8}},
    {{0x662f418, 0x662ef40, 0x662ea68}, {0x662fce8, 0x662faf0, 0x662f8e8}},
};
static const ShaderPair s_lineShaders[] = {
    {{0x668bb50, 0x668b8c0, 0x668b630}, {0x668c0d8, 0x668bf58, 0x668bdd8}},
    {{0x668bb50, 0x668b8c0, 0x668b630}, {0x668c760, 0x668c4d8, 0x668c250}},
};
// f_007e4ff0, f_007e4a90, f_007e5b50
template <size_t N> static constexpr size_t Count(const ShaderPair (&)[N]) { return N; }
const InterfaceProgram g_interfacePrograms[INTERFACE_PROGRAMS] = {
    {PICTURE_PROGRAM, s_pictureShaders, Count(s_pictureShaders), s_pictureVertex, sizeof(LineVertex), sizeof(PictureConstants), sizeof(CameraConstants)},
    {GRID_PROGRAM, s_gridShaders, Count(s_gridShaders), s_gridVertex, sizeof(GridVertex), sizeof(GridConstants), sizeof(CameraConstants)},
    {LINE_PROGRAM, s_lineShaders, Count(s_lineShaders), s_pictureVertex, sizeof(LineVertex), sizeof(LineConstants), sizeof(InterfaceFrame::lines)},
};

// f_008247c0
const SamplerSettings g_samplers[SAMPLERS] = {
    {0x15, 1, 0, 1}, {0x14, 1, 0, 1}, {0x15, 1, 0, 1}, {0x15, 3, 0, 1}, {0x14, 3, 0, 1}, {0x15, 3, 0, 1}, {0x15, 1, 8, 1},
    {0x15, 1, 8, 1}, {0x15, 3, 8, 1}, {0x0, 1, 0, 1}, {0x0, 3, 0, 1}, {0x0, 3, 0, 1}, {0x95, 3, 0, 4},
};

// f_0067d270, f_006a5300
InterfaceShapes::InterfaceShapes()
{
    for (int i = 0; i < 4; ++i) {
        const float x = i % 2 ? 0.0f : 1.0f, y = i < 2 ? 1.0f : 0.0f;
        square[i].place = {x, y, 0};
        square[i].texture = Vec2(x, y);
        square[i].unused14[0] = x;
        square[i].unused14[1] = y;
    }
    for (int part = 0; part < GridConstants::PARTS; ++part) {
        for (int i = 0; i < 4; ++i) {
            const unsigned char second = part > 4;
            grid[part * 4 + i] = {square[i].place, square[i].texture, 0xffffffff, (unsigned char)part, second, (unsigned char)!second, 0};
        }
        for (int i = 0; i < 6; ++i)
            gridIndices[part * 6 + i] = part * 4 + squareIndices[i];
    }
}

}
}
