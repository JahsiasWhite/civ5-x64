// Draws pictures into batches and queues. Read from the original.
#include "Engine/Drawing.h"
#include <algorithm>
#include <cmath>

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

unsigned short DrawBatch::AddRange(const Rect& rect)
{
    Range range;
    range.rect = rect;
    range.owner = owner;
    range.offset = constants.LastOffset();
    range.size = constants.LastSize();
    ranges.push_back(range);
    return (unsigned short)(ranges.size() - 1);
}

// 006888e0
void DrawBatch::AddCommand(const Rect& rect, const Texture* texture, const Texture* mask, int record, int sampler, unsigned char flags)
{
    Command command;
    command.texture = texture;
    command.mask = mask;
    command.record = (short)record;
    command.sampler = (short)sampler;
    command.range = AddRange(rect);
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

// 00688ab0
Rect DrawBatch::ProjectOnScreen(const GridConstants::Part& place) const
{
    return Project(Transform(place.x, place.y, 0, viewProjection),
        Transform(place.width + place.x, place.height + place.y, 0, viewProjection), 0);
}

// 00689010
Rect DrawBatch::ProjectInWorld(const WorldView& view, const GridConstants::Part& place, const float (&world)[3], float depth)
{
    const auto corner = [&](float x, float y) {
        return Transform(world[0] + view.right.x * x - view.up.x * y, world[1] + view.right.y * x - view.up.y * y,
            world[2] + view.right.z * x - view.up.z * y, view.viewProjection);
    };
    return Project(corner(place.x, place.y), corner(place.width + place.x, place.height + place.y), depth);
}

// 00688e80
void DrawBatch::Submit(const Texture* texture, const Texture* mask, int record, int sampler, unsigned char flags)
{
    const PictureConstants& last = constants.Last<PictureConstants>();
    Rect rect = ProjectOnScreen({last.width, last.height, last.x, last.y});
    if (ClipToScreen(rect))
        AddCommand(rect, texture, mask, record, sampler, flags);
    else
        ++skipped;
}

// 00689260
void DrawBatch::SubmitInWorld(const Texture* texture, const Texture* mask, int record, int sampler, unsigned char flags)
{
    const PictureConstants& last = constants.Last<PictureConstants>();
    Rect rect = ProjectInWorld(pictureView, {last.width, last.height, last.x, last.y}, last.world, last.depth);
    if (ClipToScreen(rect))
        AddCommand(rect, texture, mask, record, sampler, flags);
    else
        ++skipped;
}

// 00688b80: what all nine parts cover.
static GridConstants::Part GetBounds(const GridConstants& constants)
{
    const GridConstants::Part& first = constants.places[0];
    float left = first.x, top = first.y, right = first.width + first.x, bottom = first.height + first.y;
    for (const GridConstants::Part& part : constants.places) {
        left = std::min(left, part.x);
        top = std::min(top, part.y);
        right = std::max(right, part.width + part.x);
        bottom = std::max(bottom, part.height + part.y);
    }
    return {right - left, bottom - top, left, top};
}

// 00688990
void DrawBatch::AddGrid(Rect rect, const Texture* texture, unsigned char flags)
{
    if (!ClipToScreen(rect)) {
        ++skipped;
        return;
    }
    GridCommand command;
    command.texture = texture;
    command.range = AddRange(rect);
    command.flags = flags;
    grids.push_back(command);
}

// 00688f10
void DrawBatch::SubmitGrid(const Texture* texture, unsigned char flags)
{
    AddGrid(ProjectOnScreen(GetBounds(constants.Last<GridConstants>())), texture, flags);
}

// 00689340
void DrawBatch::SubmitGridInWorld(const Texture* texture, unsigned char flags)
{
    const GridConstants& last = constants.Last<GridConstants>();
    AddGrid(ProjectInWorld(gridView, GetBounds(last), last.world, last.depth), texture, flags);
}

// f_00688ce0, f_00688850
void DrawBatch::SubmitLine(const LineVertex* vertices, const Vec2& start, const Vec2& end, float width, unsigned char flags)
{
    const float x = end.x - start.x, y = end.y - start.y;
    const float scale = (float)(width / std::sqrt((double)y * y + (double)x * x));
    // The width, along the line
    const float moreX = scale * x, moreY = scale * y;
    const float fromX = start.x - moreX, toX = end.x + moreX, fromY = start.y - moreY, toY = end.y + moreY;
    const float left = toX > fromX ? fromX : toX, right = fromX > toX ? fromX : toX;
    const float top = toY > fromY ? fromY : toY, bottom = fromY > toY ? fromY : toY;
    const LineConstants& last = constants.Last<LineConstants>();
    // The original gives the edges where a size and a place belong, so it can leave out lines that show.
    Rect rect = ProjectOnScreen({left - std::fabs(moreY) + last.x, top - std::fabs(moreX) + last.y,
        std::fabs(moreY) + right + last.x, std::fabs(moreX) + bottom + last.y});
    if (!ClipToScreen(rect)) {
        ++skipped;
        return;
    }
    LineCommand command;
    command.vertices = vertices;
    command.range = AddRange(rect);
    command.flags = flags;
    lines.push_back(command);
}

// 00832e00
void DrawQueue::Push(unsigned int record, int entryProgram, short flags)
{
    Entry entry;
    entry.record = record;
    entry.program = entryProgram;
    entry.flags = flags;
    entry.offset = constants.LastOffset();
    entry.size = constants.LastSize();
    entries.push_back(entry);
}

// 0082ca50, 0082bca0
unsigned int DrawQueue::AcquireRecord(DrawRecord** record, short type)
{
    std::deque<DrawRecord>& records = pool->records;
    std::vector<int>& users = pool->users;
    if (records.empty()) {
        records.emplace_back();
        users.push_back(0);
    }
    unsigned int number = 0;
    if (!pool->unused.empty()) {
        number = pool->unused.back();
        pool->unused.pop_back();
        users[number] = 1;
    } else if (records.size() + 1 < 0x20000) {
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
    const int left = --pool->users[number];
    if (left == 0)
        pool->released[pool->frame].push_back(number);
    return left;
}

// f_008293c0, f_0082a900
void DrawRecordPool::Recycle()
{
    frame = (frame + 3) % 4;
    unused.insert(unused.end(), released[frame].begin(), released[frame].end());
    released[frame].clear();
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

// 006c4dc0
void Picture::SetTexture(const Texture* value)
{
    texture = value;
    record = 0;
    Update();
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
    const TextureRecord* const index = GetTextureRecord(texture.index);
    const TextureRecord* const tiles = GetTextureRecord(texture.tiles);
    if (!index || !tiles)
        return false;
    source.tileSize = texture.tileSize;
    // The processor only looks at the last five bits of a shift, so formats with 32 bits or more give 0.
    source.maximum = (float)(int)((1u << (GetFlag82ee30(index->format) & 31)) - 1);
    source.indexWidth = (float)index->width;
    source.indexHeight = (float)index->height;
    source.tilesWidth = (float)tiles->width;
    source.tilesHeight = (float)tiles->height;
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
    PictureConstants& constants = batch.constants.Add<PictureConstants>();
    FillPlace(constants, place);
    SetValues(constants, alpha, unknown54, depth);
    if (FillSources(constants))
        batch.Submit(texture, mask, record, sampler, (unsigned char)mode);
}

// 006c4720
void Picture::DrawClipped(DrawBatch& batch, const Vec2& place, float alpha, float unknown54, float depth, const Rect& clip) const
{
    PictureConstants& constants = batch.constants.Add<PictureConstants>();
    FillPlace(constants, place);
    SetValues(constants, alpha, unknown54, depth);
    SetClip(constants, clip);
    if (FillSources(constants))
        batch.Submit(texture, mask, record, sampler, s_clippedModes[mode]);
}

// 006c4a70
void Picture::DrawInWorld(DrawBatch& batch, const Vec2& place, float alpha, const Vec3& world, float depth) const
{
    PictureConstants& constants = batch.constants.Add<PictureConstants>();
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
        made->textures[0] = (unsigned short)texture->index;
        made->textures[1] = (unsigned short)texture->tiles;
        made->samplers[0] = made->samplers[1] = (short)sampler;
    } else if (record) {
        made->textures[1] = (unsigned short)record;
        made->samplers[0] = made->samplers[1] = (short)sampler;
    }
    if (mask) {
        made->textureCount = 4;
        made->textures[2] = (unsigned short)mask->index;
        made->textures[3] = (unsigned short)mask->tiles;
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
    queue.Push(number, queue.program, flags);
    queue.ReleaseRecord(number);
}

// f_006c3960
void Picture::Draw(DrawQueue& queue, const Vec2& place, float alpha, float unknown54, float depth) const
{
    PictureConstants& constants = queue.constants.Add<PictureConstants>();
    FillPlace(constants, place);
    SetValues(constants, alpha, unknown54, depth);
    Push(queue, constants, (short)mode);
}

// 006c3cd0
void Picture::DrawClipped(DrawQueue& queue, const Vec2& place, float alpha, float unknown54, float depth, const Rect& clip) const
{
    PictureConstants& constants = queue.constants.Add<PictureConstants>();
    FillPlace(constants, place);
    SetValues(constants, alpha, unknown54, depth);
    SetClip(constants, clip);
    Push(queue, constants, s_clippedModes[mode]);
}

// 006c4070
void Picture::DrawInWorld(DrawQueue& queue, const Vec2& place, float alpha, const Vec3& world, float depth) const
{
    PictureConstants& constants = queue.constants.Add<PictureConstants>();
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
