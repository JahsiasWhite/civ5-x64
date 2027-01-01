// Draws the interface with DirectX 11 and the game's own shaders.
#pragma once
#include "Engine/InterfaceShaders.h"
#include "Engine/LuaHost.h"
#include "Engine/Textures.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <map>
#include <string>
#include <vector>

class Renderer {
public:
    template <class T> using Com = Microsoft::WRL::ComPtr<T>;

    // `original` is CivilizationV_DX11.exe, mapped as an image; the shaders are in it. False, with a message, if it can't draw.
    bool Open(HWND window, int width, int height, int samples, bool waitsForScreen, HMODULE original, void (*log)(const char* text));
    // For the defaults of the graphics options
    Engine::GraphicsCard GetCard(HMODULE original);
    void AddTexture(unsigned int record, const Engine::TextureFile& file);
    void Draw(const Engine::UI::InterfaceFrame& frame);
    // False if the graphics hardware is gone.
    bool Present();

    // What was drawn, before Present: rows of red, green, blue and alpha.
    bool ReadPixels(std::vector<unsigned char>* pixels);

private:
    enum { SHAPES = 3 };
    struct Program {
        std::vector<Com<ID3D11VertexShader>> vertexShaders;
        std::vector<Com<ID3D11PixelShader>> pixelShaders;
        std::vector<Com<ID3D11InputLayout>> layouts;
        Com<ID3D11Buffer> constants, camera;
    };

    bool Check(HRESULT result, const char* what);
    bool MakeDevice();
    bool MakeSurface(HWND window, int width, int height, int samples);
    bool MakePrograms(HMODULE original);
    bool MakeStates();
    bool MakeShapes();
    bool MakeBuffer(const void* data, unsigned int size, D3D11_BIND_FLAG kind, Com<ID3D11Buffer>* buffer);
    bool MakeUpdatedBuffer(unsigned int size, D3D11_BIND_FLAG kind, Com<ID3D11Buffer>* buffer);
    void Fill(ID3D11Buffer* buffer, const void* data, size_t size);
    void DrawEntry(const Engine::UI::DrawQueue& queue, const Engine::UI::DrawQueue::Entry& entry);

    void (*m_log)(const char* text) = nullptr;
    Com<ID3D11Device> m_device;
    Com<ID3D11DeviceContext> m_context;
    Com<IDXGISwapChain> m_swapChain;
    Com<ID3D11RenderTargetView> m_target;
    int m_width = 0, m_height = 0;
    bool m_waitsForScreen = false;
    std::map<int, Program> m_programs;
    Com<ID3D11BlendState> m_blend;
    Com<ID3D11RasterizerState> m_raster;
    Com<ID3D11DepthStencilState> m_depth;
    Com<ID3D11SamplerState> m_samplers[Engine::UI::SAMPLERS];
    Com<ID3D11Buffer> m_vertices[SHAPES], m_indices[SHAPES], m_lineVertices;
    std::map<unsigned int, Com<ID3D11ShaderResourceView>> m_textures;
};
