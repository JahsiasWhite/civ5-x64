// The interface's pictures and the lists of things to draw that they go into.
#pragma once
#include <deque>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace Engine {
namespace UI {

struct Vec2 {
    Vec2() {}
    Vec2(float x, float y) : x(x), y(y) {}
    float x = 0, y = 0;
};
struct Vec3 {
    float x = 0, y = 0, z = 0;
};
struct Rect {
    float left = 0, top = 0, right = 0, bottom = 0;
};
struct Color {
    Color() {}
    Color(float r, float g, float b, float a) : r(r), g(g), b(b), a(a) {}
    float r = 1, g = 1, b = 1, a = 1;
};

// What the renderer knows of a texture.
struct TextureRecord {
    unsigned int width = 0, height = 0;
    unsigned int format = 0; // DXGI_FORMAT
};
// Returns its number. 0 stands for no texture.
unsigned int AddTextureRecord(const TextureRecord& record);
// Null if there is none with the number.
const TextureRecord* GetTextureRecord(unsigned int number);

struct Texture {
    std::string file;
    int width = 0, height = 0;
    // Records. A split texture has tiles and an index of them; for any other both are the same.
    unsigned int index = 0, tiles = 0;
    float tileSize = 0; // 0 if it isn't split
};

// What the shader reads for each picture.
struct PictureConstants {
    struct Source {
        float tileSize, unused04[3];
        float maximum, unused14[3]; // the largest value in the index's format
        float indexWidth, indexHeight, unused28[2];
        float tilesWidth, tilesHeight, unused38[2];
    };
    float width, height, x, y;
    float textureWidth, textureHeight, textureX, textureY; // parts of the whole texture
    float transform[4];
    float color[4];
    float world[3]; // only for pictures in the world
    float alpha;
    float depth;
    float unknown54;
    float unused58[2];
    float clipLeft, clipRight, clipTop, clipBottom;
    Source sources[2]; // the texture and the mask
};
static_assert(sizeof(PictureConstants) == 0xf0, "The shader's layout");

// And for each grid, whose nine parts are drawn at once
struct GridConstants {
    struct Part {
        float width, height, x, y;
    };
    enum { PARTS = 9 };
    Part places[PARTS];
    Part textures[PARTS]; // parts of the whole texture
    float color[4];
    float world[3]; // the original never sets it
    float alpha;
    float depth;
    float unknown144;
    float unused148[2];
    float clipLeft, clipRight, clipTop, clipBottom;
};
static_assert(sizeof(GridConstants) == 0x160, "The shader's layout");

// And for each line
struct LineConstants {
    float color[4];
    float x, y;
    float unused18;
    float alpha;
    float clipLeft, clipRight, clipTop, clipBottom;
};
static_assert(sizeof(LineConstants) == 0x30, "The shader's layout");

// A corner of a line
struct LineVertex {
    Vec3 place;
    Vec2 texture;
    float unused14[2] = {};
    unsigned int color = 0xffffffff;
};
static_assert(sizeof(LineVertex) == 0x20, "The shader's layout");

// The constants of everything in a list, one after the other: 00688820, 00835e40
class ConstantsBuffer {
public:
    // Valid until the next call
    template <class T> T& Add()
    {
        start = (unsigned int)bytes.size();
        bytes.resize(start + sizeof(T));
        return *new (&bytes[start]) T();
    }
    template <class T> const T& Last() const { return *reinterpret_cast<const T*>(&bytes[start]); }
    unsigned int LastOffset() const { return start; }
    unsigned short LastSize() const { return (unsigned short)(bytes.size() - start); }

    std::vector<unsigned char> bytes;

private:
    unsigned int start = 0;
};

// Pictures and grids to draw together. Those off the screen are left out.
class DrawBatch {
public:
    struct Range {
        Rect rect; // on the screen, which goes from -1 to 1
        int owner = 0;
        unsigned int offset = 0; // of the constants
        unsigned short size = 0, flags = 0;
    };
    struct Command {
        const Texture* texture = nullptr;
        const Texture* mask = nullptr;
        short record = 0, sampler = 0;
        unsigned short range = 0, flags = 0;
    };

    struct GridCommand {
        const Texture* texture = nullptr;
        unsigned short range = 0, flags = 0;
    };

    struct LineCommand {
        const LineVertex* vertices = nullptr; // four; they belong to the control
        unsigned short range = 0, flags = 0;
    };

    // Draws what was put there last.
    void Submit(const Texture* texture, const Texture* mask, int record, int sampler, unsigned char flags);
    void SubmitInWorld(const Texture* texture, const Texture* mask, int record, int sampler, unsigned char flags);
    void SubmitGrid(const Texture* texture, unsigned char flags);
    void SubmitGridInWorld(const Texture* texture, unsigned char flags);
    void SubmitLine(const LineVertex* vertices, const Vec2& start, const Vec2& end, float width, unsigned char flags);

    int owner = 0;
    float viewProjection[4][4] = {};
    // For things in the world: these always face the viewer.
    struct WorldView {
        float viewProjection[4][4] = {};
        Vec3 right, up;
    };
    WorldView pictureView, gridView;

    ConstantsBuffer constants;
    std::vector<Range> ranges;
    std::vector<Command> commands;
    std::vector<GridCommand> grids;
    std::vector<LineCommand> lines;
    int skipped = 0;

private:
    unsigned short AddRange(const Rect& rect);
    void AddCommand(const Rect& rect, const Texture* texture, const Texture* mask, int record, int sampler, unsigned char flags);
    void AddGrid(Rect rect, const Texture* texture, unsigned char flags);
    Rect ProjectOnScreen(const GridConstants::Part& place) const;
    static Rect ProjectInWorld(const WorldView& view, const GridConstants::Part& place, const float (&world)[3], float depth);
};

// What the renderer binds for one draw.
struct DrawRecord {
    short type = 0;
    int indices = 0, vertices = 0;
    const LineVertex* line = nullptr; // in place of `vertices`
    int count = 0; // of triangles
    unsigned short textures[4] = {};
    short samplers[4] = {};
    unsigned char textureCount = 0;
};

// The renderer's records, which all queues share
struct DrawRecordPool {
    std::deque<DrawRecord> records;
    std::vector<int> users;
    // Without users: those of the last four frames, and those to give out again, the last one first.
    std::vector<unsigned int> released[4], unused;
    unsigned int frame = 0;

    // Comes after each frame.
    void Recycle();
};

// The renderer's programs, numbered as the original's kinds of shaders, and its shapes
enum { GRID_PROGRAM = 58, PICTURE_PROGRAM = 65, LINE_PROGRAM = 80 };
enum { SQUARE = 1, GRID_SQUARES = 2 };

// Pictures and grids to draw one at a time, in order.
class DrawQueue {
public:
    struct Entry {
        unsigned int record = 0;
        int program = 0;
        short flags = 0; // the program's pair of shaders
        unsigned int offset = 0; // of the constants
        unsigned short size = 0;
    };

    // Uses what was put there last.
    void Push(unsigned int record, int program, short flags);
    // 0 if there is no room for more. It starts with one user.
    unsigned int AcquireRecord(DrawRecord** record, short type);
    // Returns how many users are left.
    int ReleaseRecord(unsigned int number);

    int program = PICTURE_PROGRAM;
    int indices = SQUARE, vertices = SQUARE; // of the shape that all pictures share
    // The same for grids
    int gridProgram = GRID_PROGRAM;
    int gridIndices = GRID_SQUARES, gridVertices = GRID_SQUARES;
    int lineProgram = LINE_PROGRAM;

    ConstantsBuffer constants;
    std::vector<Entry> entries;
    std::shared_ptr<DrawRecordPool> pool = std::make_shared<DrawRecordPool>();
    DrawQueue* world = nullptr; // where world anchors draw. Without one, they use this queue.
};

// What a shader knows of the cameras
struct CameraConstants {
    float screen[4][4] = {}; // from pixels
    float projection[4][4] = {}, view[4][4] = {}; // of the world
    Vec3 right; // on the screen, in the world
    float unusedCC = 0;
    Vec3 up;
    float unusedDC = 0;
    float pixel = 0; // its size in the world
    float unusedE4[3] = {};
};
static_assert(sizeof(CameraConstants) == 0xf0, "The shader's layout");

// Everything that the interface draws at once
struct InterfaceFrame {
    // Entries of a queue, to draw together
    struct Batch {
        const DrawQueue* queue;
        int target; // what to draw on
        size_t first, end;
        int blend = 8, raster = 9; // the renderer's numbers
        float clearDepth = 1; // not used: nothing is cleared
    };
    CameraConstants pictures, text, grids;
    float lines[4][4] = {}; // only the screen's
    std::vector<Batch> batches; // in the order to draw them
};

// Where a control and everything in it draw: into a batch or a queue, on the screen, clipped or in the world.
struct DrawPass {
    explicit DrawPass(DrawBatch& batch) : batch(&batch) {}
    explicit DrawPass(DrawQueue& queue) : queue(&queue) {}
    DrawBatch* batch = nullptr;
    DrawQueue* queue = nullptr;
    ConstantsBuffer& GetConstants() const { return batch ? batch->constants : queue->constants; }
    const Rect* clip = nullptr;
    const Vec3* world = nullptr; // never with a clip
    float unknown54 = 1; // not used in the world
    float depth = 0;
};

// The part of a texture that a control shows, and how.
class Picture {
public:
    // How it goes over what is there, clipped or not; what each one means isn't known.
    enum { MODES = 4 };

    // Works out the parts of the texture. Call it after changing a size or the texture.
    void Update();
    // Shows a record in place of the texture.
    void SetTexture(const Texture* value);
    void SetRecord(int number);

    // One of the six below
    void Draw(const DrawPass& pass, const Vec2& place, float alpha) const;
    void Draw(DrawBatch& batch, const Vec2& place, float alpha, float unknown54, float depth) const;
    void DrawClipped(DrawBatch& batch, const Vec2& place, float alpha, float unknown54, float depth, const Rect& clip) const;
    void DrawInWorld(DrawBatch& batch, const Vec2& place, float alpha, const Vec3& world, float depth) const;
    void Draw(DrawQueue& queue, const Vec2& place, float alpha, float unknown54, float depth) const;
    void DrawClipped(DrawQueue& queue, const Vec2& place, float alpha, float unknown54, float depth, const Rect& clip) const;
    void DrawInWorld(DrawQueue& queue, const Vec2& place, float alpha, const Vec3& world, float depth) const;

    float transform[4] = {1, 0, 0, 1};
    Color color;
    Vec2 size, textureSize, start;
    int sampler = 10, mode = 0;
    const Texture* texture = nullptr;
    const Texture* mask = nullptr;
    int record = 0;
    Vec2 sizePart, startPart;

private:
    void FillPlace(PictureConstants& constants, const Vec2& place) const;
    bool FillSources(PictureConstants& constants) const;
    unsigned int MakeRecord(DrawQueue& queue) const;
    void Push(DrawQueue& queue, PictureConstants& constants, short flags) const;
};

}
}
