// The interface's files: styles, colours, textures' sizes and screens. Read from the original.
#include "interface_lua.h"
#include <algorithm>
#include "Database/Connection.h"
#include "Database/Results.h"
#include "Engine/Packages.h"
#include "interface_text.h"
#include <cstring>
#include <windows.h>

namespace Engine {
namespace UI {

static Manager* s_manager;

Manager& Manager::Get() { return *s_manager; }
bool Manager::Exists() { return s_manager != nullptr; }

// 006811b0, 00629b50, 00685340
Manager::Manager(int width, int height, const Database::Connection* rules, void (*log)(const char*))
    : m_width(width), m_height(height), m_log(log)
{
    s_manager = this;
    tips.reset(new ToolTips);
    boundsEdge.reset(new Box);
    LoadColors("Assets/UI/ColorAtlas.xml", &m_colors);
    // 00628a20: the first file that loads
    for (const InterfaceFiles& entry : GetInterfaceFiles("Style")) {
        for (const std::string& file : entry.files) {
            std::unique_ptr<XmlDocument_004fed30> document(new XmlDocument_004fed30);
            if (document->Load(file.c_str())) {
                m_skinStyles[Rank(-(int)entry.place, entry.kind)] = std::move(document);
                break;
            }
        }
    }
    for (const InterfaceFiles& entry : GetInterfaceFiles("Color")) {
        for (const std::string& file : entry.files) {
            ColorFile colors;
            if (LoadColors(file.c_str(), &colors)) {
                m_skinColors[Rank(-(int)entry.place, entry.kind)] = std::move(colors);
                break;
            }
        }
    }
    if (!m_styles.Load("Assets/UI/Styles.xml"))
        Log("Unable to load Assets/UI/Styles.xml");
    if (rules) {
        Database::Results results;
        if (rules->Execute(results, "select Type, Red, Green, Blue, Alpha from Colors", -1)) {
            while (results.Step()) {
                if (const char* const name = results.GetText(0))
                    m_colors.colors[name] = {results.GetFloat(1), results.GetFloat(2), results.GetFloat(3), results.GetFloat(4)};
            }
        }
    }
}

Manager::~Manager()
{
    for (Context* screen : m_screens)
        delete screen;
    m_stereoCursor.reset();
    tips.reset();
    boundsEdge.reset();
    s_manager = nullptr;
}

// The end of 00681580
void Manager::SetScreenSize(int width, int height)
{
    m_width = width;
    m_height = height;
    if (autoSmallInterface)
        smallInterface = height < 1100;
    for (size_t i = 0; i < m_followers.size(); ++i)
        m_followers[i]->OnScreenSize();
}

void Manager::SetWorldCamera(const WorldCamera& camera)
{
    m_worldCamera = camera;
    for (size_t i = 0; i < worldAnchors.size(); ++i)
        worldAnchors[i]->Follow();
}

// 0049a510. The original takes out one entry, so a control that asked twice is still called after it is gone.
void Manager::StopFollowing(Control* control)
{
    m_followers.erase(std::remove(m_followers.begin(), m_followers.end(), control), m_followers.end());
}

void Manager::Log(const std::string& text) const
{
    if (m_log)
        m_log(text.c_str());
}

// 006855a0
Control* Manager::MakeControl(const Node& node, Context* context)
{
    static const char* const notPorted[] = {
        "ReplayMap",
    };
    static const char* const others[] = {
        "ColorSet", "Instance", "Shuttle", "UpButton", "DownButton", "ScrollBar", "ButtonData", "StackData", "GridData", "InstanceData",
        "ScrollPanelData", "ShowOnMouseOver", "HideOnMouseOver",
    };
    const std::string name = node.GetName();
    Control* control = nullptr;
    if (name == "ToolTipType") {
        tips->AddType(node, context);
        return nullptr;
    }
    if (name == "AlphaAnim")
        control = new AlphaAnimation;
    else if (name == "Button")
        control = new Button;
    else if (name == "Image")
        control = new Image;
    else if (name == "Label")
        control = new Label;
    else if (name == "Stack")
        control = new Stack;
    else if (name == "LuaContext")
        control = new Context;
    else if (name == "GridButton")
        control = new GridButton;
    else if (name == "Grid")
        control = new Grid;
    else if (name == "Box")
        control = new Box;
    else if (name == "Line")
        control = new Line;
    else if (name == "WorldAnchor")
        control = new WorldAnchor;
    else if (name == "Container")
        control = new Control;
    else if (name == "ScrollAnim")
        control = new ScrollAnimation;
    else if (name == "FlipAnim")
        control = new FlipAnimation;
    else if (name == "SlideAnim")
        control = new SlideAnimation;
    else if (name == "TextButton")
        control = new TextButton;
    else if (name == "CheckBox")
        control = new CheckBox;
    else if (name == "Bar")
        control = new Bar;
    else if (name == "TextureBar")
        control = new TextureBar;
    else if (name == "Meter")
        control = new Meter;
    else if (name == "BoxButton")
        control = new BoxButton;
    else if (name == "RadioButton")
        control = new RadioButton;
    else if (name == "Slider")
        control = new Slider;
    else if (name == "EditBox")
        control = new EditBox;
    else if (name == "ScrollPanel")
        control = new ScrollPanel;
    else if (name == "PullDown")
        control = new PullDown;
    if (control) {
        control->Load(node, context);
        return control;
    }
    for (const char* other : notPorted) {
        if (name == other) {
            ++m_missing[name];
            return nullptr;
        }
    }
    for (const char* other : others) {
        if (name == other)
            return nullptr;
    }
    Log("Unknown control type " + name);
    return nullptr;
}

// 0067ce10, 00627d00, 00627420
bool Manager::FindStyle(const char* name, Node* style) const
{
    const unsigned int length = (unsigned int)std::strlen(name);
    Node root;
    for (const auto& document : m_skinStyles) {
        if (document.second->FindRoot(&root) && root.FirstChild(style, name, length))
            return true;
    }
    return length && m_styles.FindRoot(&root) && root.FirstChild(style, name, length);
}

// 00627fa0, 00627f10
bool Manager::FindAtlasColor(const std::string& name, Color* color) const
{
    for (const auto& file : m_skinColors) {
        const auto found = file.second.colors.find(name);
        if (found != file.second.colors.end()) {
            *color = found->second;
            return true;
        }
    }
    const auto found = m_colors.colors.find(name);
    if (found == m_colors.colors.end())
        return false;
    *color = found->second;
    return true;
}

// 0067ddf0, as when there is no active player
bool Manager::FindColor(const std::string& name, Color* color) const
{
    if (name == "PlayerColor1") {
        *color = {1, 0, 1, 1};
        return true;
    }
    if (name == "PlayerColor2") {
        *color = {0, 1, 1, 1};
        return true;
    }
    return FindAtlasColor(name, color);
}

static float ReadByte(const std::string& text)
{
    const int value = ToInt(text);
    return (float)(value < 0 ? 0 : value > 255 ? 255 : value);
}

// 00627550
static void ReadColorNumbers(const std::string& value, Color* color)
{
    const std::string text = Trim(value);
    if (text.empty())
        return;
    float parts[4] = {0, 0, 0, 255};
    int at = 0;
    for (int i = 0; i < 4 && at >= 0; ++i) {
        const std::string part = CutToken(text, &at);
        if (!part.empty())
            parts[i] = ReadByte(part);
    }
    *color = {parts[0] * (1.0f / 255), parts[1] * (1.0f / 255), parts[2] * (1.0f / 255), parts[3] * (1.0f / 255)};
}

// 00681aa0, 00628040
template <class Find> static void ReadColorText(const std::string& value, Color* color, Find find)
{
    const std::string text = Trim(value);
    if (text.empty())
        return;
    int at = 0;
    if (!find(CutToken(text, &at), color))
        ReadColorNumbers(text, color);
    else if (at >= 0)
        color->a = ReadByte(CutToken(text, &at)) * (1.0f / 255);
}

void Manager::ReadColor(const std::string& text, Color* color) const
{
    ReadColorText(text, color, [this](const std::string& name, Color* found) { return FindColor(name, found); });
}

// 006282a0
bool Manager::LoadColors(const char* file, ColorFile* colors) const
{
    XmlDocument_004fed30 document;
    if (!document.Load(file))
        return false;
    Node root, node;
    document.FindRoot(&root);
    std::string name, text;
    if (root.FirstChild(&node, "Color", 5)) {
        do {
            node.GetAttribute(&name, "Name");
            if (colors->colors.count(name))
                continue;
            node.GetAttribute(&text, "Color");
            Color color;
            ReadColorNumbers(text, &color);
            colors->colors[name] = color;
        } while (node.NextSibling(&node, "Color", 5));
    }
    if (root.FirstChild(&node, "ColorSet", 8)) {
        do {
            node.GetAttribute(&name, "Name");
            if (colors->sets.count(name))
                continue;
            ColorSet set;
            static const char* const parts[] = {"Color0", "Color1", "Color2", "Color3"};
            for (int i = 0; i < 4; ++i) {
                if (!node.GetAttribute(&text, parts[i]))
                    continue;
                ReadColorText(text, &set.colors[i], [this](const std::string& wanted, Color* found) { return FindAtlasColor(wanted, found); });
            }
            colors->sets[name] = set;
        } while (node.NextSibling(&node, "ColorSet", 8));
    }
    return true;
}

// 00627d50, 00627c80
bool Manager::FindColorSet(const std::string& name, ColorSet* set) const
{
    for (const auto& file : m_skinColors) {
        const auto found = file.second.sets.find(name);
        if (found != file.second.sets.end()) {
            *set = found->second;
            return true;
        }
    }
    const auto found = m_colors.sets.find(name);
    if (found == m_colors.sets.end())
        return false;
    *set = found->second;
    return true;
}

static const char s_missingTexture[] = "Assets/UI/MissingTexture.dds";
const Texture* Manager::LoadMissingTexture() { return LoadTexture(s_missingTexture); }

static bool ReadTexture(const std::string& file, TextureFile* read)
{
    std::string data;
    return ReadGameFile(file.c_str(), data) && ReadTextureFile(std::move(data), read);
}

unsigned int Manager::KeepTexture(const TextureFile& file) const
{
    TextureRecord record;
    record.width = file.width;
    record.height = file.height;
    record.format = file.format;
    const unsigned int number = AddTextureRecord(record);
    if (textureHandler)
        textureHandler(number, file);
    return number;
}

// Parts of 00685de0 and f_00560d60
bool Manager::ReadPicture(const std::string& path, Texture* texture) const
{
    TextureFile read, index;
    if (!ReadTexture(path, &read))
        return false;
    texture->file = path;
    texture->width = (int)read.width;
    texture->height = (int)read.height;
    texture->index = texture->tiles = KeepTexture(read);
    texture->tileSize = (float)(int)read.tileSize;
    const size_t slash = path.find_last_of("/\\"), dot = path.find_last_of('.');
    const size_t end = dot == std::string::npos || (slash != std::string::npos && dot < slash) ? path.size() : dot;
    if (read.tileSize && ReadTexture(path.substr(0, end) + "-index" + path.substr(end), &index)) {
        texture->index = KeepTexture(index);
        texture->width = (int)(index.width * read.tileSize);
        texture->height = (int)(index.height * read.tileSize);
    }
    return true;
}

// 00685de0
const Texture* Manager::LoadTexture(const char* file)
{
    if (!*file)
        return nullptr;
    const auto known = m_textures.find(file);
    if (known != m_textures.end())
        return &known->second;
    const std::string path = file;
    Texture texture;
    if (!ReadPicture(path, &texture)) {
        Log("Unable to load texture [" + path + "]");
        return path == s_missingTexture ? nullptr : LoadMissingTexture();
    }
    return &(m_textures[path] = texture);
}

// 00682a90
void Manager::AddScreen(Context* screen)
{
    for (const Context* other : m_screens) {
        if (other == screen)
            return;
    }
    m_screens.insert(m_screens.begin(), screen);
    screen->SetHidden(false);
}

// f_00681a60
void Manager::RemoveScreen(Context* screen)
{
    const auto found = std::find(m_screens.begin(), m_screens.end(), screen);
    if (found == m_screens.end())
        return;
    m_screens.erase(found);
    screen->SetHidden(true);
}

// 00675b90
void Context::Load(const Node& node, Context* owner)
{
    LoadStyle(node, owner);
    node.GetAttribute(&file, "FileName");
    std::string text;
    if (node.GetAttribute(&text, "DeferLoad") && IsTrueText(text))
        flags |= CONTEXT_DEFERRED;
    Control::Load(node, owner);
}

// 00675b60
void Context::SetFile(const char* value)
{
    file = value;
    Layout();
}

// 0067a490
void Context::AddChild(Control* child)
{
    Control::AddChild(child);
    if (child)
        child->context = this;
}

// 006799f0
static unsigned long long GetWriteTime(const std::wstring& path)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (path.empty() || !GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data))
        return 0;
    return (unsigned long long)data.ftLastWriteTime.dwHighDateTime << 32 | data.ftLastWriteTime.dwLowDateTime;
}
void FileWatch::Start(const std::wstring& path)
{
    m_path = path;
    m_time = 0;
    Reset();
}
bool FileWatch::IsChanged() const { return GetWriteTime(m_path) > m_time; }
void FileWatch::Reset()
{
    // A file that is gone keeps its time.
    if (const unsigned long long time = GetWriteTime(m_path))
        m_time = time;
}

bool Context::LoadFile()
{
    std::string path = file + ".xml";
    if (Manager::Get().smallInterface && GameFileExists((file + "_small.xml").c_str()))
        path = file + "_small.xml";
    if (flags & CONTEXT_WATCHES_FILES) {
        Archive* archive;
        const FileEntry* const entry = FindFileEntry(path.c_str(), &archive);
        m_fileWatch.Start(entry ? GetEntryPath(*entry) : Wide(path.c_str()));
    }
    if (!m_document.Load(path.c_str()))
        return false;
    ReadDocument();
    return true;
}

// The rest of 006799f0
void Context::ReadDocument()
{
    Node node;
    m_document.FindRoot(&node);
    if (name.empty()) {
        std::string text;
        node.GetAttribute(&text, "Name");
        SetName(text.c_str());
    }
    ReadAttributes(node);
    if (!node.FirstChild(&node, nullptr, 0))
        return;
    std::string text;
    do {
        const std::string kind = node.GetName();
        if (kind == "Styles") {
            m_styles = node;
            m_hasStyles = true;
        } else if (kind == "Instance" && node.GetAttribute(&text, "Name")) {
            Node first;
            if (node.FirstChild(&first, nullptr, 0))
                m_templates[text] = first;
        } else if (Control* const control = Manager::Get().MakeControl(node, this)) {
            control->RegisterNames(*this);
            AddChild(control);
        }
    } while (node.NextSibling(&node, nullptr, 0));
}

// 00679100
void Context::ReadAttributes(const Node& root)
{
    static const char* const parts[] = {"Color0", "Color1", "Color2", "Color3"};
    const Manager& manager = Manager::Get();
    std::string text;
    Node node;
    if (root.FirstChild(&node, "ColorSet", 8)) {
        do {
            node.GetAttribute(&text, "Name");
            if (m_colorSets.count(text))
                continue;
            ColorSet& set = m_colorSets[text];
            for (int i = 0; i < 4; ++i) {
                if (node.GetAttribute(&text, parts[i]))
                    manager.ReadColor(text, &set.colors[i]);
            }
        } while (node.NextSibling(&node, "ColorSet", 8));
    }
    if (root.GetAttribute(&text, "ColorSet")) {
        const auto own = m_colorSets.find(text);
        if (own != m_colorSets.end())
            colors = own->second;
        else
            manager.FindColorSet(text, &colors);
    }
    for (int i = 0; i < 4; ++i) {
        if (root.GetAttribute(&text, parts[i]))
            manager.ReadColor(text, &colors.colors[i]);
    }
    root.GetAttribute(&font, "Font");
    root.GetAttribute(&fontStyle, "FontStyle");
}

// 006796f0
void Context::Register(const char* value, Control* control)
{
    Control*& known = m_names[value];
    if (!known)
        known = control;
    if (m_thread) {
        lua_getglobal(m_thread, "Controls");
        LuaNames(m_thread, lua_gettop(m_thread)).Register(value, control);
        lua_pop(m_thread, 1);
    }
}

// f_0067e150
Control* Manager::LookUpControl(const char* path) const
{
    path += std::strspn(path, "/");
    const size_t length = std::strcspn(path, "/");
    if (length == 0)
        return nullptr;
    for (Context* const screen : m_screens) {
        if (screen->name.size() != length || _strnicmp(screen->name.c_str(), path, length) != 0)
            continue;
        const char* const rest = path + length + std::strspn(path + length, "/");
        return *rest ? screen->LookUpControl(rest) : screen;
    }
    return nullptr;
}

// f_00679750
Control* Context::LookUpControl(const char* path) const
{
    if (!path)
        return nullptr;
    if (*path == '/')
        return Manager::Get().LookUpControl(path);
    const size_t length = std::strcspn(path, "/");
    if (length == 0)
        return nullptr;
    const auto found = m_names.find(std::string(path, length));
    if (found == m_names.end() || !found->second)
        return nullptr;
    const char* const rest = path + length + std::strspn(path + length, "/");
    if (*rest && found->second->GetType() == TYPE_LUA)
        return static_cast<const Context*>(found->second)->LookUpControl(rest);
    return found->second;
}

bool Context::FindStyle(const char* value, Node* style) const
{
    return m_hasStyles && m_styles.FirstChild(style, value, (unsigned int)std::strlen(value));
}

// 006785f0
void Context::FindColorSet(const char* value, ColorSet* set) const
{
    const auto own = m_colorSets.find(value);
    if (own != m_colorSets.end())
        *set = own->second;
    else if (!Manager::Get().FindColorSet(value, set))
        *set = colors;
}

}
}
