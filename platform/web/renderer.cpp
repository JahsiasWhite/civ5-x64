#include "renderer.h"
#include <cstdio>
#include <cstring>
#include <memory>

using namespace Engine::UI;

// Functions of renderer.js
#define PAGE(name) __attribute__((import_module("page"), import_name(name))) void
PAGE("addProgram") PageAddProgram(int program, int flags, const void* vertex, unsigned int vertexSize, const void* pixel, unsigned int pixelSize,
    const VertexPart* parts, int partCount, unsigned int stride);
PAGE("addSampler") PageAddSampler(int number, int filter, int address);
PAGE("addShape") PageAddShape(int number, const void* vertices, unsigned int verticesSize, const void* indices, unsigned int indicesSize);
PAGE("addTexture") PageAddTexture(unsigned int record, unsigned int format, unsigned int width, unsigned int height, const Engine::TextureFile::Level* levels,
    size_t levelCount, const void* data, size_t size);
PAGE("draw") DrawEntries(const void* constants, size_t constantsSize, const void* lines, size_t linesSize, const void* entries, size_t entryCount);

enum { ALIGNMENT = 256 }; // WebGPU's, for constants

// The original's file, where addresses are those it has in memory
class OriginalFile {
public:
    explicit OriginalFile(const std::string& path) : m_file(std::fopen(path.c_str(), "rb"), std::fclose)
    {
        unsigned int start = 0;
        unsigned short count = 0, optional = 0;
        if (!m_file || !Read(0x3c, &start, 4) || !Read(start + 6, &count, 2) || !Read(start + 20, &optional, 2))
            return;
        m_sections.resize(count);
        for (int i = 0; i < count; ++i) {
            if (!Read(start + 24 + optional + i * 40 + 8, &m_sections[i], sizeof(Section)))
                m_sections[i] = {};
        }
    }
    bool IsOpen() const { return !m_sections.empty(); }

    // Empty if no shader is there, as in another version of the game.
    std::vector<unsigned char> ReadShader(unsigned int address) const
    {
        const unsigned int at = address - SHADER_BASE;
        for (const Section& section : m_sections) {
            if (at < section.address || at - section.address >= section.fileSize)
                continue;
            const unsigned int offset = at - section.address + section.fileOffset, left = section.fileSize - (at - section.address);
            unsigned char header[28];
            unsigned int size;
            if (!Read(offset, header, sizeof(header)) || std::memcmp(header, "DXBC", 4) != 0)
                return {};
            std::memcpy(&size, header + 24, 4);
            std::vector<unsigned char> shader(size <= left ? size : 0);
            return Read(offset, shader.data(), shader.size()) ? shader : std::vector<unsigned char>();
        }
        return {};
    }

private:
    struct Section {
        unsigned int size, address, fileSize, fileOffset;
    };
    bool Read(unsigned int offset, void* data, size_t size) const
    {
        return std::fseek(m_file.get(), offset, SEEK_SET) == 0 && std::fread(data, 1, size, m_file.get()) == size;
    }
    std::unique_ptr<std::FILE, int (*)(std::FILE*)> m_file;
    std::vector<Section> m_sections;
};

bool Renderer::Open(const std::string& game, void (*log)(const char* text))
{
    const OriginalFile original(game + "/CivilizationV_DX11.exe");
    if (!original.IsOpen()) {
        log("CivilizationV_DX11.exe can't be read.");
        return false;
    }
    for (const InterfaceProgram& program : g_interfacePrograms) {
        for (size_t i = 0; i < program.count; ++i) {
            // Those for level 10.0: they have the fewest kinds of instructions.
            const std::vector<unsigned char> vertex = original.ReadShader(program.pairs[i].vertex[0]), pixel = original.ReadShader(program.pairs[i].pixel[0]);
            if (vertex.empty() || pixel.empty()) {
                log("CivilizationV_DX11.exe is another version: its shaders aren't where they should be.");
                return false;
            }
            PageAddProgram(program.number, (int)i, vertex.data(), vertex.size(), pixel.data(), pixel.size(), program.vertex, VERTEX_PARTS, program.vertexSize);
        }
    }
    for (int i = 0; i < SAMPLERS; ++i)
        PageAddSampler(i, g_samplers[i].filter, g_samplers[i].address);
    const InterfaceShapes shapes;
    PageAddShape(SQUARE, shapes.square, sizeof(shapes.square), shapes.squareIndices, sizeof(shapes.squareIndices));
    PageAddShape(GRID_SQUARES, shapes.grid, sizeof(shapes.grid), shapes.gridIndices, sizeof(shapes.gridIndices));
    return true;
}

void Renderer::AddTexture(unsigned int record, const Engine::TextureFile& file)
{
    PageAddTexture(record, file.format, file.width, file.height, file.levels.data(), file.levels.size(), file.data.data(), file.data.size());
}

unsigned int Renderer::AddConstants(const void* data, size_t size)
{
    const size_t start = m_constants.size();
    m_constants.resize(start + (size + ALIGNMENT - 1) / ALIGNMENT * ALIGNMENT);
    std::memcpy(&m_constants[start], data, size);
    return (unsigned int)start;
}

// f_008268d0, f_00825670
void Renderer::Draw(const InterfaceFrame& frame)
{
    m_constants.clear();
    m_lines.clear();
    m_entries.clear();
    const unsigned int pictures = AddConstants(&frame.pictures, sizeof(frame.pictures)), grids = AddConstants(&frame.grids, sizeof(frame.grids)),
        lines = AddConstants(frame.lines, sizeof(frame.lines));
    for (const InterfaceFrame::Batch& batch : frame.batches) {
        for (size_t i = batch.first; i < batch.end; ++i) {
            const DrawQueue::Entry& source = batch.queue->entries[i];
            const DrawRecord& record = batch.queue->pool->records[source.record];
            Entry entry = {source.program, source.flags, AddConstants(&batch.queue->constants.bytes[source.offset], source.size),
                source.program == GRID_PROGRAM ? grids : source.program == LINE_PROGRAM ? lines : pictures, record.vertices, record.indices, -1,
                record.count * 3, record.textureCount, {}, {}};
            if (record.line) {
                entry.line = (int)(m_lines.size() * sizeof(LineVertex));
                m_lines.insert(m_lines.end(), record.line, record.line + 4);
            }
            for (int j = 0; j < record.textureCount; ++j) {
                entry.textures[j] = record.textures[j];
                entry.samplers[j] = record.samplers[j];
            }
            m_entries.push_back(entry);
        }
    }
    DrawEntries(m_constants.data(), m_constants.size(), m_lines.data(), m_lines.size() * sizeof(LineVertex), m_entries.data(), m_entries.size());
}
