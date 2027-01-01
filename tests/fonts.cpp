// Reads the game's fonts. With "-print", prints all that was read.
#include "engine_catalog.h"
#include "Engine/Interface.h"
#include "Engine/Packages.h"
#include <cstdio>
#include <cstring>
#include <unistd.h>

using namespace Engine::UI;

static int g_errors;

static void Log(const char* text)
{
    std::printf("%s\n", text);
    ++g_errors;
}

static int Fail(const char* what)
{
    std::printf("Fonts test: couldn't check %s\n", what);
    return 1;
}

static void Print(const Font& font)
{
    std::printf("%s %d %d %d %u\n", font.name.c_str(), font.ascent, font.descent, font.height, font.GetLineHeight());
    for (const Font::FontTexture& texture : font.textures)
        std::printf("texture [%s] %d\n", texture.name.c_str(), texture.allowColor);
    for (const Font::Style& style : font.styles)
        std::printf("style [%s] %u %d %d %d\n", style.name.c_str(), font.FindStyle(style.name.c_str()), style.layers[0], style.layers[1],
            style.layers[2]);
    for (unsigned int code = 0; code < 0x10000; ++code) {
        if (!font.HasGlyph(code) && code > 40)
            continue;
        const Glyph& glyph = font.GetGlyph(code);
        std::printf("%u %d %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g\n", code, font.HasGlyph(code), glyph.texture.left, glyph.texture.top,
            glyph.texture.right, glyph.texture.bottom, glyph.box.left, glyph.box.top, glyph.box.right, glyph.box.bottom, glyph.advance);
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
        return Fail("usage: fonts <game folder> [-print]");
    const bool print = std::strcmp(argv[argc - 1], "-print") == 0;
    if (chdir(argv[1]) != 0)
        return Fail("the game's folder");
    OpenGameFiles(false, false);
    Engine::OpenPackages(true);
    Manager manager(1920, 1080, nullptr, Log);
    if (g_errors)
        return Fail("start the interface");

    for (const char* name : {"TwCenMT14", "TwCenMT16", "TwCenMT18", "TwCenMT20", "TwCenMT22", "TwCenMT24", "FontIcons"}) {
        Font font;
        if (!font.Load(name) || g_errors)
            return Fail(name);
        if (print) {
            Print(font);
            continue;
        }
        const bool icons = std::strcmp(name, "FontIcons") == 0;
        if (font.styles.size() != (icons ? 1 : 6) || font.textures.size() != (icons ? 1 : 5) || !(icons || font.HasGlyph('A')))
            return Fail(name);
        if (!icons && font.styles[font.FindStyle("SoftShadow")].layers[2] < 0)
            return Fail("a style's layers");
        for (const Glyph& glyph : font.glyphs) {
            if (glyph.advance < 0 || glyph.box.right < glyph.box.left || glyph.box.bottom < glyph.box.top || glyph.texture.right > 1
                || glyph.texture.bottom > 1)
                return Fail("a letter");
        }
        for (unsigned int i = 0; i < font.textures.size(); ++i) {
            const Texture& picture = font.textures[i].picture;
            const Vec2 index = font.GetIndexSize(i), tiles = font.GetTilesSize(i);
            const float tile = picture.tileSize ? picture.tileSize : 1;
            if (!picture.index || tiles.x < 1 || tiles.y < 1 || index.x * tile != picture.width || index.y * tile != picture.height)
                return Fail("a picture's size");
        }
        if (font.GetTilesSize((unsigned int)font.textures.size()).x != 0)
            return Fail("the size of a picture that isn't there");
        const Vec2 index = font.GetIndexSize(0), tiles = font.GetTilesSize(0);
        std::printf("%s: %d high, %d letters, %d pictures of %dx%d, index %gx%g, tiles %gx%g\n", name, font.height, (int)font.glyphs.size(),
            (int)font.textures.size(), font.textures[0].picture.width, font.textures[0].picture.height, index.x, index.y, tiles.x, tiles.y);
    }
    if (!print)
        std::printf("Fonts test: passed\n");
    return 0;
}
