// Draws made-up pictures and prints what goes to the renderer, to compare with the original's answers.
// Floats are printed as their bits.
// usage: picture_drawing <script> [expected output]
#include "Engine/Drawing.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>

using namespace Engine::UI;

static std::string s_out;
static void Print(const char* format, ...)
{
    char text[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    s_out += text;
}
static void PrintFloats(const void* data, int count)
{
    for (int i = 0; i < count; ++i) {
        unsigned int bits;
        std::memcpy(&bits, (const char*)data + i * 4, 4);
        Print(" %x", bits == 0x80000000u ? 0 : bits);
    }
}

static FILE* s_file;
static float ReadFloat()
{
    float value = 0;
    if (std::fscanf(s_file, "%f", &value) != 1)
        std::printf("Bad number in the script\n");
    return value;
}
static int ReadInt() { return (int)ReadFloat(); }
static Vec2 ReadVec2()
{
    const float x = ReadFloat();
    return Vec2(x, ReadFloat());
}
static Vec3 ReadVec3()
{
    Vec3 value;
    value.x = ReadFloat();
    value.y = ReadFloat();
    value.z = ReadFloat();
    return value;
}

static std::deque<Texture> s_textures;
static int NumberOf(const Texture* texture)
{
    for (size_t i = 0; i < s_textures.size(); ++i) {
        if (&s_textures[i] == texture)
            return (int)i;
    }
    return -1;
}

static void PrintPicture(const Picture& picture)
{
    Print("picture");
    PrintFloats(picture.transform, 4);
    PrintFloats(&picture.color, 4);
    PrintFloats(&picture.size, 2);
    PrintFloats(&picture.textureSize, 2);
    PrintFloats(&picture.start, 2);
    Print(" %d %d %d %d %d", picture.sampler, picture.mode, NumberOf(picture.texture), NumberOf(picture.mask), picture.record);
}
static void PrintParts(const Picture& picture)
{
    PrintFloats(&picture.sizePart, 2);
    PrintFloats(&picture.startPart, 2);
    Print("\n");
}

int main(int argc, char** argv)
{
    s_file = argc > 1 ? std::fopen(argv[1], "rb") : nullptr;
    if (!s_file) {
        std::printf("Can't open the script\n");
        return 1;
    }
    DrawBatch batch;
    DrawQueue queue;
    batch.owner = 77;
    queue.program = 88;
    queue.indices = 99;
    queue.vertices = 111;
    Picture picture;
    PrintPicture(picture);
    Print("\n");
    char word[32];
    while (std::fscanf(s_file, "%31s", word) == 1) {
        const std::string what = word;
        if (what == "record") {
            TextureRecord record;
            record.width = ReadInt();
            record.height = ReadInt();
            record.format = ReadInt();
            AddTextureRecord(record);
        } else if (what == "texture") {
            Texture texture;
            texture.width = ReadInt();
            texture.height = ReadInt();
            texture.index = ReadInt();
            texture.tiles = ReadInt();
            texture.tileSize = ReadFloat();
            s_textures.push_back(texture);
        } else if (what == "view") {
            for (int i = 0; i < 16; ++i)
                batch.viewProjection[i / 4][i % 4] = ReadFloat();
            for (int i = 0; i < 16; ++i)
                batch.pictureView.viewProjection[i / 4][i % 4] = ReadFloat();
            batch.pictureView.right = ReadVec3();
            batch.pictureView.up = ReadVec3();
        } else if (what == "picture") {
            picture = Picture();
            for (float& value : picture.transform)
                value = ReadFloat();
            picture.color.r = ReadFloat();
            picture.color.g = ReadFloat();
            picture.color.b = ReadFloat();
            picture.color.a = ReadFloat();
            picture.size = ReadVec2();
            picture.textureSize = ReadVec2();
            picture.start = ReadVec2();
            picture.sampler = ReadInt();
            picture.mode = ReadInt();
            picture.record = ReadInt();
            const int texture = ReadInt(), mask = ReadInt();
            picture.texture = texture < 0 ? nullptr : &s_textures[texture];
            picture.mask = mask < 0 ? nullptr : &s_textures[mask];
        } else if (what == "update") {
            picture.Update();
            PrintPicture(picture);
            PrintParts(picture);
        } else if (what == "pool") {
            queue.pool = std::make_shared<DrawRecordPool>();
        } else if (what == "acquire") {
            const int type = ReadInt();
            for (int count = ReadInt(); count > 0; --count) {
                DrawRecord* record = nullptr;
                const unsigned int number = queue.AcquireRecord(&record, (short)type);
                Print("acquire %u %d %d users %d\n", number, record->type, record->count, number ? queue.pool->users[number] : 0);
                record->count = 5;
            }
        } else if (what == "release") {
            for (int number = ReadInt(), last = ReadInt(); number <= last; ++number)
                Print("release %d left %d\n", number, queue.ReleaseRecord((unsigned int)number));
        } else if (what == "recycle") {
            queue.pool->Recycle();
        } else if (what == "setrecord") {
            picture.SetRecord(ReadInt());
            PrintPicture(picture);
            PrintParts(picture);
        } else {
            const bool queued = what[0] == 'q';
            const std::string kind = queued ? what.substr(1) : what;
            const Vec2 place = ReadVec2();
            const float alpha = ReadFloat(), unknown54 = ReadFloat(), depth = ReadFloat();
            const size_t commands = batch.commands.size(), entries = queue.entries.size();
            if (kind == "draw") {
                if (queued)
                    picture.Draw(queue, place, alpha, unknown54, depth);
                else
                    picture.Draw(batch, place, alpha, unknown54, depth);
            } else if (kind == "clipped") {
                Rect clip;
                clip.left = ReadFloat();
                clip.top = ReadFloat();
                clip.right = ReadFloat();
                clip.bottom = ReadFloat();
                if (queued)
                    picture.DrawClipped(queue, place, alpha, unknown54, depth, clip);
                else
                    picture.DrawClipped(batch, place, alpha, unknown54, depth, clip);
            } else if (kind == "world") {
                const Vec3 world = ReadVec3();
                if (queued)
                    picture.DrawInWorld(queue, place, alpha, world, depth);
                else
                    picture.DrawInWorld(batch, place, alpha, world, depth);
            } else {
                std::printf("Unknown word in the script: %s\n", word);
                return 1;
            }
            Print("%s", word);
            PrintFloats(&(queued ? queue.constants : batch.constants).Last<PictureConstants>(), sizeof(PictureConstants) / 4);
            if (!queued) {
                Print(" skipped %d", batch.skipped);
                if (batch.commands.size() > commands) {
                    const DrawBatch::Command& command = batch.commands.back();
                    const DrawBatch::Range& range = batch.ranges.back();
                    Print(" command %d %d %d %d %d %d range", NumberOf(command.texture), NumberOf(command.mask), command.record,
                        command.sampler, command.range, command.flags);
                    PrintFloats(&range.rect, 4);
                    Print(" %d %u %d %d", range.owner, range.offset, range.size, range.flags);
                }
            } else {
                const DrawRecord& record = queue.pool->records.back();
                Print(" record %d %d %d %d", record.type, record.indices, record.vertices, record.count);
                for (int i = 0; i < 4; ++i)
                    Print(" %d,%d", record.textures[i], record.samplers[i]);
                Print(" %d users %d", record.textureCount, queue.pool->users.back());
                if (queue.entries.size() > entries) {
                    const DrawQueue::Entry& entry = queue.entries.back();
                    Print(" entry %u %d %d %u %d", entry.record, entry.program, entry.flags, entry.offset, entry.size);
                }
            }
            Print("\n");
        }
    }
    std::fclose(s_file);
    if (argc < 3) {
        std::fputs(s_out.c_str(), stdout);
        return 0;
    }

    std::string expected;
    if (FILE* const file = std::fopen(argv[2], "rb")) {
        char buffer[4096];
        while (const size_t read = std::fread(buffer, 1, sizeof(buffer), file))
            expected.append(buffer, read);
        std::fclose(file);
    }
    size_t line = 1;
    for (size_t i = 0; i < s_out.size() || i < expected.size(); ++i) {
        if (i >= s_out.size() || i >= expected.size() || s_out[i] != expected[i]) {
            std::printf("FAILED: line %d differs from the original's\n", (int)line);
            return 1;
        }
        line += s_out[i] == '\n';
    }
    std::printf("OK: %d lines, the same as the original's\n", (int)line - 1);
    return 0;
}
