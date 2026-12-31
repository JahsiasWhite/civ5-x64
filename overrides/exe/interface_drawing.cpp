// Draws pictures into batches and queues. Read from the original.
#include "Engine/Drawing.h"

int GetFlag82ee30(unsigned int code); // bits of a DXGI_FORMAT

namespace Engine {
namespace UI {

// The original's table starts with a record that is never given out.
static std::deque<TextureRecord>& TextureRecords()
{
    static std::deque<TextureRecord> records(1);
    return records;
}

unsigned int AddTextureRecord(const TextureRecord& record)
{
    TextureRecords().push_back(record);
    return (unsigned int)TextureRecords().size() - 1;
}

// 00822900
const TextureRecord* GetTextureRecord(unsigned int number)
{
    return number < TextureRecords().size() ? &TextureRecords()[number] : nullptr;
}

// 00688820
PictureConstants& DrawBatch::Allocate()
{
    constants.emplace_back();
    return constants.back();
}

// 006888e0
void DrawBatch::AddCommand(const Rect& rect, const Texture* texture, const Texture* mask, int record, int sampler, unsigned char flags)
{
    Range range;
    range.rect = rect;
    range.owner = owner;
    range.offset = (unsigned int)((constants.size() - 1) * sizeof(PictureConstants));
    range.size = sizeof(PictureConstants);
    ranges.push_back(range);

    Command command;
    command.texture = texture;
    command.mask = mask;
    command.record = (short)record;
    command.sampler = (short)sampler;
    command.range = (unsigned short)(ranges.size() - 1);
    command.flags = flags;
    commands.push_back(command);
}

struct Vec4 {
    float x, y, z, w;
};

// D3DXVec4Transform, for a point
static Vec4 Transform(float x, float y, float z, const float (&m)[4][4])
{
    return {
        x * m[0][0] + y * m[1][0] + z * m[2][0] + m[3][0],
        x * m[0][1] + y * m[1][1] + z * m[2][1] + m[3][1],
        x * m[0][2] + y * m[1][2] + z * m[2][2] + m[3][2],
        x * m[0][3] + y * m[1][3] + z * m[2][3] + m[3][3],
    };
}

// The screen's y goes up.
static Rect Project(const Vec4& first, const Vec4& last, float depth)
{
    const float nearScale = 1 / (first.w + depth), farScale = 1 / (last.w + depth);
    Rect rect;
    rect.left = nearScale * first.x;
    rect.top = farScale * last.y;
    rect.right = farScale * last.x;
    rect.bottom = nearScale * first.y;
    return rect;
}

// False when nothing is left.
static bool ClipToScreen(Rect& rect)
{
    rect.left = rect.left > -1 ? rect.left : -1;
    rect.top = rect.top > -1 ? rect.top : -1;
    rect.right = rect.right < 1 ? rect.right : 1;
    rect.bottom = rect.bottom < 1 ? rect.bottom : 1;
    return rect.left < rect.right && rect.top < rect.bottom;
}

// 00688e80, 00688ab0
void DrawBatch::Submit(const Texture* texture, const Texture* mask, int record, int sampler, unsigned char flags)
{
    const PictureConstants& last = constants.back();
    Rect rect = Project(Transform(last.x, last.y, 0, viewProjection),
        Transform(last.width + last.x, last.height + last.y, 0, viewProjection), 0);
    if (ClipToScreen(rect))
        AddCommand(rect, texture, mask, record, sampler, flags);
    else
        ++skipped;
}

// 00689260, 00689010
void DrawBatch::SubmitInWorld(const Texture* texture, const Texture* mask, int record, int sampler, unsigned char flags)
{
    const PictureConstants& last = constants.back();
    const auto corner = [&](float x, float y) {
        return Transform(last.world[0] + right.x * x - up.x * y, last.world[1] + right.y * x - up.y * y,
            last.world[2] + right.z * x - up.z * y, worldViewProjection);
    };
    Rect rect = Project(corner(last.x, last.y), corner(last.width + last.x, last.height + last.y), last.depth);
    if (ClipToScreen(rect))
        AddCommand(rect, texture, mask, record, sampler, flags);
    else
        ++skipped;
}

// 007e14d0, 00835e40
PictureConstants& DrawQueue::Allocate()
{
    constants.emplace_back();
    return constants.back();
}

// 00832e00
void DrawQueue::Push(unsigned int record, int entryTarget, short flags)
{
    Entry entry;
    entry.record = record;
    entry.target = entryTarget;
    entry.flags = flags;
    entry.offset = (unsigned int)((constants.size() - 1) * sizeof(PictureConstants));
    entry.size = sizeof(PictureConstants);
    entries.push_back(entry);
}

// 0082ca50, 0082bca0
unsigned int DrawQueue::AcquireRecord(DrawRecord** record, short type)
{
    if (records.empty()) {
        records.emplace_back();
        users.push_back(0);
    }
    unsigned int number = 0;
    if (records.size() + 1 < 0x20000) {
        number = (unsigned int)records.size();
        records.emplace_back();
        users.push_back(1);
    }
    // Without room, the original clears the first record and gives that.
    records[number] = DrawRecord();
    records[number].type = type;
    *record = &records[number];
    return number;
}

// 0082a0e0, 00829330
int DrawQueue::ReleaseRecord(unsigned int number)
{
    if (number == 0)
        return 0;
    const int left = --users[number];
    if (left == 0)
        released.push_back(number);
    return left;
}

// 006c38e0
void Picture::Update()
{
    if (!texture)
        return;
    const float width = (float)(unsigned int)texture->width, height = (float)(unsigned int)texture->height;
    startPart = Vec2(start.x / width, start.y / height);
    sizePart = Vec2(textureSize.x / width, textureSize.y / height);
}

// 006c3890. The original counts the texture's users here and in 006c3850; the port keeps textures as long as the interface.
void Picture::SetRecord(int number)
{
    texture = nullptr;
    record = number;
    sizePart = Vec2(1, 1);
    startPart = Vec2(0, 0);
}

// The start of all six
void Picture::FillPlace(PictureConstants& constants, const Vec2& place) const
{
    constants.width = size.x;
    constants.height = size.y;
    constants.x = place.x;
    constants.y = place.y;
    constants.textureWidth = sizePart.x;
    constants.textureHeight = sizePart.y;
    constants.textureX = startPart.x;
    constants.textureY = startPart.y;
    for (int i = 0; i < 4; ++i)
        constants.transform[i] = transform[i];
    constants.color[0] = color.r;
    constants.color[1] = color.g;
    constants.color[2] = color.b;
    constants.color[3] = color.a;
}

static bool FillSource(PictureConstants::Source& source, const Texture& texture)
{
    const TextureRecord* const tiles = GetTextureRecord(texture.tiles);
    const TextureRecord* const index = GetTextureRecord(texture.index);
    if (!tiles || !index)
        return false;
    source.tileSize = texture.tileSize;
    // The processor only looks at the last five bits of a shift, so formats with 32 bits or more give 0.
    source.maximum = (float)(int)((1u << (GetFlag82ee30(tiles->format) & 31)) - 1);
    source.tilesWidth = (float)tiles->width;
    source.tilesHeight = (float)tiles->height;
    source.indexWidth = (float)index->width;
    source.indexHeight = (float)index->height;
    return true;
}

// The end of all six. False if a texture has no record; then nothing is drawn.
bool Picture::FillSources(PictureConstants& constants) const
{
    if (!texture)
        constants.sources[0].tileSize = 0;
    else if (!FillSource(constants.sources[0], *texture))
        return false;
    return !mask || FillSource(constants.sources[1], *mask);
}

// 00983f0c
static const unsigned char s_clippedModes[Picture::MODES] = {4, 5, 6, 7};
static const unsigned char s_worldMode = 8;

static void SetClip(PictureConstants& constants, const Rect& clip)
{
    constants.clipLeft = clip.left;
    constants.clipRight = clip.right;
    constants.clipTop = clip.top;
    constants.clipBottom = clip.bottom;
}

static void SetValues(PictureConstants& constants, float alpha, float unknown54, float depth)
{
    constants.alpha = alpha;
    constants.depth = depth;
    constants.unknown54 = unknown54;
}

static void SetWorld(PictureConstants& constants, float alpha, const Vec3& world, float depth)
{
    constants.world[0] = world.x;
    constants.world[1] = world.y;
    constants.world[2] = world.z;
    SetValues(constants, alpha, 1, depth);
}

// 006c4400
void Picture::Draw(DrawBatch& batch, const Vec2& place, float alpha, float unknown54, float depth) const
{
    PictureConstants& constants = batch.Allocate();
    FillPlace(constants, place);
    SetValues(constants, alpha, unknown54, depth);
    if (FillSources(constants))
        batch.Submit(texture, mask, record, sampler, (unsigned char)mode);
}

// 006c4720
void Picture::DrawClipped(DrawBatch& batch, const Vec2& place, float alpha, float unknown54, float depth, const Rect& clip) const
{
    PictureConstants& constants = batch.Allocate();
    FillPlace(constants, place);
    SetValues(constants, alpha, unknown54, depth);
    SetClip(constants, clip);
    if (FillSources(constants))
        batch.Submit(texture, mask, record, sampler, s_clippedModes[mode]);
}

// 006c4a70
void Picture::DrawInWorld(DrawBatch& batch, const Vec2& place, float alpha, const Vec3& world, float depth) const
{
    PictureConstants& constants = batch.Allocate();
    FillPlace(constants, place);
    SetWorld(constants, alpha, world, depth);
    if (FillSources(constants))
        batch.SubmitInWorld(texture, mask, record, sampler, s_worldMode);
}

// 006c3690
unsigned int Picture::MakeRecord(DrawQueue& queue) const
{
    DrawRecord* made;
    const unsigned int number = queue.AcquireRecord(&made, 0x41);
    if (number == 0)
        return 0;
    made->vertices = queue.vertices;
    made->indices = queue.indices;
    made->count = 2;
    made->textureCount = 2;
    if (texture) {
        made->textures[0] = (unsigned short)texture->tiles;
        made->textures[1] = (unsigned short)texture->index;
        made->samplers[0] = made->samplers[1] = (short)sampler;
    } else if (record) {
        made->textures[1] = (unsigned short)record;
        made->samplers[0] = made->samplers[1] = (short)sampler;
    }
    if (mask) {
        made->textureCount = 4;
        made->textures[2] = (unsigned short)mask->tiles;
        made->textures[3] = (unsigned short)mask->index;
        made->samplers[2] = made->samplers[3] = (short)sampler;
    }
    return number;
}

// The original leaves without giving the record back if a texture has none of its own; so does this.
void Picture::Push(DrawQueue& queue, PictureConstants& constants, short flags) const
{
    const unsigned int number = MakeRecord(queue);
    if (number == 0 || !FillSources(constants))
        return;
    queue.Push(number, queue.target, flags);
    queue.ReleaseRecord(number);
}

// 006c3960
void Picture::Draw(DrawQueue& queue, const Vec2& place, float alpha, float unknown54, float depth) const
{
    PictureConstants& constants = queue.Allocate();
    FillPlace(constants, place);
    SetValues(constants, alpha, unknown54, depth);
    Push(queue, constants, (short)mode);
}

// 006c3cd0
void Picture::DrawClipped(DrawQueue& queue, const Vec2& place, float alpha, float unknown54, float depth, const Rect& clip) const
{
    PictureConstants& constants = queue.Allocate();
    FillPlace(constants, place);
    SetValues(constants, alpha, unknown54, depth);
    SetClip(constants, clip);
    Push(queue, constants, s_clippedModes[mode]);
}

// 006c4070
void Picture::DrawInWorld(DrawQueue& queue, const Vec2& place, float alpha, const Vec3& world, float depth) const
{
    PictureConstants& constants = queue.Allocate();
    FillPlace(constants, place);
    SetWorld(constants, alpha, world, depth);
    Push(queue, constants, s_worldMode);
}

void Picture::Draw(const DrawPass& pass, const Vec2& place, float alpha) const
{
    if (pass.world) {
        if (pass.batch)
            DrawInWorld(*pass.batch, place, alpha, *pass.world, pass.depth);
        else
            DrawInWorld(*pass.queue, place, alpha, *pass.world, pass.depth);
    } else if (pass.clip) {
        if (pass.batch)
            DrawClipped(*pass.batch, place, alpha, pass.unknown54, pass.depth, *pass.clip);
        else
            DrawClipped(*pass.queue, place, alpha, pass.unknown54, pass.depth, *pass.clip);
    } else if (pass.batch) {
        Draw(*pass.batch, place, alpha, pass.unknown54, pass.depth);
    } else {
        Draw(*pass.queue, place, alpha, pass.unknown54, pass.depth);
    }
}

}
}
