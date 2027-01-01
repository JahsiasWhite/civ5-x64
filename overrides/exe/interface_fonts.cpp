// Fonts: their .ggxml descriptions.
#include "Engine/Interface.h"
#include "engine_catalog.h"
#include "Database/Results.h"
#include "Localization/StringDictionary.h"
#include <cstring>

namespace Engine {
namespace UI {

// The original shows a message box.
static bool Fail(const char* text)
{
    Manager::Get().Log(text);
    return false;
}

// The attribute stays at the last one that was found, and its value is read again when there is no such one.
static bool ReadNumber(const Node& node, XmlAttribute_004a4ff0& attribute, const char* name, int* value)
{
    const bool found = node.FirstAttribute(&attribute, name, (unsigned int)std::strlen(name));
    attribute.ReadInt(value);
    return found;
}

// f_005617f0
bool Font::Load(const std::string& fontName)
{
    XmlDocument_004fed30 document;
    const std::string file = fontName + ".ggxml";
    if (!document.Load(file.c_str()))
        return Fail("Could not load font xml file");
    name = file.substr(file.rfind('\\') + 1);

    XmlAttribute_004a4ff0 attribute;
    Node root, textureNode, styleNode, glyphNode;
    document.FindRoot(&root);
    root.FirstChild(&textureNode, "textures", 8);
    root.FirstChild(&styleNode, "styles", 6);
    root.FirstChild(&glyphNode, "glyphs", 6);

    int spacing = 0, textureHeight = 0, textureWidth = 0;
    if (!ReadNumber(glyphNode, attribute, "spacing", &spacing))
        return Fail("No font padding specified");
    if (!ReadNumber(glyphNode, attribute, "descent", &descent))
        return Fail("No font descent specified");
    if (!ReadNumber(glyphNode, attribute, "ascent", &ascent))
        return Fail("No font ascent specified");
    height = ascent + descent;
    int adjust = 2;
    if (!ReadNumber(glyphNode, attribute, "ascadj", &adjust))
        adjust = 2;
    ascent -= adjust;

    if (!ReadNumber(textureNode, attribute, "height", &textureHeight))
        return Fail("No texture height specified");
    if (!ReadNumber(textureNode, attribute, "width", &textureWidth))
        return Fail("No texture width specified");
    if (!textureNode.FirstChild(&textureNode, "texture", 7))
        return Fail("No texture entries");
    do
        AddTexture(textureNode);
    while (textureNode.NextSibling(&textureNode, "texture", 7));

    if (!styleNode.FirstChild(&styleNode, "style", 5))
        return Fail("No style entries");
    do
        AddStyle(styleNode);
    while (styleNode.NextSibling(&styleNode, "style", 5));

    if (!glyphNode.FirstChild(&glyphNode, "glyph", 5))
        return Fail("No glyph entries");
    do
        AddGlyph(glyphNode, spacing, textureHeight, textureWidth);
    while (glyphNode.NextSibling(&glyphNode, "glyph", 5));
    return true;
}

// f_00560d60. The game's font pictures are split into an index and its tiles. Only the size of the tiles' picture is read;
// 0082f580, which finds the index, has no source.
void Font::AddTexture(const Node& node)
{
    FontTexture texture;
    XmlAttribute_004a4ff0 attribute;
    node.GetAttribute(&texture.name, "name");
    node.GetAttribute(&texture.file, "src");
    if (node.FirstAttribute(&attribute, "allowcolor", 10))
        attribute.ReadBool(&texture.allowColor);
    texture.name = texture.name.substr(0, 63);

    std::string data;
    if (ReadGameFile(texture.file.c_str(), data) && data.size() >= 128 && data.compare(0, 4, "DDS ") == 0) {
        int size[2]; // height, width
        std::memcpy(size, data.data() + 12, sizeof(size));
        texture.height = size[0];
        texture.width = size[1];
        texture.found = true;
    } else {
        Fail("Error loading font texture");
    }
    textures.push_back(texture);
}

// f_005610d0
void Font::AddStyle(const Node& node)
{
    XmlAttribute_004a4ff0 attribute;
    if (!node.FirstAttribute(&attribute, "name", 4)) {
        Fail("Font style must have a name (even if it's empty)");
        return;
    }
    Style style;
    node.GetAttribute(&style.name, "name");

    Node layer;
    if (!node.FirstChild(&layer, "layers", 6))
        Fail("No layers entry");
    if (!layer.FirstChild(&layer, "layer", 5))
        Fail("No layer entries");
    int count = 0;
    do {
        const char* text = "";
        unsigned int length = 0;
        layer.FirstAttribute(&attribute, "tex", 3);
        attribute.GetText(&text, &length);
        const std::string textureName(text, length);
        int texture = -1;
        for (size_t i = 0; i < textures.size(); ++i) {
            if (textures[i].name == textureName)
                texture = (int)i;
        }
        if (texture < 0) {
            Fail("Layer texture not found");
            return;
        }
        // The original has room for three and doesn't check.
        if (count < 3)
            style.layers[count++] = texture;
    } while (layer.NextSibling(&layer, "layer", 5));
    styles.push_back(style);
}

// f_005614e0
void Font::AddGlyph(const Node& node, int spacing, int textureHeight, int textureWidth)
{
    XmlAttribute_004a4ff0 attribute;
    int code = 0, u = 0, v = 0, width = 0, tall = 0, a = 0, b = 0, c = 0, originY = 0;
    ReadNumber(node, attribute, "ch", &code);
    ReadNumber(node, attribute, "u", &u);
    ReadNumber(node, attribute, "v", &v);
    ReadNumber(node, attribute, "width", &width);
    ReadNumber(node, attribute, "height", &tall);
    ReadNumber(node, attribute, "a", &a);
    ReadNumber(node, attribute, "b", &b);
    ReadNumber(node, attribute, "c", &c);
    ReadNumber(node, attribute, "originy", &originY);
    if (code == ' ')
        width = tall = spacing = 0;

    Glyph glyph;
    glyph.advance = (float)(a + b + c);
    glyph.box.left = (float)a - (float)spacing;
    glyph.box.top = (float)-originY - (float)spacing + (float)ascent;
    glyph.box.right = (float)width + (float)spacing + (float)a;
    glyph.box.bottom = (float)tall - (float)originY + (float)spacing + (float)ascent;
    glyph.texture.left = (float)(u - spacing) / (float)textureWidth;
    glyph.texture.top = (float)(v - spacing) / (float)textureHeight;
    glyph.texture.right = (float)(width + u + spacing) / (float)textureWidth;
    glyph.texture.bottom = (float)(tall + v + spacing) / (float)textureHeight;
    m_glyphsByCode[(unsigned int)code] = (unsigned int)glyphs.size();
    glyphs.push_back(glyph);
}

// f_00560c00
const Glyph& Font::GetGlyph(unsigned int code) const
{
    const auto found = m_glyphsByCode.find(code);
    return glyphs[found == m_glyphsByCode.end() ? 0 : found->second];
}

// f_0067cb50
void Manager::ReadExtendedFont(const Database::Connection& rules)
{
    extendedFont = false;
    Database::Results results(nullptr);
    if (!rules.Execute(results, "Select UseExtendedFont from Languages where Type = ? limit 1", -1))
        return;
    const Localization::StringDictionary& texts = Localization::GetStringDictionary();
    results.Bind(1, texts.GetLanguageType(texts.GetCurrentLanguageIndex()), true);
    extendedFont = results.Step() && results.GetBool(0);
}

// f_005608f0
unsigned int Font::FindStyle(const char* styleName) const
{
    for (size_t i = 0; i < styles.size(); ++i) {
        if (styles[i].name == styleName)
            return (unsigned int)i;
    }
    return 0;
}

}
}
