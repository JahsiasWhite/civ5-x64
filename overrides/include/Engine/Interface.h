// The engine's interface: its controls, the XML files that describe them, and where everything goes on the screen.
#pragma once
#include "../../exe/art_xml.h"
#include "Drawing.h"
#include "Textures.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Database { class Connection; }

struct lua_State;

namespace Engine {

class LuaHost;

namespace UI {

struct ColorSet {
    ColorSet() { colors[3] = {0, 0, 0, 0}; }
    Color colors[4];
};

enum ControlType {
    TYPE_BASE, TYPE_BUTTON, TYPE_IMAGE, TYPE_TEXT, TYPE_SCROLL, TYPE_FLIP, TYPE_SLIDE, TYPE_ALPHA, TYPE_LUA, TYPE_STACK, TYPE_GRID,
    TYPE_CHECK_BOX, TYPE_SCROLL_PANEL, TYPE_BAR, TYPE_COLOR_BOX, TYPE_BOX_BUTTON, TYPE_METER, TYPE_TEXT_BUTTON, TYPE_WORLD_ANCHOR,
    TYPE_RADIO, TYPE_SLIDER, TYPE_GRID_BUTTON, TYPE_EDIT_BOX, TYPE_PULL_DOWN, TYPE_TEXTURE_BAR, TYPE_LINE,
};

enum ControlFlags : unsigned int {
    FLAG_LAID_OUT = 1,
    FLAG_HIDDEN = 2,
    FLAG_SHARES_INPUT = 4, // a modal that lets the screens have what it doesn't take
    FLAG_LOADED = 8,
    // The anchor, and whether the control is outside its parent on that side
    FLAG_CENTER_X = 0x10, FLAG_RIGHT = 0x20, FLAG_OUTSIDE_X = 0x40,
    FLAG_CENTER_Y = 0x80, FLAG_BOTTOM = 0x100, FLAG_OUTSIDE_Y = 0x200,
    FLAG_TAKES_BUTTONS = 0x400, FLAG_TAKES_MOVES = 0x800, FLAG_TAKES_WHEEL = 0x1000,
    FLAG_ONLY_UNDER_MOUSE = 0x2000,
    FLAG_HAS_TIP = 0x4000,
    FLAG_WATCHES_MOUSE = 0x8000,
    FLAG_UNDER_MOUSE = 0x10000,
    FLAG_DISABLED = 0x20000,
    FLAG_NO_CLIP = 0x40000,
    FLAG_MODAL = 0x80000,
    FLAG_FULL_WIDTH = 0x100000, FLAG_FULL_HEIGHT = 0x200000,
    // Each class has its own from here on.
    BOX_HIDDEN = 0x400000,
    IMAGE_SHARP = 0x400000,
    ANIMATION_REVERSED = 0x400000, ANIMATION_STOPPED = 0x800000,
    GRID_AUTO_SIZE = 0x400000, GRID_ONE_STATE = 0x800000,
    BUTTON_LEFT_DOWN = 0x400000, BUTTON_RIGHT_DOWN = 0x800000, BUTTON_MIDDLE_DOWN = 0x1000000,
    BUTTONS_DOWN = BUTTON_LEFT_DOWN | BUTTON_RIGHT_DOWN | BUTTON_MIDDLE_DOWN,
    BUTTON_LET_GO = 0x4000000, SLIDER_LET_GO = 0x8000000, // no longer waits for the mouse, as of the next update
    BUTTON_NO_SOUND = 0x2000000, BUTTON_HAS_TEXT = 0x8000000, BUTTON_NO_TEXTURE = 0x10000000, BUTTON_OWN_STEP = 0x20000000,
    BUTTON_TEXT_ANCHOR = 0x40000000, BUTTON_ONE_STATE = 0x80000000u,
    BAR_HAS_BACKGROUND = 0x400000, TEXTURE_BAR_HAS_SHADOW = 0x400000, METER_HAS_SHADOW = 0x400000,
    CHECK_BOX_CHECKED = 0x8000000,
    SLIDER_VERTICAL = 0x10000000,
    PANEL_VERTICAL = 0x400000, PANEL_DISABLES_BAR = 0x800000, PANEL_BAR_HIDDEN = 0x1000000, PANEL_HAS_FIXED = 0x2000000,
    PANEL_FULL_CLIP = 0x4000000,
    PULL_DOWN_OPEN = 0x400000, PULL_DOWN_PRESSED = 0x1000000, PULL_DOWN_SCROLL_SPACE = 0x2000000, PULL_DOWN_AUTO_SIZE = 0x4000000,
    EDIT_FOCUSED = 0x400000, EDIT_SHOWS_CURSOR = 0x800000, EDIT_SHOWS_HIGHLIGHT = 0x10000000,
    EDIT_NUMBERS = 0x1000000, EDIT_ALWAYS = 0x2000000, EDIT_KEEPS_FOCUS = 0x4000000, EDIT_CALLS_ON_CHAR = 0x8000000, EDIT_OBSCURED = 0x20000000,
    // What these two mean isn't known. An edit box takes the second one from its label.
    LABEL_FLAG_24 = 0x1000000, LABEL_READS_TAGS = 0x8000000, // such as [ICON_GOLD]
    LABEL_LOADED = 0x2000000, LABEL_OWN_COLORS = 0x4000000, LABEL_REDUCE = 0x10000000, LABEL_NEVER_IME = 0x20000000,
    LABEL_ALWAYS_IME = 0x40000000, LABEL_OBSCURED = 0x80000000u,
    WORLD_ANCHOR_SCALES = 0x400000,
    CONTEXT_WATCHES_FILES = 0x400000, CONTEXT_UPDATES = 0x800000, CONTEXT_STARTS = 0x1000000, CONTEXT_ENDS = 0x2000000, CONTEXT_TAKES_INPUT = 0x4000000, CONTEXT_WATCHES_HIDING = 0x8000000,
    CONTEXT_DEFERRED = 0x10000000,
    FLAG_POPUP = 0x20000000, // in the queue of popups, for what is put there
};

class Context;
typedef XmlNode_004a5200 Node;

struct ScriptReference;
typedef std::shared_ptr<ScriptReference> ScriptFunction;

// Where controls give their names
class NameTable {
public:
    virtual void Register(const char* name, class Control* control) = 0;
    virtual Control* LookUpControl(const char* name) const = 0;
protected:
    ~NameTable() {}
};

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
    void RemoveChild(Control* child); // and deletes it
    void RemoveChildren();
    void InsertChild(Control* child, unsigned int place);
    void SetParent(Control* wanted);
    void SetAnchor(const char* text); // "R,C"
    virtual void UpdatePosition();
    virtual void SetHidden(bool hidden);
    virtual void SetDisabled(bool disabled);
    virtual void SetColor(const Color&) {}
    virtual void SetSize(Vec2 size);
    virtual void UpdateBounds();
    // Draws the control and everything in it. The point and the alpha are its parent's.
    virtual void Draw(const DrawPass& pass, const Vec2& point, float alpha) const;
    // Offers a message to the control and everything in it. True if one of them took it. The point is the parent's,
    // the numbers are those that Windows sends.
    virtual bool PassInput(unsigned int message, int wide, int extra, const Vec2& point);
    // Whether the mouse is over the control. The point is its parent's.
    virtual bool Contains(const Vec2& point) const;
    virtual void MouseEnter();
    virtual void MouseLeave();
    // Moves the animations in it on. What is hidden stands still.
    virtual void Update(float seconds);
    // Starts the animations in it again.
    virtual void Restart();

    void SetOffset(Vec2 offset);
    // The screen has a new size. A control whose Size says "Full" follows it.
    void OnScreenSize();
    void SetName(const char* name);
    void ReprocessAnchoring();
    // Null takes the tip away.
    void SetTip(const char* text);
    // The name of a ToolTipType. It goes before the text.
    void SetTipType(const char* type);
    // Fills the tip when it is shown.
    void SetTipHandler(std::function<void(Control&)> handler);
    // The mouse is now over the control.
    void ShowTip();
    // Gives the context the names of this control and of those in it.
    virtual void RegisterNames(NameTable& table);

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
    bool hasTipText = false, hasTipType = false; // they can be empty
    std::function<void(Control&)> tipHandler;
    ScriptFunction tipScript;
    std::vector<Control*> children;
    std::vector<Control*> shownUnderMouse, hiddenUnderMouse; // among the children

protected:
    void LoadStyle(const Node& node, Context* context);
    void UpdateExtent();
    Vec2 GetChildrenSize() const; // the largest, without those outside
    void DrawChildren(const DrawPass& pass, const Vec2& point, float alpha) const;
    bool DispatchInput(unsigned int message, int wide, int extra, const Vec2& point);
    bool FilterMessage(unsigned int message, const Vec2& point) const;
    void ApplyMouseOver(bool over);
    Vec2 Place(const Vec2& point) const { return Vec2(position.x + point.x, position.y + point.y); }
};

class Box : public Control {
public:
    ControlType GetType() const override { return TYPE_COLOR_BOX; }
    void Load(const Node& node, Context* context) override;
    void SetColor(const Color& value) override { color = value; }
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    Color color;
};

class Line : public Control {
public:
    ControlType GetType() const override { return TYPE_LINE; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetColor(const Color& value) override { color = value; }
    // These change the size too.
    void SetStart(Vec2 value);
    void SetEnd(Vec2 value);
    void SetWidth(float value);
    // Outside the world, what is in it isn't drawn.
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    Vec2 start, end; // from its own place
    Color color;
    float width = 1;
    LineVertex corners[4];

private:
    void UpdateCorners();
};

class Image : public Control {
public:
    enum Stretch { STRETCH_NOT_SET, STRETCH_NONE, STRETCH_UNIFORM, STRETCH_FILL, STRETCH_UNIFORM_TO_FILL };
    ControlType GetType() const override { return TYPE_IMAGE; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetColor(const Color& value) override { picture.color = value; }
    void SetSize(Vec2 size) override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    bool SetTexture(const char* file);
    bool SetTextureAndResize(const char* file);
    void Resize(Vec2 size); // and its texture, as its stretch says
    Picture picture;
    Stretch stretch = STRETCH_NOT_SET;
    Vec2 textureSize;
};

class Label : public Control {
public:
    Label() { flags |= LABEL_FLAG_24 | LABEL_READS_TAGS; } // 006bcc60
    ControlType GetType() const override { return TYPE_TEXT; }
    void Load(const Node& node, Context* context) override;
    void LoadText(const Node& node, Context* owner);
    // The size stays 0 until fonts are ported.
    void Layout() override;
    void SetText(const char* value);
    void SetColorByName(const char* name);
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
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    bool PassInput(unsigned int message, int wide, int extra, const Vec2& point) override;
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
    void SetTextureOffset(Vec2 offset);
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    Vec2 partPosition[PARTS], partSize[PARTS], partStart[PARTS], partEnd[PARTS];
    // Of the whole texture
    Vec2 startPart[PARTS], sizePart[PARTS];
    Vec2 padding, kerningX, kerningY, stateOffset, textureOffset, stateStart;
    Color color;
    const Texture* texture = nullptr;

    // Its texture and the nine parts
    void LoadParts(const Node& node);
    // For the current size, once the grid is laid out
    void UpdateParts();
    // As big as its children need
    void UpdateGrid();

private:
    void SizeToChildren();
    void UpdateTexture();
    void FillConstants(const DrawPass& pass, const Vec2& point, float alpha) const;
    unsigned int MakeRecord(DrawQueue& queue) const;
};

class ButtonBase : public Control {
public:
    enum Event { EVENT_LEFT_CLICK, EVENT_RIGHT_CLICK = 2, EVENT_MIDDLE_CLICK, EVENT_MOUSE_ENTER = 5, EVENT_MOUSE_LEAVE, EVENTS };
    ButtonBase() { flags |= FLAG_WATCHES_MOUSE; }
    void Layout() override;
    virtual void SetState(unsigned int value) { state = value; }
    void SetDisabled(bool disabled) override;
    void MouseEnter() override;
    void MouseLeave() override;
    bool PassInput(unsigned int message, int wide, int extra, const Vec2& point) override;
    void Update(float seconds) override;
    // A mouse button went up somewhere after this one was pressed.
    virtual void OnMouseUp(unsigned int message);
    virtual void Click(Event event);
    void SetText(const char* value);
    // They get the button's two numbers.
    std::function<void(int, int)> handlers[EVENTS];
    ScriptFunction scripts[EVENTS]; // these also get the button and where it was clicked
    int void1 = 0, void2 = 0;
    unsigned int state = 0;
    Vec2 clickPlace; // where the mouse was on the button at the last click
    std::unique_ptr<Label> label;

protected:
    void Tell(Event event);
    bool HandleMouse(unsigned int message, bool inside, const Vec2& point);
    void LoadButton(const Node& node, Context* context);
};

class Button : public ButtonBase {
public:
    ControlType GetType() const override { return TYPE_BUTTON; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetColor(const Color& value) override { picture.color = value; }
    void SetSize(Vec2 size) override;
    void SetState(unsigned int value) override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    bool SetTexture(const char* file);
    void SetTextureOffset(Vec2 offset);
    Vec2 textureOffset, stateOffset;
    Picture picture;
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
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    void SizeToChildren();
    Grid grid;
};

// Two boxes: how full the bar is, and what is behind it.
class Bar : public Control {
public:
    enum Direction { TO_TOP, TO_BOTTOM, TO_LEFT, TO_RIGHT };
    ControlType GetType() const override { return TYPE_BAR; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    void SetPercent(float part); // from 0 to 1
    Box foreground, background;
    Color foregroundColor{0, 1, 0, 1}, backgroundColor{0, 0, 0, 1};
    int direction = TO_RIGHT;
};

class TextureBar : public Control {
public:
    TextureBar() { picture.sampler = shadow.sampler = 9; } // 006c1d50
    ControlType GetType() const override { return TYPE_TEXTURE_BAR; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    Picture picture, shadow;
    void SetPercent(float part); // from 0 to 1
    void SetShadowPercent(float part);
    float percent = 0, shadowPercent = 0;
    Vec2 pictureOffset, shadowOffset; // how full the bar is moves these
    Vec2 textureOffset;
    Color shadowColor{1, 1, 1, 0.5f};
    int direction = Bar::TO_RIGHT;
};

// A ring that fills. The ring itself isn't drawn.
class Meter : public Control {
public:
    ControlType GetType() const override { return TYPE_METER; }
    void Load(const Node& node, Context* context) override;
    void SetPercent(float part); // from 0 to 1
    void SetShadowPercent(float part);
    const Texture* texture = nullptr; // of the ring and its shadow
    Color color{1, 1, 1, 1}, shadowColor{1, 1, 1, 1};
    float shadowAlpha = 0.5f;
    float percent = 0, shadowPercent = 0;
};

// A text whose colours and style follow the button's state.
class TextButton : public ButtonBase {
public:
    ControlType GetType() const override { return TYPE_TEXT_BUTTON; }
    void Load(const Node& node, Context* context) override;
    void LoadText(const Node& node, Context* context);
    void Layout() override;
    void SetState(unsigned int value) override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    Label text;
    // Normal, under the mouse, pressed, disabled
    ColorSet stateColors[4];
    std::string stateStyles[4];
    std::string styleFont; // the styles' numbers are this font's, which may not be the text's
};

class BoxButton : public ButtonBase {
public:
    ControlType GetType() const override { return TYPE_BOX_BUTTON; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetColor(const Color& value) override { box.SetColor(value); }
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    Box box;
};

class CheckBox : public ButtonBase {
public:
    CheckBox();
    ControlType GetType() const override { return TYPE_CHECK_BOX; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetState(unsigned int value) override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    bool Contains(const Vec2& point) const override;
    void Click(Event event) override;
    virtual void SetCheck(bool checked);
    void SetCheckAndTell(bool checked);
    std::function<void(bool, int, int)> checkHandler;
    ScriptFunction checkScript;
    Picture check;
    Button button;
    TextButton text;
    Vec2 checkSize{32, 32}, checkOffset;
};

// Of the buttons with the same group in the same context, one is checked.
class RadioButton : public CheckBox {
public:
    ControlType GetType() const override { return TYPE_RADIO; }
    ~RadioButton() override;
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void Click(Event event) override;
    void SetCheck(bool checked) override;
    // Another one was checked.
    void OnChecked(const RadioButton& other);
    std::string group;
    bool hasGroup = false; // those without one are a group of their own, in all contexts
};

// A shuttle that moves along a track.
class Slider : public ButtonBase {
public:
    ControlType GetType() const override { return TYPE_SLIDER; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetColor(const Color& value) override { track.SetColor(value); }
    // Only its length changes.
    void SetSize(Vec2 size) override;
    void SetState(unsigned int value) override;
    void SetValue(float value); // from 0 to 1
    void SetValueAndTell(float value);
    bool PassInput(unsigned int message, int wide, int extra, const Vec2& point) override;
    void Update(float seconds) override;
    void OnMouseUp(unsigned int message) override;
    std::function<void(float, int, int)> valueHandler;
    ScriptFunction valueScript;
    // How much of the slider the shuttle takes up
    void SetShuttleRatio(float ratio);
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    Grid shuttle, track;
    float value = -1, wheelSteps = 15;
    short range = 0; // how far the shuttle can go
    short gutter = 0; // room at each end
    short grabbed = 0; // where on the shuttle the mouse holds it

private:
    void UpdateRange();
    void FollowMouse(const Vec2& place);
};

// Shows a part of what is in it, which two buttons and a slider move.
class ScrollPanel : public Control {
public:
    ControlType GetType() const override { return TYPE_SCROLL_PANEL; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void UpdatePosition() override;
    void SetSize(Vec2 size) override;
    void RegisterNames(NameTable& table) override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    bool PassInput(unsigned int message, int wide, int extra, const Vec2& point) override;
    // After a change of what is in it
    void CalculateInternalSize();
    void SetScrollValue(float value); // from 0 to 1
    std::unique_ptr<Button> upButton, downButton;
    std::unique_ptr<Slider> scrollBar;
    Vec2 innerSize;
    Rect innerBounds;
    Vec2 scroll; // how far its inside has moved
    float scrollValue = 0, ratio = 1; // the ratio is how much of the inside shows
    float scrollStart = 0, scrollEnd = 0;
    float step = 0; // for one click or one turn of the wheel
    ScriptFunction upEndScript, downEndScript; // for scrolling past an end
};

// A button that opens a list: a stack in a scroll panel in a grid.
class PullDown : public Control {
public:
    ~PullDown() override;
    ControlType GetType() const override { return TYPE_PULL_DOWN; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void RegisterNames(NameTable& table) override;
    void SetDisabled(bool disabled) override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    bool PassInput(unsigned int message, int wide, int extra, const Vec2& point) override;
    // Opens or closes the list.
    void Toggle();
    // Makes an entry from a template. The table gets the names of its controls. Null if there is no such template.
    Control* BuildEntry(const char* name, NameTable& table);
    // An entry was chosen. The numbers are its button's.
    void Choose(int void1, int void2);
    std::function<void(int, int)> selectionHandler;
    ScriptFunction selectionScript;
    // After a change of the entries
    void CalculateInternals();
    std::unique_ptr<Control> button;
    Grid grid;
    ScrollPanel panel;
    Stack stack; // the entries
    unsigned int scrollThreshold = 100; // the list's largest height
    float entryWidth = 0, scrollSpace = 0;
    std::map<std::string, Node> templates; // what the entries are made from
    const Vec2& GetKeptPoint() const { return m_keptPoint; }

private:
    // Where the list was when it was last drawn, or got input, closed. It stays there while it is open.
    mutable Vec2 m_keptPoint;
    mutable float m_keptUnknown54 = 1, m_keptDepth = 0;
    mutable Rect m_keptClip;
    mutable bool m_hasClip = false;
};

class EditBox : public Control {
public:
    ControlType GetType() const override { return TYPE_EDIT_BOX; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    void Update(float seconds) override;
    bool PassInput(unsigned int message, int wide, int extra, const Vec2& point) override;
    ~EditBox();
    void SetText(const char* value);
    void Clear();
    // What is typed goes to the box that has the focus.
    void TakeFocus();
    void LoseFocus();
    void OnMouseUp();
    bool OnKey(int key);
    bool OnChar(unsigned int character);
    ScriptFunction textScript; // gets the text, the box and whether it is finished
    int void1 = 0, void2 = 0;
    Label text;
    Box cursor, highlight;
    float cursorTime = 0; // since the cursor last came or went
    // -1 for no limit in characters
    int maxBytes = 512, maxLength = -1, focusStop = -1;

private:
    void Call(bool finished);
    void Erase(size_t from, size_t to);
    std::string m_saved;   // what Escape brings back
    size_t m_cursor = 0;   // in bytes
    Vec2 m_clickPoint;
};

class Animation : public Control {
public:
    enum Cycle { CYCLE_ONCE, CYCLE_LOOP, CYCLE_BOUNCE, CYCLE_ONE_BOUNCE };
    enum Curve { CURVE_LINEAR, CURVE_POWER, CURVE_ROOT };
    virtual void SetProgress(float value) = 0;
    void Update(float seconds) override;
    void Restart() override;
    float progress = 0, speed = 1, pause = 0, endPause = 0, pauseLeft = 0, power = 2;
    int cycle = CYCLE_LOOP, curve = CURVE_LINEAR;
    ScriptFunction endScript; // gets the control and its progress

protected:
    void LoadAnimation(const Node& node, Context* context);
    void LayoutAnimation();

private:
    float ApplyCurve(float value) const;
};

// Fades what is in it.
class AlphaAnimation : public Animation {
public:
    ControlType GetType() const override { return TYPE_ALPHA; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetSize(Vec2 size) override;
    void SetProgress(float value) override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    float alphaStart = 0, alphaEnd = 1;
    std::unique_ptr<Picture> picture;
};

// Moves what is in it.
class SlideAnimation : public Animation {
public:
    ControlType GetType() const override { return TYPE_SLIDE; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetProgress(float value) override;
    Vec2 slideStart, slideEnd;
};

// Moves its texture.
class ScrollAnimation : public Animation {
public:
    ControlType GetType() const override { return TYPE_SCROLL; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetProgress(float value) override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    Picture picture;
};

// Shows one part of its texture after another.
class FlipAnimation : public Animation {
public:
    ControlType GetType() const override { return TYPE_FLIP; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void SetProgress(float value) override;
    void SetFrame(int frame);
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    Picture picture;
    Vec2 step; // from one frame to the next, in the texture
    float frameRate = 30;
    int lastFrame = 0, frame = 0, columns = 1;
};

// f_00795120, f_00795080, f_00795040. The original waits for Windows to tell of a change; this looks when it is asked.
class FileWatch {
public:
    void Start(const std::wstring& path);
    bool IsChanged() const;
    void Reset();
private:
    std::wstring m_path;
    unsigned long long m_time = 0;
};

// A screen or a part of one, with an XML file and a script of its own. Its file is read when it is laid out.
class Context : public Control, public NameTable {
public:
    ~Context() override;
    ControlType GetType() const override { return TYPE_LUA; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    void AddChild(Control* child) override;
    void SetHidden(bool hidden) override;
    // Without its extension. Reads it at once.
    void SetFile(const char* file);
    // The first control with a name keeps it.
    void Register(const char* name, Control* control) override;
    // A name, or a path such as "MainMenu/MainStack".
    Control* LookUpControl(const char* path) const override;
    bool FindStyle(const char* name, Node* style) const;
    void FindColorSet(const char* name, ColorSet* set) const;
    std::string file, font, fontStyle;
    ColorSet colors;

    bool PassInput(unsigned int message, int wide, int extra, const Vec2& point) override;
    void Update(float seconds) override;
    // Makes a control from one of the file's templates, in the parent or in this. The table gets its names.
    Control* BuildInstance(const char* name, NameTable& table, Control* parent = nullptr, int place = -1);
    Context* LoadNewContext(const char* file);
    // Ends its script and what is in it, and reads both files again.
    void Reload();
    // Reads it if it still waits.
    void LoadDeferred();
    void TellHidden(bool hidden);
    // Of its script
    ScriptFunction updateScript, shutdownScript, startScript, inputScript, hideScript;

protected:
    void Shut();
    void RunScript();
    bool LoadFile();
    void ReadDocument();
    void ReadAttributes(const Node& root);
    XmlDocument_004fed30 m_document;
    bool m_hasStyles = false;
    Node m_styles;
    std::map<std::string, Node> m_templates;
    std::map<std::string, ColorSet> m_colorSets;
    std::map<std::string, Control*> m_names;
    lua_State* m_thread = nullptr;
    FileWatch m_fileWatch, m_scriptWatch;
};

// The screen with the tip that is beside the mouse. Its script calls RegisterBasicControls; until then there are no tips.
class ToolTips : public Context {
public:
    // The root is at the mouse, the store holds the kinds of tips, and the text is in the grid, for tips that are only text.
    void RegisterBasicControls(Control* root, Control* store, Label* text, Grid* grid);
    // From a screen's ToolTipType element. Takes the place of the one with its name.
    void AddType(const Node& node, Context* owner);
    void AddType(const std::string& name, Control* tip);
    void RemoveType(const std::string& name);
    // Gives the table the names of the controls in a kind of tip.
    void GetTypeControls(const std::string& name, NameTable& table) const;
    void SetToolTipType(const std::string& name);
    void SetToolTipString(const char* text);
    // What the mouse is over. The first one counts, until Follow or null.
    void SetTarget(Control* target);
    // For after each message of the mouse: shows the target's tip or hides it, and places it.
    void Follow();
    void RefreshIfShown(Control* control);
    // The control is going away.
    void Forget(const Control* control);
    // Before the screen is read again
    void Reset();
    Control* GetTarget() const { return m_target; }
    Control* GetShown() const { return m_shown; }
    const std::string& GetCurrent() const { return m_current; }

private:
    void Select(const std::string& name);
    void Place();

    Control *m_root = nullptr, *m_store = nullptr;
    Label* m_text = nullptr;
    Grid* m_grid = nullptr;
    Control *m_target = nullptr, *m_shown = nullptr;
    std::map<std::string, Control*> m_tips; // the grid has no name
    std::string m_current = std::string(1, 0);
    bool m_ready = false, m_visible = false;
};

// Named colours, from one file.
struct ColorFile {
    std::map<std::string, Color> colors;
    std::map<std::string, ColorSet> sets;
};

// A letter: its place in the font's textures, its box on the line, and how far the next letter is.
struct Glyph {
    Rect texture, box;
    float advance = 0;
};

class Font {
public:
    struct FontTexture {
        std::string name;
        std::string file;
        bool allowColor = false;
        Texture picture;
    };
    struct Style {
        std::string name;
        int layers[3] = {-1, -1, -1}; // textures
    };

    // The name of its description, without ".ggxml". False if something in it is missing.
    bool Load(const std::string& name);
    // The first letter stands for those that the font doesn't have. The font must have letters.
    const Glyph& GetGlyph(unsigned int code) const;
    bool HasGlyph(unsigned int code) const { return m_glyphsByCode.count(code) != 0; }
    // The first style if there is none with the name
    unsigned int FindStyle(const char* name) const;
    // Of one of the textures' indexes and of its tiles
    Vec2 GetIndexSize(unsigned int texture) const;
    Vec2 GetTilesSize(unsigned int texture) const;
    unsigned int GetLineHeight() const { return (unsigned int)((unsigned int)height * 1.2f); }

    std::string name;
    int ascent = 0, descent = 0, height = 0;
    std::vector<Style> styles;
    std::vector<FontTexture> textures;
    std::vector<Glyph> glyphs;

private:
    void AddTexture(const Node& node);
    void AddStyle(const Node& node);
    void AddGlyph(const Node& node, int spacing, int textureHeight, int textureWidth);

    std::map<unsigned int, unsigned int> m_glyphsByCode;
};

// How the world is seen. As it goes around, it is drawn more than once.
struct WorldCamera {
    enum Mode { NONE, PERSPECTIVE, FLAT }; // the last one is the strategic view
    struct Copy {
        Vec3 offset; // for the strategic view, what is in the middle of the screen
        float view[4][4] = {};
    };
    Mode mode = NONE;
    std::vector<Copy> copies;
    float projection[4][4] = {};
    // For the strategic view
    float zoom = 1;
    Vec2 flatScale{1, 1}, flatOffset;
    int flatWidth = 0, flatHeight = 0;
};

// Stays at a point of the world, with what is in it.
class WorldAnchor : public Control {
public:
    ~WorldAnchor() override;
    ControlType GetType() const override { return TYPE_WORLD_ANCHOR; }
    void Load(const Node& node, Context* context) override;
    void Layout() override;
    bool PassInput(unsigned int message, int wide, int extra, const Vec2& point) override;
    void Draw(const DrawPass& pass, const Vec2& point, float alpha) const override;
    void UpdateBounds() override {}
    void SetWorldPosition(const Vec3& value);
    // Finds its place on the screen. It has FLAG_ONLY_UNDER_MOUSE while it is off the screen.
    void Follow();

    float distance = 1; // from the viewer
    float depth = 0;
    Rect reach = {32766, 32766, -32766, -32766}; // of what is in it. It never shrinks.
    Vec3 worldPosition;
    Vec3 place; // in the copy that is on the screen, if it gets smaller with the distance
};

class Manager {
public:
    // The files come from the engine's list, so OpenGameFiles and OpenPackages come first. The rules' colours are optional.
    Manager(int width, int height, const Database::Connection* rules, void (*log)(const char* text));
    ~Manager();
    Manager(const Manager&) = delete;
    // Screens read after this run their scripts. It must outlive the interface.
    LuaHost* scripts = nullptr;
    static Manager& Get();

    // Null for elements that aren't controls. The control belongs to the caller.
    Control* MakeControl(const Node& node, Context* context);
    bool FindStyle(const char* name, Node* style) const;
    // False if no colour has the name.
    bool FindColor(const std::string& name, Color* color) const;
    // "Name", "Name,alpha" or "r,g,b[,a]"
    void ReadColor(const std::string& text, Color* color) const;
    bool FindColorSet(const std::string& name, ColorSet* set) const;
    // Null without a name. For a file that can't be read, the one that stands for missing ones.
    const Texture* LoadTexture(const char* file);
    const Texture* LoadMissingTexture();
    // Reads it each time. False if it can't be read.
    bool ReadPicture(const std::string& path, Texture* texture) const;
    // Gets each file that is read, with the number of its record.
    std::function<void(unsigned int record, const TextureFile& file)> textureHandler;
    // One that is already read
    void AddTexture(const Texture& texture) { m_textures[texture.file] = texture; }
    // Shows a screen. It is drawn before the others, and gets input before them.
    void AddScreen(Context* screen);
    // Hides it. It belongs to the caller again.
    void RemoveScreen(Context* screen);
    void Log(const std::string& text) const;

    // Screens use their "_small.xml" files where there are any. The game's own setting picks this below 1100 lines.
    bool smallInterface = false;
    // Sets that whenever the size changes. Screens that are already read keep their files.
    bool autoSmallInterface = false;

    // Moves the anchors.
    void SetWorldCamera(const WorldCamera& camera);
    const WorldCamera& GetWorldCamera() const { return m_worldCamera; }
    bool hideWorldAnchors = false;
    bool showBounds = false; // outlines every control, to look for mistakes
    std::unique_ptr<Box> boundsEdge; // draws them
    // Whether the language needs the larger font
    bool extendedFont = false;
    void ReadExtendedFont(const Database::Connection& rules);
    std::vector<WorldAnchor*> worldAnchors; // those that are laid out

    // Fits what fills the screen to its new size.
    void SetScreenSize(int width, int height);
    // Once for each time the control asks
    void FollowScreenSize(Control* control) { m_followers.push_back(control); }
    void StopFollowing(Control* control);

    // One frame: closed modals go away, then animations move on.
    void Update(float seconds);

    // Puts everything that is shown into the queue, and what is in the world into queue.world, if there is one.
    void Draw(int target, DrawQueue& queue, InterfaceFrame* frame) const;

    // Takes a message of the window, with Windows' numbers. True if the interface used it.
    bool HandleMessage(unsigned int message, int wide, int extra);
    // Tells the buttons that wait for it that a mouse button went up. The message is Windows'.
    void ReleaseMouse(unsigned int message);
    // Does that for the messages since the last time. Update calls it.
    void SendReleases();
    void AwaitMouseUp(ButtonBase* button);
    void StopAwaitingMouseUp(const Control* button);
    std::vector<RadioButton*> radioButtons; // those that are laid out

    // Modals get input before everything else.
    void PushModal(Control* control, bool sharesInput);
    // It stays in the list until DropClosedModals, which is for the start of a frame.
    void PopModal(Control* control);
    void DropClosedModals();
    const std::vector<Control*>& GetModals() const { return m_modals; }
    const std::vector<Control*>& GetClosedModals() const { return m_closedModals; }

    // One popup is shown at a time, over the screens: the first in the queue, which has the highest priority.
    struct Popup { Control* control; unsigned int priority; };
    void QueuePopup(Control* control, unsigned int priority);
    void DequeuePopup(Control* control);
    // All popups and modals
    void PopAllInterrupts();
    Control* GetShownPopup() const { return m_shownPopup; }
    const std::vector<Popup>& GetPopups() const { return m_popups; }
    // A screen, or a context in one, by the name of its file
    Context* GetNamedContext(const char* name, unsigned int number) const;
    // The path starts with a screen's name.
    Control* LookUpControl(const char* path) const;
    Context* GetVisibleNamedContext(const char* name) const;
    unsigned int CountNamedContexts(const char* name) const;
    static constexpr unsigned int CURSORS = 64;
    int SetCursor(int type); // gives the last one
    std::function<void(int type)> cursorHandler;
    // On a 3D screen (NVIDIA's stereo) the mouse has a moving picture too. Nothing places it on the map yet, so it isn't drawn.
    bool stereo = false;
    bool LoadStereoCursor(int type, const char* file);
    void StartStereoCursor(); // when a game starts
    void StopStereoCursor();
    const WorldAnchor* GetStereoCursor() const { return m_stereoCursor.get(); }
    bool watchesFiles = false; // reads screens again when their files change
    int GetCursor() const { return m_cursor; }
    bool hotLoad = false; // a screen was read again in this frame
    // Asks the window for a message with the mouse's place, as what is under it may have changed.
    std::function<void()> mouseHandler;

    // Null takes the focus away.
    void SetFocus(EditBox* box);
    EditBox* GetFocus() const { return m_focus; }
    void RemoveEntered(const Control* control);
    // The control is going away.
    void Forget(const Control* control);
    static bool Exists();

    Vec2 mouse;
    Vec2 mouseChange; // the last one, from the new place to the old one
    Vec2 mousePlace, mousePlaceChange; // from -1 to 1, to the right and up. This change is from the old place to the new one.
    unsigned int mouseButtons = 0; // those that are down, with Windows' numbers
    enum HeldKey { HELD_CONTROL = 1, HELD_ALT = 2, HELD_SHIFT = 4 };
    unsigned int heldKeys = 0;
    // The mouse is dragged outside the controls: where it was and is, as in mousePlace
    std::function<void(const Vec2& from, const Vec2& to)> dragHandler;
    // Whether the window should get the mouse outside it too
    std::function<void(bool capture)> captureHandler;
    bool IsPressed() const { return m_pressed; }
    bool IsDragging() const { return m_dragging; }
    Vec2 GetPressPlace() const { return m_pressPlace; }
    // Those under the mouse that watch it: as of the last message, and those that know it
    std::vector<Control*> hovered, entered;
    std::unique_ptr<ToolTips> tips;

    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }
    // Kinds of controls that files asked for and that aren't ported, with how many of each.
    const std::map<std::string, int>& GetMissing() const { return m_missing; }

private:
    bool LoadColors(const char* file, ColorFile* colors) const;
    void MoveMouse(int extra);
    bool Drag(unsigned int message, int extra);
    bool PassMessage(unsigned int message, int wide, int extra);
    void UpdateEntered();
    bool TypeInto(EditBox& box, unsigned int message, int wide);
    void ShowFirstPopup();
    bool FindAtlasColor(const std::string& name, Color* color) const;

    int m_width, m_height;
    WorldCamera m_worldCamera;
    void (*m_log)(const char* text);
    std::vector<Context*> m_screens;
    std::vector<Control*> m_followers;
    std::vector<Control*> m_modals, m_closedModals;
    EditBox* m_focus = nullptr;
    std::vector<ButtonBase*> m_awaitingMouseUp;
    std::vector<unsigned int> m_releases; // not sent yet
    std::vector<Popup> m_popups;
    Control* m_shownPopup = nullptr;
    void ShowStereoCursor();
    struct StereoCursor { Vec2 size, hotSpot; int frames; float speed; const Texture* texture; };
    std::map<int, StereoCursor> m_stereoCursors;
    std::unique_ptr<WorldAnchor> m_stereoCursor;
    FlipAnimation* m_stereoPicture = nullptr; // in it
    int m_cursor = 0;
    float m_mouseTime = 0;
    bool m_pressed = false, m_dragging = false; // outside the controls
    Vec2 m_pressPlace;
    // By the interface that brings them, the last one first, then by kind
    typedef std::pair<int, int> Rank;
    std::map<Rank, std::unique_ptr<XmlDocument_004fed30>> m_skinStyles;
    XmlDocument_004fed30 m_styles;
    ColorFile m_colors;
    std::map<Rank, ColorFile> m_skinColors;
    unsigned int KeepTexture(const TextureFile& file) const;
    std::map<std::string, Texture> m_textures;
    std::map<std::string, int> m_missing;
};

}
}
