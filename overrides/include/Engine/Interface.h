// The engine's interface: its controls, the XML files that describe them, and where everything goes on the screen.
// Drawing, fonts and the interface's scripts aren't here yet.
#pragma once
#include "../../exe/art_xml.h"
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Database { class Connection; }

namespace Engine {
namespace UI {

struct Vec2 {
    Vec2() {}
    Vec2(float x, float y) : x(x), y(y) {}
    float x = 0, y = 0;
};
struct Rect {
    float left = 0, top = 0, right = 0, bottom = 0;
};
struct Color {
    float r = 1, g = 1, b = 1, a = 1;
};
struct ColorSet {
    ColorSet() { colors[3] = {0, 0, 0, 0}; }
    Color colors[4];
};
struct Texture {
    std::string file;
    int width = 0, height = 0;
};

enum ControlType {
    TYPE_BASE, TYPE_BUTTON, TYPE_IMAGE, TYPE_TEXT, TYPE_SCROLL, TYPE_FLIP, TYPE_SLIDE, TYPE_ALPHA, TYPE_LUA, TYPE_STACK, TYPE_GRID,
    TYPE_CHECK_BOX, TYPE_SCROLL_PANEL, TYPE_BAR, TYPE_COLOR_BOX, TYPE_BOX_BUTTON, TYPE_METER, TYPE_TEXT_BUTTON, TYPE_WORLD_ANCHOR,
    TYPE_RADIO, TYPE_SLIDER, TYPE_GRID_BUTTON, TYPE_EDIT_BOX, TYPE_PULL_DOWN, TYPE_TEXTURE_BAR,
};

enum ControlFlags : unsigned int {
    FLAG_LAID_OUT = 1,
    FLAG_HIDDEN = 2,
    FLAG_LOADED = 8,
    // The anchor, and whether the control is outside its parent on that side
    FLAG_CENTER_X = 0x10, FLAG_RIGHT = 0x20, FLAG_OUTSIDE_X = 0x40,
    FLAG_CENTER_Y = 0x80, FLAG_BOTTOM = 0x100, FLAG_OUTSIDE_Y = 0x200,
    FLAG_TAKES_BUTTONS = 0x400, FLAG_TAKES_MOVES = 0x800, FLAG_TAKES_WHEEL = 0x1000,
    FLAG_ONLY_UNDER_MOUSE = 0x2000,
    FLAG_TIP_TYPE = 0x4000,
    FLAG_WATCHES_MOUSE = 0x8000,
    FLAG_DISABLED = 0x20000,
    FLAG_NO_CLIP = 0x40000,
    FLAG_FULL_WIDTH = 0x100000, FLAG_FULL_HEIGHT = 0x200000,
    // Each class has its own from here on.
    BOX_HIDDEN = 0x400000,
    IMAGE_SHARP = 0x400000,
    ANIMATION_STOPPED = 0x800000,
    GRID_AUTO_SIZE = 0x400000, GRID_ONE_STATE = 0x800000,
    BUTTON_NO_SOUND = 0x2000000, BUTTON_HAS_TEXT = 0x8000000, BUTTON_NO_TEXTURE = 0x10000000, BUTTON_OWN_STEP = 0x20000000,
    BUTTON_TEXT_ANCHOR = 0x40000000, BUTTON_ONE_STATE = 0x80000000u,
    LABEL_LOADED = 0x2000000, LABEL_OWN_COLORS = 0x4000000, LABEL_REDUCE = 0x10000000, LABEL_NEVER_IME = 0x20000000,
    LABEL_ALWAYS_IME = 0x40000000,
    CONTEXT_DEFERRED = 0x10000000,
};

class Context;
typedef XmlNode_004a5200 Node;

class Control {
public:
    Control() {}
    Control(const Control&) = delete;
    virtual ~Control();

    virtual ControlType GetType() const { return TYPE_BASE; }
    virtual void Load(const Node& node, Context* context);
    // Places the control and everything in it.
    virtual void Layout();
    virtual void AddChild(Control* child); // it now belongs to this control
    virtual void UpdatePosition();
    virtual void SetHidden(bool hidden);
    virtual void SetColor(const Color&) {}
    virtual void SetSize(Vec2 size);
    virtual void UpdateBounds();

    void SetOffset(Vec2 offset);
    void SetName(const char* name);
    void ReprocessAnchoring();
    // Gives the context the names of this control and of those in it.
    void RegisterNames(Context& context);

    std::string name;
    Control* parent = nullptr;
    Context* context = nullptr;
    unsigned int flags = 0;
    Rect bounds;   // with everything in it
    Vec2 extent;
    Vec2 position; // from the parent's
    Vec2 size;
    Vec2 offset;
    float branchAlpha = 1;
    std::string tip, tipType;
    std::vector<Control*> children;
    std::vector<Control*> shownUnderMouse, hiddenUnderMouse; // among the children

protected:
    void LoadStyle(const Node& node, Context* context);
    void UpdateExtent();
};

// The part of a texture that a control shows.
struct Picture {
    Vec2 size, textureSize, start;
    const Texture* texture = nullptr;
};

class Box : public Control {
public:
    ControlType GetType() const override { return TYPE_COLOR_BOX; }
    void Load(const Node& node, Context* context) override;
    void SetColor(const Color& value) override { color = value; }
    Color color;
};

class Image : public Control {
public:
    enum Stretch { STRETCH_NOT_SET, STRETCH_NONE, STRETCH_UNIFORM, STRETCH_FILL, STRETCH_UNIFORM_TO_FILL };
    ControlType GetType() const override { return TYPE_IMAGE; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetColor(const Color& value) override { color = value; }
    void SetSize(Vec2 size) override;
    Picture picture;
    const Texture* mask = nullptr;
    Stretch stretch = STRETCH_NOT_SET;
    Vec2 textureSize;
    Color color;

private:
    void Resize(Vec2 size);
};

class Label : public Control {
public:
    ControlType GetType() const override { return TYPE_TEXT; }
    void Load(const Node& node, Context* context) override;
    void LoadText(const Node& node, Context* owner);
    // The size stays 0 until fonts are ported.
    void Layout() override;
    std::string text, font, fontStyle;
    ColorSet colors;
    short wrapWidth = -1, truncateWidth = -1, leadingOffset = 0;
};

class Stack : public Control {
public:
    enum Growth { GROW_DOWN, GROW_UP, GROW_LEFT, GROW_RIGHT };
    ControlType GetType() const override { return TYPE_STACK; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void AddChild(Control* child) override;
    void UpdatePosition() override;
    void UpdateBounds() override;
    void CalculateSize();
    // Where the next control goes, from the stack's start. `next` starts at 0 and moves on.
    Vec2 PlaceChild(const Control& child, Vec2& next) const;
    Growth growth = GROW_DOWN, wrapGrowth = GROW_LEFT;
    short wrapWidth = 0;
    Vec2 start;
    Vec2 padding;

private:
    void UpdateStart();
};

class Grid : public Control {
public:
    enum Part { CENTER, UPPER_CENTER, LOWER_CENTER, LEFT, RIGHT, UPPER_LEFT, UPPER_RIGHT, LOWER_LEFT, LOWER_RIGHT, PARTS };
    ControlType GetType() const override { return TYPE_GRID; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetColor(const Color& value) override { color = value; }
    void SetSize(Vec2 size) override;
    // The state moves the texture, as when the mouse is over a button.
    void SetState(unsigned int state);
    Vec2 partPosition[PARTS], partSize[PARTS], partStart[PARTS], partEnd[PARTS];
    Vec2 padding, kerningX, kerningY, stateOffset, textureOffset, stateStart;
    Color color;
    const Texture* texture = nullptr;

private:
    void SizeToChildren();
    void UpdateParts();
};

class ButtonBase : public Control {
public:
    ButtonBase() { flags |= FLAG_WATCHES_MOUSE; }
    void Layout() override;
    virtual void SetState(unsigned int value) { state = value; }
    int void1 = 0, void2 = 0;
    unsigned int state = 0;
    std::unique_ptr<Label> label;

protected:
    void LoadButton(const Node& node, Context* context);
};

class Button : public ButtonBase {
public:
    ControlType GetType() const override { return TYPE_BUTTON; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetColor(const Color& value) override { color = value; }
    void SetSize(Vec2 size) override;
    void SetState(unsigned int value) override;
    Vec2 textureOffset, stateOffset;
    Picture picture;
    Color color;
};

class GridButton : public ButtonBase {
public:
    ControlType GetType() const override { return TYPE_GRID_BUTTON; }
    GridButton() { size = Vec2(256, 38); }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetColor(const Color& value) override { grid.SetColor(value); }
    void SetSize(Vec2 size) override;
    void SetState(unsigned int value) override;
    Grid grid;
};

// Fades what is in it.
class AlphaAnimation : public Control {
public:
    enum Cycle { CYCLE_ONCE, CYCLE_LOOP, CYCLE_BOUNCE, CYCLE_ONE_BOUNCE };
    enum Curve { CURVE_LINEAR, CURVE_POWER, CURVE_ROOT };
    ControlType GetType() const override { return TYPE_ALPHA; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetSize(Vec2 size) override;
    void SetProgress(float value);
    float progress = 0, speed = 1, pause = 0, endPause = 0, pauseLeft = 0, power = 2;
    int cycle = CYCLE_LOOP, curve = CURVE_LINEAR;
    float alphaStart = 0, alphaEnd = 1;
    std::unique_ptr<Picture> picture;
};

// A screen or a part of one, with an XML file and a script of its own. Its file is read when it is laid out.
class Context : public Control {
public:
    ControlType GetType() const override { return TYPE_LUA; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void AddChild(Control* child) override;
    void SetHidden(bool hidden) override;
    // Without its extension. Reads it at once.
    void SetFile(const char* file);
    // The first control with a name keeps it.
    void Register(const char* name, Control* control);
    // A name, or a path such as "MainMenu/MainStack".
    Control* LookUpControl(const char* path) const;
    bool FindStyle(const char* name, Node* style) const;
    void FindColorSet(const char* name, ColorSet* set) const;
    std::string file, font, fontStyle;
    ColorSet colors;

private:
    bool LoadFile();
    void ReadAttributes(const Node& root);
    XmlDocument_004fed30 m_document;
    bool m_hasStyles = false;
    Node m_styles;
    std::map<std::string, Node> m_templates;
    std::map<std::string, ColorSet> m_colorSets;
    std::map<std::string, Control*> m_names;
};

// Named colours, from one file.
struct ColorFile {
    std::map<std::string, Color> colors;
    std::map<std::string, ColorSet> sets;
};

class Manager {
public:
    // The files come from the engine's list, so OpenGameFiles and OpenPackages come first. The rules' colours are optional.
    Manager(int width, int height, const Database::Connection* rules, void (*log)(const char* text));
    ~Manager();
    Manager(const Manager&) = delete;
    static Manager& Get();

    // Null for elements that aren't controls. The control belongs to the caller.
    Control* MakeControl(const Node& node, Context* context);
    bool FindStyle(const char* name, Node* style) const;
    // False if no colour has the name.
    bool FindColor(const std::string& name, Color* color) const;
    // "Name", "Name,alpha" or "r,g,b[,a]"
    void ReadColor(const std::string& text, Color* color) const;
    bool FindColorSet(const std::string& name, ColorSet* set) const;
    const Texture* LoadTexture(const char* file);
    // Puts a screen on top and shows it.
    void AddScreen(Context* screen);
    void Log(const std::string& text) const;

    // Screens use their "_small.xml" files where there are any. The game's own setting picks this below 1100 lines.
    bool smallInterface = false;

    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }
    // Kinds of controls that files asked for and that aren't ported, with how many of each.
    const std::map<std::string, int>& GetMissing() const { return m_missing; }

private:
    bool LoadColors(const char* file, ColorFile* colors) const;
    bool FindAtlasColor(const std::string& name, Color* color) const;

    int m_width, m_height;
    void (*m_log)(const char* text);
    std::vector<Context*> m_screens;
    // By the interface that brings them, the last one first, then by kind
    typedef std::pair<int, int> Rank;
    std::map<Rank, std::unique_ptr<XmlDocument_004fed30>> m_skinStyles;
    XmlDocument_004fed30 m_styles;
    ColorFile m_colors;
    std::map<Rank, ColorFile> m_skinColors;
    std::map<std::string, Texture> m_textures;
    std::map<std::string, int> m_missing;
};

}
}
