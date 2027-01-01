#include "renderer.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>

using namespace Engine::UI;

bool Renderer::Check(HRESULT result, const char* what)
{
    if (SUCCEEDED(result))
        return true;
    char text[200];
    std::snprintf(text, sizeof(text), "DirectX 11 can't %s (%08lx).", what, (unsigned long)result);
    m_log(text);
    return false;
}

bool Renderer::Open(HWND window, int width, int height, int samples, bool waitsForScreen, HMODULE original, void (*log)(const char* text))
{
    m_log = log;
    m_width = width;
    m_height = height;
    m_waitsForScreen = waitsForScreen;
    return MakeDevice() && MakeSurface(window, width, height, samples) && MakePrograms(original) && MakeStates() && MakeShapes();
}

// f_008215c0, without the makers' own libraries
bool Renderer::MakeDevice()
{
    static const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    return Check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, ARRAYSIZE(levels), D3D11_SDK_VERSION,
        &m_device, nullptr, &m_context), "find graphics hardware");
}

// 0082e330 and f_00827f70, in a window
bool Renderer::MakeSurface(HWND window, int width, int height, int samples)
{
    const DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
    samples = std::max(samples, 1);
    UINT levels = 0;
    m_device->CheckMultisampleQualityLevels(format, samples, &levels);
    if (levels == 0) {
        char text[100];
        std::snprintf(text, sizeof(text), "%dxMSAA not supported on this HW.  MSAA will be disabled.", samples);
        m_log(text);
        samples = 1;
    }
    DXGI_SWAP_CHAIN_DESC settings = {};
    settings.BufferDesc.Width = width;
    settings.BufferDesc.Height = height;
    settings.BufferDesc.RefreshRate = {60, 1};
    settings.BufferDesc.Format = format;
    settings.SampleDesc.Count = samples;
    settings.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    settings.BufferCount = 1;
    settings.OutputWindow = window;
    settings.Windowed = TRUE;
    Com<IDXGIDevice> device;
    Com<IDXGIAdapter> adapter;
    Com<IDXGIFactory> factory;
    if (!Check(m_device.As(&device), "reach the graphics hardware") || !Check(device->GetAdapter(&adapter), "reach the graphics hardware")
        || !Check(adapter->GetParent(__uuidof(IDXGIFactory), reinterpret_cast<void**>(factory.GetAddressOf())), "reach the graphics hardware")
        || !Check(factory->CreateSwapChain(m_device.Get(), &settings, &m_swapChain), "draw in the window"))
        return false;
    factory->MakeWindowAssociation(window, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
    Com<ID3D11Texture2D> surface;
    return Check(m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(surface.GetAddressOf())), "draw in the window")
        && Check(m_device->CreateRenderTargetView(surface.Get(), nullptr, &m_target), "draw in the window");
}

// f_008218d0
#define FLOATS3 DXGI_FORMAT_R32G32B32_FLOAT
#define FLOATS2 DXGI_FORMAT_R32G32_FLOAT
static const D3D11_INPUT_ELEMENT_DESC s_pictureVertex[] = {
    {"POSITION", 0, FLOATS3, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 0, FLOATS2, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 1, FLOATS2, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
    {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0},
};
static const D3D11_INPUT_ELEMENT_DESC s_gridVertex[] = {
    {"POSITION", 0, FLOATS3, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 0, FLOATS2, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
    {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
    {"BLENDINDICES", 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
};

// Where the shaders are in the original: f_007e6640. For hardware of level 10.0, 10.1 and 11.
struct ShaderPair {
    unsigned int vertex[3], pixel[3];
};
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
static const struct {
    int number;
    const ShaderPair* pairs;
    size_t count;
    const D3D11_INPUT_ELEMENT_DESC* vertex;
    unsigned int constants, camera;
} s_programs[] = {
    {PICTURE_PROGRAM, s_pictureShaders, ARRAYSIZE(s_pictureShaders), s_pictureVertex, sizeof(PictureConstants), sizeof(CameraConstants)},
    {GRID_PROGRAM, s_gridShaders, ARRAYSIZE(s_gridShaders), s_gridVertex, sizeof(GridConstants), sizeof(CameraConstants)},
    {LINE_PROGRAM, s_lineShaders, ARRAYSIZE(s_lineShaders), s_pictureVertex, sizeof(LineConstants), sizeof(InterfaceFrame::lines)},
};

// Null if no shader is there, as in another version of the game.
static const unsigned char* FindShader(HMODULE original, unsigned int address, unsigned int* size)
{
    const unsigned char* const image = reinterpret_cast<const unsigned char*>((ULONG_PTR)original & ~(ULONG_PTR)3);
    const IMAGE_NT_HEADERS32* const headers = reinterpret_cast<const IMAGE_NT_HEADERS32*>(image + reinterpret_cast<const IMAGE_DOS_HEADER*>(image)->e_lfanew);
    const unsigned int at = address - 0x400000, end = headers->OptionalHeader.SizeOfImage;
    if (at + 32 > end || std::memcmp(image + at, "DXBC", 4) != 0)
        return nullptr;
    std::memcpy(size, image + at + 24, sizeof(*size));
    return *size <= end - at ? image + at : nullptr;
}

bool Renderer::MakePrograms(HMODULE original)
{
    if (!original) {
        m_log("CivilizationV_DX11.exe can't be read.");
        return false;
    }
    const D3D_FEATURE_LEVEL level = m_device->GetFeatureLevel();
    const int set = level >= D3D_FEATURE_LEVEL_11_0 ? 2 : level >= D3D_FEATURE_LEVEL_10_1 ? 1 : 0;
    for (const auto& source : s_programs) {
        Program& program = m_programs[source.number];
        for (size_t i = 0; i < source.count; ++i) {
            unsigned int vertexSize, pixelSize;
            const unsigned char* const vertex = FindShader(original, source.pairs[i].vertex[set], &vertexSize);
            const unsigned char* const pixel = FindShader(original, source.pairs[i].pixel[set], &pixelSize);
            if (!vertex || !pixel) {
                m_log("CivilizationV_DX11.exe is another version: its shaders aren't where they should be.");
                return false;
            }
            Com<ID3D11VertexShader> vertexShader;
            Com<ID3D11PixelShader> pixelShader;
            Com<ID3D11InputLayout> layout;
            if (!Check(m_device->CreateVertexShader(vertex, vertexSize, nullptr, &vertexShader), "use the game's shaders")
                || !Check(m_device->CreatePixelShader(pixel, pixelSize, nullptr, &pixelShader), "use the game's shaders")
                || !Check(m_device->CreateInputLayout(source.vertex, 4, vertex, vertexSize, &layout), "use the game's shaders"))
                return false;
            program.vertexShaders.push_back(vertexShader);
            program.pixelShaders.push_back(pixelShader);
            program.layouts.push_back(layout);
        }
        if (!MakeUpdatedBuffer(source.constants, D3D11_BIND_CONSTANT_BUFFER, &program.constants)
            || !MakeUpdatedBuffer(source.camera, D3D11_BIND_CONSTANT_BUFFER, &program.camera))
            return false;
    }
    return true;
}

bool Renderer::MakeStates()
{
    // Number 8 of f_008244d0
    D3D11_BLEND_DESC blend = {};
    blend.RenderTarget[0] = {TRUE, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_BLEND_ONE, D3D11_BLEND_ONE,
        D3D11_BLEND_OP_ADD, D3D11_COLOR_WRITE_ENABLE_ALL};
    // Number 9 of f_008282d0
    D3D11_RASTERIZER_DESC raster = {};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    raster.FrontCounterClockwise = TRUE;
    raster.DepthClipEnable = TRUE;
    DXGI_SWAP_CHAIN_DESC surface;
    m_swapChain->GetDesc(&surface);
    raster.MultisampleEnable = surface.SampleDesc.Count > 1;
    D3D11_DEPTH_STENCIL_DESC depth = {};
    depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    depth.BackFace = depth.FrontFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_COMPARISON_ALWAYS};
    if (!Check(m_device->CreateBlendState(&blend, &m_blend), "blend") || !Check(m_device->CreateRasterizerState(&raster, &m_raster), "draw triangles")
        || !Check(m_device->CreateDepthStencilState(&depth, &m_depth), "draw without depth"))
        return false;

    // f_008247c0
    static const struct { int filter, address; unsigned int steps; int compare; } samplers[SAMPLERS] = {
        {0x15, 1, 0, 1}, {0x14, 1, 0, 1}, {0x15, 1, 0, 1}, {0x15, 3, 0, 1}, {0x14, 3, 0, 1}, {0x15, 3, 0, 1}, {0x15, 1, 8, 1},
        {0x15, 1, 8, 1}, {0x15, 3, 8, 1}, {0x0, 1, 0, 1}, {0x0, 3, 0, 1}, {0x0, 3, 0, 1}, {0x95, 3, 0, 4},
    };
    for (int i = 0; i < SAMPLERS; ++i) {
        D3D11_SAMPLER_DESC sampler = {};
        sampler.Filter = (D3D11_FILTER)samplers[i].filter;
        sampler.AddressU = sampler.AddressV = sampler.AddressW = (D3D11_TEXTURE_ADDRESS_MODE)samplers[i].address;
        sampler.MaxAnisotropy = samplers[i].steps;
        sampler.ComparisonFunc = (D3D11_COMPARISON_FUNC)samplers[i].compare;
        sampler.MaxLOD = FLT_MAX;
        if (!Check(m_device->CreateSamplerState(&sampler, &m_samplers[i]), "read textures"))
            return false;
    }
    return true;
}

bool Renderer::MakeBuffer(const void* data, unsigned int size, D3D11_BIND_FLAG kind, Com<ID3D11Buffer>* buffer)
{
    const CD3D11_BUFFER_DESC settings(size, kind, D3D11_USAGE_IMMUTABLE);
    const D3D11_SUBRESOURCE_DATA start = {data, 0, 0};
    return Check(m_device->CreateBuffer(&settings, &start, buffer->ReleaseAndGetAddressOf()), "make a buffer");
}

bool Renderer::MakeUpdatedBuffer(unsigned int size, D3D11_BIND_FLAG kind, Com<ID3D11Buffer>* buffer)
{
    const CD3D11_BUFFER_DESC settings(size, kind, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
    return Check(m_device->CreateBuffer(&settings, nullptr, buffer->ReleaseAndGetAddressOf()), "make a buffer");
}

void Renderer::Fill(ID3D11Buffer* buffer, const void* data, size_t size)
{
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (FAILED(m_context->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
        return;
    std::memcpy(mapped.pData, data, size);
    m_context->Unmap(buffer, 0);
}

// f_0067d270, f_006a5300
bool Renderer::MakeShapes()
{
    struct GridVertex {
        Vec3 place;
        Vec2 texture;
        unsigned int color;
        unsigned char part, second, first, unused;
    };
    static_assert(sizeof(GridVertex) == 0x1c, "The shader's layout");
    LineVertex square[4];
    GridVertex grid[GridConstants::PARTS * 4];
    unsigned int squareIndices[] = {2, 1, 0, 3, 1, 2}, gridIndices[GridConstants::PARTS * 6];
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
    return MakeBuffer(square, sizeof(square), D3D11_BIND_VERTEX_BUFFER, &m_vertices[SQUARE])
        && MakeBuffer(squareIndices, sizeof(squareIndices), D3D11_BIND_INDEX_BUFFER, &m_indices[SQUARE])
        && MakeBuffer(grid, sizeof(grid), D3D11_BIND_VERTEX_BUFFER, &m_vertices[GRID_SQUARES])
        && MakeBuffer(gridIndices, sizeof(gridIndices), D3D11_BIND_INDEX_BUFFER, &m_indices[GRID_SQUARES])
        && MakeUpdatedBuffer(4 * sizeof(LineVertex), D3D11_BIND_VERTEX_BUFFER, &m_lineVertices);
}

// The part of f_00821e20 for flat pictures. The original can also read them as sRGB, which the interface doesn't.
void Renderer::AddTexture(unsigned int record, const Engine::TextureFile& file)
{
    const CD3D11_TEXTURE2D_DESC settings((DXGI_FORMAT)file.format, file.width, file.height, 1, (UINT)file.levels.size());
    std::vector<D3D11_SUBRESOURCE_DATA> levels;
    for (const Engine::TextureFile::Level& level : file.levels)
        levels.push_back({file.data.data() + level.offset, level.pitch, 0});
    Com<ID3D11Texture2D> texture;
    Com<ID3D11ShaderResourceView> view;
    if (Check(m_device->CreateTexture2D(&settings, levels.data(), &texture), "make a texture")
        && Check(m_device->CreateShaderResourceView(texture.Get(), nullptr, &view), "make a texture"))
        m_textures[record] = view;
}

// f_00825670
void Renderer::DrawEntry(const DrawQueue& queue, const DrawQueue::Entry& entry)
{
    const DrawRecord& record = queue.pool->records[entry.record];
    Program& program = m_programs.at(entry.program);
    if (record.textureCount) {
        ID3D11ShaderResourceView* views[4] = {};
        ID3D11SamplerState* samplers[4] = {};
        for (int i = 0; i < record.textureCount; ++i) {
            const auto found = m_textures.find(record.textures[i]);
            views[i] = found == m_textures.end() ? nullptr : found->second.Get();
            samplers[i] = m_samplers[record.samplers[i]].Get();
        }
        m_context->PSSetShaderResources(0, record.textureCount, views);
        m_context->PSSetSamplers(0, record.textureCount, samplers);
    }
    Fill(program.constants.Get(), &queue.constants.bytes[entry.offset], entry.size);
    ID3D11Buffer* const buffers[] = {program.constants.Get(), program.camera.Get()};
    m_context->VSSetConstantBuffers(0, 2, buffers);
    m_context->PSSetConstantBuffers(0, 2, buffers);
    m_context->VSSetShader(program.vertexShaders.at(entry.flags).Get(), nullptr, 0);
    m_context->PSSetShader(program.pixelShaders.at(entry.flags).Get(), nullptr, 0);
    m_context->IASetInputLayout(program.layouts.at(entry.flags).Get());

    ID3D11Buffer* vertices = m_vertices[record.vertices].Get();
    if (record.line) {
        vertices = m_lineVertices.Get();
        Fill(vertices, record.line, 4 * sizeof(LineVertex));
    }
    const UINT size = record.vertices == GRID_SQUARES ? 0x1c : sizeof(LineVertex), start = 0;
    m_context->IASetVertexBuffers(0, 1, &vertices, &size, &start);
    m_context->IASetIndexBuffer(m_indices[record.indices].Get(), DXGI_FORMAT_R32_UINT, 0);
    m_context->DrawIndexed(record.count * 3, 0, 0);
}

// f_008268d0
void Renderer::Draw(const InterfaceFrame& frame)
{
    Fill(m_programs[PICTURE_PROGRAM].camera.Get(), &frame.pictures, sizeof(frame.pictures));
    Fill(m_programs[GRID_PROGRAM].camera.Get(), &frame.grids, sizeof(frame.grids));
    Fill(m_programs[LINE_PROGRAM].camera.Get(), frame.lines, sizeof(frame.lines));
    const float factors[4] = {}, clear[4] = {0.2f, 0.2f, 0.2f, 1}; // 0067d1f0
    const D3D11_VIEWPORT all = {0, 0, (float)m_width, (float)m_height, 0, 1};
    m_context->RSSetViewports(1, &all);
    m_context->OMSetRenderTargets(1, m_target.GetAddressOf(), nullptr);
    m_context->ClearRenderTargetView(m_target.Get(), clear);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->OMSetDepthStencilState(m_depth.Get(), 0);
    m_context->RSSetState(m_raster.Get());
    m_context->OMSetBlendState(m_blend.Get(), factors, 0xffffffff);
    for (const InterfaceFrame::Batch& batch : frame.batches) {
        for (size_t i = batch.first; i < batch.end; ++i)
            DrawEntry(*batch.queue, batch.queue->entries[i]);
    }
}

// f_008255d0
bool Renderer::Present()
{
    return m_swapChain->Present(m_waitsForScreen ? 1 : 0, 0) != DXGI_ERROR_DEVICE_REMOVED;
}

bool Renderer::ReadPixels(std::vector<unsigned char>* pixels)
{
    Com<ID3D11Resource> surface;
    Com<ID3D11Texture2D> plain, copy;
    m_target->GetResource(&surface);
    CD3D11_TEXTURE2D_DESC settings(DXGI_FORMAT_R8G8B8A8_UNORM, m_width, m_height, 1, 1, 0);
    if (!Check(m_device->CreateTexture2D(&settings, nullptr, &plain), "read the picture"))
        return false;
    settings.Usage = D3D11_USAGE_STAGING;
    settings.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (!Check(m_device->CreateTexture2D(&settings, nullptr, &copy), "read the picture"))
        return false;
    DXGI_SWAP_CHAIN_DESC made;
    m_swapChain->GetDesc(&made);
    if (made.SampleDesc.Count > 1)
        m_context->ResolveSubresource(plain.Get(), 0, surface.Get(), 0, settings.Format);
    else
        m_context->CopyResource(plain.Get(), surface.Get());
    m_context->CopyResource(copy.Get(), plain.Get());
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (!Check(m_context->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &mapped), "read the picture"))
        return false;
    pixels->resize((size_t)m_width * m_height * 4);
    for (int y = 0; y < m_height; ++y)
        std::memcpy(&(*pixels)[(size_t)y * m_width * 4], (const unsigned char*)mapped.pData + (size_t)y * mapped.RowPitch, (size_t)m_width * 4);
    m_context->Unmap(copy.Get(), 0);
    return true;
}
