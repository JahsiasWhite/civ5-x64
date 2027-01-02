// The interface's controls: what their XML says, and where they go. Read from the original.
#include "Engine/Interface.h"
#include "interface_lua.h"
#include "interface_text.h"
#include "Localization/StringDictionary.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>

template <class T> bool ParseValue(T& out, const char* text, int length);

namespace Engine {
namespace UI {

static Vec2 operator+(Vec2 a, Vec2 b) { return Vec2(a.x + b.x, a.y + b.y); }
static Vec2 operator*(Vec2 a, float f) { return Vec2(a.x * f, a.y * f); }
static float Dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }

static bool operator==(const Rect& a, const Rect& b)
{
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

// 006b6990
static void Include(Rect& rect, const Rect& other, Vec2 at)
{
    rect.left = std::min(rect.left, other.left + at.x);
    rect.top = std::min(rect.top, other.top + at.y);
    rect.right = std::max(rect.right, other.right + at.x);
    rect.bottom = std::max(rect.bottom, other.bottom + at.y);
}

static float RoundAway(float value)
{
    return (float)(value >= 0 ? std::floor((double)value + 0.5) : std::ceil((double)value - 0.5));
}
static float Round(float f) { return (float)(f >= 0 ? std::floor(f + 0.5f) : std::ceil(f - 0.5f)); }

// 0069b510
static void Split(const std::string& value, std::string* first, std::string* second)
{
    const std::string text = Trim(value);
    int at = 0;
    if (!text.empty()) {
        *first = CutToken(text, &at);
        *second = CutToken(text, &at);
    }
}

// 0069b600. Returns the flags for "Full".
static unsigned int ReadPoint(const std::string& value, Vec2* point)
{
    const std::string text = Trim(value);
    unsigned int full = 0;
    int at = 0;
    if (text.empty())
        return 0;
    std::string part = CutToken(text, &at);
    if (StartsWith(part, 'F')) {
        point->x = (float)Manager::Get().GetWidth();
        full |= FLAG_FULL_WIDTH;
    } else {
        point->x = ToFloat(part);
    }
    do
        part = CutToken(text, &at);
    while (part.empty());
    if (StartsWith(part, 'F')) {
        point->y = (float)Manager::Get().GetHeight();
        full |= FLAG_FULL_HEIGHT;
    } else {
        point->y = ToFloat(part);
    }
    return full;
}

static bool ReadPoint(const Node& node, const char* name, Vec2* point)
{
    std::string text;
    if (!node.GetAttribute(&text, name))
        return false;
    ReadPoint(text, point);
    return true;
}

// 0069d8a0
static unsigned int ReadAnchor(const std::string& text)
{
    std::string x, y;
    Split(text, &x, &y);
    return (StartsWith(x, 'R') ? FLAG_RIGHT : StartsWith(x, 'C') ? FLAG_CENTER_X : 0)
        | (StartsWith(y, 'B') ? FLAG_BOTTOM : StartsWith(y, 'C') ? FLAG_CENTER_Y : 0);
}

// 0069da60
static unsigned int ReadAnchorSide(const std::string& text)
{
    std::string x, y;
    Split(text, &x, &y);
    return (StartsWith(x, 'O') ? FLAG_OUTSIDE_X : 0) | (StartsWith(y, 'O') ? FLAG_OUTSIDE_Y : 0);
}

static bool IsTrue(const Node& node, const char* name)
{
    std::string text;
    return node.GetAttribute(&text, name) && IsTrueText(text);
}

// 004865e0
template <class T> static bool ReadNumber(const Node& node, const char* name, T* value)
{
    std::string text;
    return node.GetAttribute(&text, name) && ParseValue<T>(*value, text.c_str(), (int)text.size());
}

static bool ReadColor(const Node& node, const char* name, Color* color)
{
    std::string text;
    if (!node.GetAttribute(&text, name))
        return false;
    Manager::Get().ReadColor(text, color);
    return true;
}

static bool ReadTexture(const Node& node, const char* name, const Texture** texture)
{
    std::string text;
    if (!node.GetAttribute(&text, name))
        return false;
    *texture = Manager::Get().LoadTexture(text.c_str());
    return true;
}

static void ReadMask(const Node& node, Picture* picture)
{
    if (ReadTexture(node, "MaskTexture", &picture->mask))
        picture->mode = 2;
}

// 0069f5a0
Control::~Control()
{
    if (flags & (FLAG_FULL_WIDTH | FLAG_FULL_HEIGHT))
        Manager::Get().StopFollowing(this);
    if (Manager::Exists())
        Manager::Get().Forget(this);
    for (Control* child : children)
        delete child;
}

// 0069b350
void Control::LoadStyle(const Node& node, Context* context)
{
    std::string style;
    if (!node.GetAttribute(&style, "Style"))
        return;
    Node found;
    if (!(context && context->FindStyle(style.c_str(), &found)) && !Manager::Get().FindStyle(style.c_str(), &found)) {
        Manager::Get().Log("Unidentified style: [" + style + "] in [" + (context ? context->file : std::string()) + "] [" + name + "]");
        return;
    }
    // A style that has a style of its own isn't used.
    std::string other;
    if (!found.GetAttribute(&other, "Style"))
        Load(found, context);
}

// 0069f8a0
void Control::Load(const Node& node, Context* owner)
{
    Manager& manager = Manager::Get();
    std::string text;
    context = owner;
    ReadPoint(node, "Offset", &offset);
    if (node.GetAttribute(&text, "Size")) {
        flags |= ReadPoint(text, &size);
        if (flags & (FLAG_FULL_WIDTH | FLAG_FULL_HEIGHT))
            manager.FollowScreenSize(this);
    }
    if (node.GetAttribute(&text, "Anchor"))
        flags |= ReadAnchor(text);
    if (node.GetAttribute(&text, "AnchorSide"))
        flags |= ReadAnchorSide(text);
    Color color;
    if (ReadColor(node, "Color", &color))
        SetColor(color);
    if (node.GetAttribute(&text, "ID"))
        SetName(text.c_str());
    static const struct {
        const char* name;
        unsigned int flags;
    } switches[] = {
        {"Hidden", FLAG_HIDDEN}, {"NeedsMouseOver", FLAG_WATCHES_MOUSE}, {"NoClip", FLAG_NO_CLIP},
        {"ConsumeMouse", FLAG_TAKES_BUTTONS | FLAG_TAKES_MOVES | FLAG_TAKES_WHEEL}, {"ConsumeMouseButton", FLAG_TAKES_BUTTONS},
        {"ConsumeMouseOver", FLAG_TAKES_MOVES}, {"ConsumeMouseWheel", FLAG_TAKES_WHEEL}, {"Disabled", FLAG_DISABLED},
    };
    for (const auto& s : switches) {
        if (IsTrue(node, s.name))
            flags |= s.flags;
    }
    if (node.GetAttribute(&text, "BranchAlpha"))
        branchAlpha = ToFloat(text);
    if (node.GetAttribute(&text, "ToolTip"))
        SetTip(Localization::Lookup(text.c_str()).toUTF8());
    if (node.GetAttribute(&text, "ToolTipType")) {
        tipType = text;
        hasTipType = true;
        flags |= FLAG_HAS_TIP;
    }

    Node child;
    for (int hide = 0; hide < 2; ++hide) {
        const char* const list = hide ? "HideOnMouseOver" : "ShowOnMouseOver";
        if (!node.FirstChild(&child, list, 15) || !child.FirstChild(&child, nullptr, 0))
            continue;
        do {
            if (Control* const control = manager.MakeControl(child, owner)) {
                AddChild(control);
                (hide ? hiddenUnderMouse : shownUnderMouse).push_back(control);
                if (!hide)
                    control->flags |= FLAG_ONLY_UNDER_MOUSE;
            }
        } while (child.NextSibling(&child, nullptr, 0));
        flags |= FLAG_WATCHES_MOUSE;
    }
    if (node.FirstChild(&child, nullptr, 0)) {
        do
            AddChild(manager.MakeControl(child, owner));
        while (child.NextSibling(&child, nullptr, 0));
    }
    flags |= FLAG_LOADED;
}

// 0069ec30
void Control::AddChild(Control* child)
{
    if (!child)
        return;
    child->parent = this;
    child->context = context;
    children.push_back(child);
}

void Control::RemoveChild(Control* child)
{
    const auto found = std::find(children.begin(), children.end(), child);
    if (found == children.end())
        return;
    children.erase(found);
    delete child;
}

// 0069b8c0
void Control::RemoveChildren()
{
    std::vector<Control*> old;
    old.swap(children);
    shownUnderMouse.clear();
    hiddenUnderMouse.clear();
    for (Control* child : old)
        delete child;
}

// f_0069ec90
void Control::InsertChild(Control* child, unsigned int place)
{
    AddChild(child);
    if (child && place < children.size() && children.back() == child)
        std::rotate(children.begin() + place, children.end() - 1, children.end());
}

// 0069dbf0
void Control::SetParent(Control* wanted)
{
    if (!wanted)
        return;
    if (parent)
        parent->children.erase(std::remove(parent->children.begin(), parent->children.end(), this), parent->children.end());
    wanted->AddChild(this);
}

// 0069dce0. The control stays where it is until it is placed again.
void Control::SetAnchor(const char* text)
{
    flags = (flags & ~(FLAG_CENTER_X | FLAG_RIGHT | FLAG_CENTER_Y | FLAG_BOTTOM)) | ReadAnchor(text ? text : "");
}

// 0069aa30
void Control::SetName(const char* value)
{
    name.assign(value, strnlen(value, 32));
}

// 00699280
void Control::SetHidden(bool hidden)
{
    flags = hidden ? flags | FLAG_HIDDEN : flags & ~FLAG_HIDDEN;
}

// f_0069a120
void Control::RegisterNames(NameTable& owner)
{
    if (!name.empty())
        owner.Register(name.c_str(), this);
    for (Control* child : children)
        child->RegisterNames(owner);
}

void Control::UpdateExtent()
{
    extent = Vec2(std::fabs(offset.x) + size.x, std::fabs(offset.y) + size.y);
}

// 0069a930
void Control::Layout()
{
    flags |= FLAG_LAID_OUT;
    UpdatePosition();
    UpdateExtent();
    bounds = {position.x, position.y, position.x + size.x, position.y + size.y};
    for (Control* child : children) {
        child->Layout();
        Include(bounds, child->bounds, Vec2());
    }
}

// 00699b10
void Control::UpdatePosition()
{
    position = offset;
    if (!parent)
        return;
    Vec2 room = parent->size;
    if (parent->GetType() == TYPE_SCROLL_PANEL && !(flags & (FLAG_OUTSIDE_X | FLAG_OUTSIDE_Y)))
        room = static_cast<const ScrollPanel*>(parent)->innerSize;
    if (flags & FLAG_RIGHT) {
        if (flags & FLAG_OUTSIDE_X)
            position.x += room.x;
        else
            position.x = room.x - size.x - position.x;
    } else if (flags & FLAG_CENTER_X) {
        position.x += Round((room.x - size.x) * 0.5f);
    } else if (flags & FLAG_OUTSIDE_X) {
        position.x = position.x * -1.0f - size.x;
    }
    if (flags & FLAG_BOTTOM) {
        if (flags & FLAG_OUTSIDE_Y)
            position.y += room.y;
        else
            position.y = room.y - size.y - position.y;
    } else if (flags & FLAG_CENTER_Y) {
        position.y += Round((room.y - size.y) * 0.5f);
    } else if (flags & FLAG_OUTSIDE_Y) {
        position.y = position.y * -1.0f - size.y;
    }
}

// 00699ac0
void Control::ReprocessAnchoring()
{
    UpdatePosition();
    UpdateBounds();
    for (Control* child : children)
        child->ReprocessAnchoring();
}

// 0069baa0
void Control::UpdateBounds()
{
    const Rect old = bounds;
    bounds = {position.x, position.y, position.x + size.x, position.y + size.y};
    for (Control* child : children)
        Include(bounds, child->bounds, Vec2());
    if (!(bounds == old) && parent)
        parent->UpdateBounds();
}

// 00699ee0
void Control::SetSize(Vec2 value)
{
    size = value;
    UpdateExtent();
    ReprocessAnchoring();
    UpdateBounds();
}

// 00699a40
void Control::OnScreenSize()
{
    Vec2 wanted = size;
    if (flags & FLAG_FULL_WIDTH)
        wanted.x = (float)Manager::Get().GetWidth();
    if (flags & FLAG_FULL_HEIGHT)
        wanted.y = (float)Manager::Get().GetHeight();
    SetSize(wanted);
}

// 00699f50
void Control::SetOffset(Vec2 value)
{
    if (offset.x == value.x && offset.y == value.y)
        return;
    offset = Vec2(std::floor(value.x), std::floor(value.y));
    UpdateExtent();
    UpdatePosition();
    UpdateBounds();
}

// 00698450
void Box::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    ReadColor(node, "Color", &color);
    if (IsTrue(node, "HideBox"))
        flags |= BOX_HIDDEN;
    Control::Load(node, context);
}

// f_006c6780
WorldAnchor::~WorldAnchor()
{
    if (!Manager::Exists())
        return;
    std::vector<WorldAnchor*>& all = Manager::Get().worldAnchors;
    all.erase(std::remove(all.begin(), all.end(), this), all.end());
}

// 006c5d70
void WorldAnchor::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    if (IsTrue(node, "Scaling"))
        flags |= WORLD_ANCHOR_SCALES;
    ReadNumber(node, "DepthAdjust", &depth);
    Control::Load(node, context);
}

// f_006c67d0
void WorldAnchor::Layout()
{
    std::vector<WorldAnchor*>& all = Manager::Get().worldAnchors;
    if (std::find(all.begin(), all.end(), this) == all.end())
        all.push_back(this);
    Follow();
    flags &= ~(FLAG_CENTER_X | FLAG_RIGHT | FLAG_OUTSIDE_X | FLAG_CENTER_Y | FLAG_BOTTOM | FLAG_OUTSIDE_Y);
    Control::Layout();
    for (const Control* child : children) {
        reach.left = std::min(reach.left, child->position.x);
        reach.right = std::max(reach.right, child->size.x + child->position.x);
        reach.top = std::min(reach.top, child->position.y);
        reach.bottom = std::max(reach.bottom, child->size.y + child->position.y);
    }
}

// f_006c5c50
void WorldAnchor::SetWorldPosition(const Vec3& value)
{
    worldPosition = value;
    Follow();
}

struct WorldPoint {
    float x, y, z, w;
};

static WorldPoint operator*(const WorldPoint& p, const float (&m)[4][4])
{
    return {
        p.x * m[0][0] + p.y * m[1][0] + p.z * m[2][0] + p.w * m[3][0],
        p.x * m[0][1] + p.y * m[1][1] + p.z * m[2][1] + p.w * m[3][1],
        p.x * m[0][2] + p.y * m[1][2] + p.z * m[2][2] + p.w * m[3][2],
        p.x * m[0][3] + p.y * m[1][3] + p.z * m[2][3] + p.w * m[3][3],
    };
}

// 005d6fc0, 0044ce60
static Vec2 PlaceOnFlatMap(const WorldCamera& camera, const Vec3& middle, const Vec3& point)
{
    const float x = (camera.flatOffset.x - point.x) / -camera.flatScale.x, y = (camera.flatOffset.y - point.y) / -camera.flatScale.y;
    return Vec2((x - middle.x) * camera.zoom + (float)(unsigned int)camera.flatWidth * 0.5f,
        (y - middle.y) * camera.zoom + (float)(unsigned int)camera.flatHeight * 0.5f);
}


// 006c5730. Without a camera the original crashes; here nothing moves.
void WorldAnchor::Follow()
{
    const Manager& manager = Manager::Get();
    const WorldCamera& camera = manager.GetWorldCamera();
    if (camera.mode == WorldCamera::NONE)
        return;
    const float width = (float)manager.GetWidth(), height = (float)manager.GetHeight();
    const bool scales = flags & WORLD_ANCHOR_SCALES;
    // f_006c55c0. Unlike SetOffset, it leaves the bounds.
    const auto moveTo = [&](const Vec2& to) {
        const Vec2 wanted(RoundAway(to.x), RoundAway(to.y));
        if (offset.x == wanted.x && offset.y == wanted.y)
            return;
        offset = Vec2(std::floor(wanted.x), std::floor(wanted.y));
        UpdateExtent();
        UpdatePosition();
    };
    Vec2 at;
    bool shown = false;
    for (const WorldCamera::Copy& copy : camera.copies) {
        float newDistance = distance;
        if (camera.mode == WorldCamera::FLAT) {
            at = PlaceOnFlatMap(camera, copy.offset, worldPosition);
        } else {
            const WorldPoint seen = WorldPoint{worldPosition.x, worldPosition.y, worldPosition.z, 1} * copy.view * camera.projection;
            newDistance = seen.w;
            // Microsoft's library differs from this in the last bit.
            const float inverse = 1 / seen.w;
            at = Vec2((seen.x * inverse + 1) * 0.5f * width, (1 - seen.y * inverse) * 0.5f * height);
        }
        if (reach.left + at.x > width || reach.right + at.x < 0 || reach.top + at.y > height || reach.bottom + at.y < 0)
            continue;
        flags &= ~FLAG_ONLY_UNDER_MOUSE;
        shown = true;
        if (!scales) {
            moveTo(at);
            distance = newDistance;
        } else if (camera.mode == WorldCamera::FLAT) {
            place.x = at.x;
            place.y = at.y;
            place.z = 0;
        } else {
            place.x = worldPosition.x + copy.offset.x;
            place.y = worldPosition.y + copy.offset.y;
            place.z = worldPosition.z + copy.offset.z;
        }
    }
    if (shown)
        return;
    flags |= FLAG_ONLY_UNDER_MOUSE;
    if (!scales)
        moveTo(at);
}

// f_006aadb0
void Line::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    ReadColor(node, "Color", &color);
    ReadPoint(node, "Start", &start);
    ReadPoint(node, "End", &end);
    ReadNumber(node, "Width", &width);
    SetSize(Vec2(end.x - start.x, end.y - start.y));
    Control::Load(node, context);
}

// 006ab750
void Line::Layout()
{
    UpdateCorners();
    Control::Layout();
}

// 006ab580
void Line::SetStart(Vec2 value)
{
    start = value;
    SetSize(Vec2(end.x - start.x, end.y - start.y));
    UpdateCorners();
}

// 006ab600
void Line::SetEnd(Vec2 value)
{
    end = value;
    SetSize(Vec2(end.x - start.x, end.y - start.y));
    UpdateCorners();
}

// f_006aa8c0
void Line::SetWidth(float value)
{
    width = value;
    UpdateCorners();
}

// 006aaf10. A quad that goes past both ends by the width, and as far to each side.
void Line::UpdateCorners()
{
    const float x = end.x - start.x, y = end.y - start.y;
    size = Vec2(std::fabs(x), std::fabs(y));
    const float scale = 1.0f / (float)std::sqrt((double)(y * y) + (double)(x * x));
    const float alongX = x * scale, alongY = y * scale;
    // Across the line: the cross product with the z axis
    const float z = alongX * 0.0f - alongY * 0.0f;
    const float acrossScale = 1.0f / (float)std::sqrt((double)z * z + (double)alongY * alongY + (double)alongX * alongX);
    const float acrossX = acrossScale * alongY, acrossY = acrossScale * -alongX;
    const auto set = [&](LineVertex& corner, const Vec2& from, float moreX, float moreY, float u, float v) {
        corner.place.x = moreX * width + from.x;
        corner.place.y = moreY * width + from.y;
        corner.texture = Vec2(u, v);
    };
    set(corners[0], end, alongX - acrossX, alongY - acrossY, 1, 1);
    set(corners[1], start, -acrossX - alongX, -acrossY - alongY, 0, 1);
    set(corners[2], end, alongX + acrossX, alongY + acrossY, 1, 0);
    set(corners[3], start, acrossX - alongX, acrossY - alongY, 0, 0);
}

// f_006a92f0
void Image::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    ReadTexture(node, "Texture", &picture.texture);
    ReadPoint(node, "TextureOffset", &picture.start);
    ReadMask(node, &picture);
    std::string text;
    if (node.GetAttribute(&text, "StretchMode")) {
        static const char* const modes[] = {"None", "Uniform", "Fill", "UniformToFill"};
        for (int i = 0; i < 4; ++i) {
            if (SameText(text, modes[i]))
                stretch = (Stretch)(i + 1);
        }
    }
    if (node.GetAttribute(&text, "Sampler") && StartsWith(text, 'L'))
        flags |= IMAGE_SHARP;
    if (picture.texture)
        textureSize = Vec2((float)picture.texture->width, (float)picture.texture->height);
    Control::Load(node, context);
}

// 006a9280
void Image::Layout()
{
    Control::Layout();
    if (flags & IMAGE_SHARP)
        picture.sampler = 5;
    if (stretch == STRETCH_NOT_SET)
        picture.size = picture.textureSize = size;
    else
        Resize(size);
    picture.Update();
}

// 006a8e90
void Image::SetSize(Vec2 value)
{
    picture.size = value;
    Control::SetSize(value);
}

// 006a8c40
bool Image::SetTexture(const char* file)
{
    const Texture* const texture = Manager::Get().LoadTexture(file);
    if (!texture)
        return false;
    picture.SetTexture(texture);
    return true;
}

// 006a8ef0
bool Image::SetTextureAndResize(const char* file)
{
    if (!SetTexture(file))
        return false;
    SetSize(Vec2((float)picture.texture->width, (float)picture.texture->height));
    picture.textureSize = size;
    picture.Update();
    return true;
}

// f_006a8f90
void Image::Resize(Vec2 value)
{
    SetSize(value);
    switch (stretch) {
    case STRETCH_NONE:
        picture.textureSize = Vec2(size.x > textureSize.x ? textureSize.x : size.x, size.y > textureSize.y ? textureSize.y : size.y);
        picture.size = picture.textureSize;
        break;
    case STRETCH_UNIFORM: {
        const float height = size.x / textureSize.x * textureSize.y;
        picture.size = size.y >= height ? Vec2(size.x, height) : Vec2(size.y / textureSize.y * textureSize.x, size.y);
        picture.textureSize = textureSize;
        break;
    }
    case STRETCH_FILL:
        picture.size = size;
        picture.textureSize = textureSize;
        break;
    case STRETCH_UNIFORM_TO_FILL: {
        const float height = size.x * textureSize.y / textureSize.x;
        picture.textureSize = height >= size.y ? Vec2(textureSize.x, size.y / height * textureSize.y)
                                               : Vec2(size.x / (size.y * textureSize.x / textureSize.y) * textureSize.x, textureSize.y);
        picture.size = size;
        break;
    }
    default:
        break;
    }
}

// 006bea20
void Label::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    LoadText(node, context);
    Control::Load(node, context);
}

// 006be650
void Label::LoadText(const Node& node, Context* owner)
{
    flags |= LABEL_LOADED;
    context = owner;
    std::string value;
    node.GetAttribute(&font, "Font");
    if (node.GetAttribute(&value, "ColorSet")) {
        flags |= LABEL_OWN_COLORS;
        owner->FindColorSet(value.c_str(), &colors);
    }
    static const struct {
        const char* name;
        int color;
    } names[] = {{"Color", 0}, {"Color0", 0}, {"Color1", 1}, {"Color2", 2}};
    for (const auto& n : names) {
        if (ReadColor(node, n.name, &colors.colors[n.color]))
            flags |= LABEL_OWN_COLORS;
    }
    // Only a font has styles.
    if (node.GetAttribute(&value, "FontStyle") && !font.empty())
        fontStyle = value;
    if (node.GetAttribute(&value, "WrapWidth")) {
        wrapWidth = (short)ToInt(value);
        truncateWidth = -1;
    }
    if (node.GetAttribute(&value, "TruncateWidth")) {
        truncateWidth = (short)ToInt(value);
        wrapWidth = -1;
    }
    if (IsTrue(node, "ForceIME"))
        flags |= LABEL_ALWAYS_IME;
    if (IsTrue(node, "ForceNonIME"))
        flags |= LABEL_NEVER_IME;
    if (IsTrue(node, "ReduceOnTruncate"))
        flags |= LABEL_REDUCE;
    if (node.GetAttribute(&value, "LeadingOffset"))
        leadingOffset = (short)ToInt(value);
    if (node.GetAttribute(&value, "String"))
        text = value.empty() ? value : std::string(Localization::Lookup(value.c_str()).toUTF8());
}

// f_006be5d0, without measuring the text
void Label::SetText(const char* value)
{
    text = value ? value : "";
}

// f_006be4c0
void Label::SetColorByName(const char* value)
{
    if (!context)
        return;
    flags |= LABEL_OWN_COLORS;
    context->FindColorSet(value ? value : "", &colors);
}

// 006bf1a0, without measuring the text (006bb640, 006bdb20)
void Label::Layout()
{
    if (font.empty())
        font = context && !context->font.empty() ? context->font : "TwCenMT14";
    if (fontStyle.empty() && context)
        fontStyle = context->fontStyle;
    if (!(flags & LABEL_OWN_COLORS) && context)
        colors = context->colors;
    Control::Layout();
}

static const Vec2 s_directions[] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}}; // 00b23c94

static void ReadGrowth(const Node& node, const char* name, Stack::Growth* growth)
{
    std::string text;
    if (!node.GetAttribute(&text, name))
        return;
    if (StartsWith(text, 'B') || StartsWith(text, 'D'))
        *growth = Stack::GROW_DOWN;
    else if (StartsWith(text, 'T') || StartsWith(text, 'U'))
        *growth = Stack::GROW_UP;
    else if (StartsWith(text, 'L'))
        *growth = Stack::GROW_LEFT;
    else if (StartsWith(text, 'R'))
        *growth = Stack::GROW_RIGHT;
}

static bool IsVertical(Stack::Growth growth) { return growth == Stack::GROW_DOWN || growth == Stack::GROW_UP; }

// 006b6bb0
void Stack::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    ReadGrowth(node, "StackGrowth", &growth);
    std::string text;
    if (node.GetAttribute(&text, "WrapWidth"))
        wrapWidth = (short)ToInt(text);
    ReadGrowth(node, "WrapGrowth", &wrapGrowth);
    ReadNumber(node, "Padding", IsVertical(growth) ? &padding.y : &padding.x);
    if (node.GetAttribute(&text, "WrapPadding") && wrapGrowth != growth)
        (IsVertical(wrapGrowth) ? padding.y : padding.x) = ToFloat(text);
    Control::Load(node, context);
}

// 006b67c0: the stack decides where they go in its direction.
void Stack::AddChild(Control* child)
{
    if (child) {
        if (IsVertical(growth)) {
            if (!(child->flags & FLAG_OUTSIDE_Y))
                child->flags &= ~(FLAG_CENTER_Y | FLAG_BOTTOM);
        } else if (!(child->flags & FLAG_OUTSIDE_X)) {
            child->flags &= ~(FLAG_CENTER_X | FLAG_RIGHT);
        }
    }
    Control::AddChild(child);
}

void Stack::UpdateStart()
{
    const Vec2 along = s_directions[growth], across = s_directions[wrapGrowth];
    start = position;
    const float length = Dot(size, along), width = Dot(size, across);
    if (length < 0)
        start = start + along * length;
    if (wrapWidth > 0 && width < 0)
        start = start + across * width;
}

// 006b8680
void Stack::Layout()
{
    Control::Layout();
    if (!children.empty()) {
        CalculateSize();
        ReprocessAnchoring();
    }
    UpdateStart();
}

// 006b6ea0
void Stack::UpdatePosition()
{
    Control::UpdatePosition();
    UpdateStart();
}

// 006b87c0
void Stack::UpdateBounds()
{
    CalculateSize();
    Control::UpdateBounds();
}

// 006b6fd0. The original keeps the line in static variables, so all stacks share it.
Vec2 Stack::PlaceChild(const Control& child, Vec2& next) const
{
    static Vec2 s_line, s_nextLine;
    if (next.x == 0 && next.y == 0)
        s_line = s_nextLine = Vec2();
    Vec2 place;
    if ((child.flags & (FLAG_HIDDEN | FLAG_OUTSIDE_X | FLAG_OUTSIDE_Y)) || child.size.x == 0 || child.size.y == 0)
        return place;
    const Vec2 along = s_directions[growth], across = s_directions[wrapGrowth];
    const Vec2 room(padding.x + child.size.x + child.position.x, padding.y + child.size.y + child.position.y);
    const float length = room.y * along.y + room.x * along.x;
    const Vec2 step = along * std::fabs(length);
    place = next;
    if (wrapWidth > 0) {
        if ((float)wrapWidth < std::fabs((next.y + step.y) * along.y + (next.x + step.x) * along.x))
            place = next = s_line = s_nextLine;
        const float width = room.y * across.y + room.x * across.x;
        if (width < 0) {
            const float at = along.y * next.y + next.x * along.x;
            next = Vec2(along.x * at + s_line.x + -width * across.x, along.y * at + s_line.y + across.y * -width);
            place = next;
        }
    }
    next = Vec2(step.x + next.x, step.y + next.y);
    if (length < 0)
        place = next;
    if (wrapWidth > 0) {
        const float end = (padding.y + place.y + child.extent.y) * across.y + (padding.x + place.x + child.extent.x) * across.x;
        const float begin = across.y * place.y + place.x * across.x;
        const float line = across.y * s_nextLine.y + across.x * s_nextLine.x;
        float furthest = begin <= end ? end : begin;
        if (furthest <= line)
            furthest = line;
        s_nextLine = across * furthest;
    }
    return place;
}

// 006b75c0
void Stack::CalculateSize()
{
    const Rect old = bounds;
    Rect area;
    size = Vec2();
    bounds.left = bounds.right = std::fabs(position.x);
    bounds.top = bounds.bottom = std::fabs(position.y);
    Vec2 next;
    for (const Control* child : children) {
        const Vec2 place = PlaceChild(*child, next);
        if ((child->flags & FLAG_HIDDEN) || child->size.x == 0 || child->size.y == 0)
            continue;
        if (!(child->flags & (FLAG_OUTSIDE_X | FLAG_OUTSIDE_Y)))
            Include(area, {0, 0, child->extent.x, child->extent.y}, place);
        Include(bounds, child->bounds, place);
    }
    size = Vec2(std::fabs(area.right - area.left), std::fabs(area.bottom - area.top));
    UpdateExtent();
    bounds = {0, 0, std::fabs(bounds.right - bounds.left), std::fabs(bounds.bottom - bounds.top)};
    if (!(bounds == old) && parent)
        parent->UpdateBounds();
}

// 006a7dd0
void Grid::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    LoadParts(node);
    Control::Load(node, context);
}

// 006a59c0
void Grid::LoadParts(const Node& node)
{
    ReadPoint(node, "TextureOffset", &textureOffset);
    static const char* const names[PARTS] = {"C", "UC", "LC", "L", "R", "UL", "UR", "LL", "LR"};
    for (int i = 0; i < PARTS; ++i) {
        ReadPoint(node, (std::string(names[i]) + "Size").c_str(), &partSize[i]);
        ReadPoint(node, (std::string(names[i]) + "TexStart").c_str(), &partStart[i]);
    }
    ReadPoint(node, "HKerning", &kerningX);
    ReadPoint(node, "VKerning", &kerningY);
    ReadTexture(node, "Texture", &texture);
    ReadPoint(node, "StateOffsetIncrement", &stateOffset);
    if (IsTrue(node, "NoStateChange"))
        flags |= GRID_ONE_STATE;
    if (IsTrue(node, "AutoSize"))
        flags |= GRID_AUTO_SIZE;
    ReadPoint(node, "Padding", &padding);
}

// f_006a76d0. The texture's offset is added each time, as in the original.
void Grid::Layout()
{
    Control::Layout();
    if (flags & GRID_AUTO_SIZE)
        SizeToChildren();
    for (int i = 0; i < PARTS; ++i) {
        partStart[i] = textureOffset + partStart[i];
        partEnd[i] = partStart[i] + partSize[i];
    }
    UpdateParts();
    if (flags & GRID_ONE_STATE)
        stateStart = textureOffset;
    UpdateTexture();
}

// 006a8180
void Grid::UpdateGrid()
{
    SizeToChildren();
    UpdateParts();
}

Vec2 Control::GetChildrenSize() const
{
    Vec2 most;
    for (const Control* child : children) {
        if (!(child->flags & (FLAG_OUTSIDE_X | FLAG_OUTSIDE_Y)))
            most = Vec2(std::max(most.x, child->extent.x), std::max(most.y, child->extent.y));
    }
    return most;
}

// f_006a5ff0
void Grid::SizeToChildren()
{
    size = GetChildrenSize() + padding * 2.0f;
    UpdateExtent();
    ReprocessAnchoring();
    UpdateBounds();
}

// 006a8890
void Grid::SetSize(Vec2 value)
{
    Control::SetSize(value);
    UpdateParts();
}

// 006a7f20: the corners keep their size, and the rest fills what is left.
void Grid::UpdateParts()
{
    if (!(flags & FLAG_LAID_OUT))
        return;
    Vec2* const s = partSize;
    const float left = kerningX.x, right = kerningX.y, top = kerningY.x, bottom = kerningY.y;
    s[UPPER_CENTER].x = size.x - s[UPPER_RIGHT].x + left - s[UPPER_LEFT].x + right;
    s[LEFT].y = size.y - s[UPPER_LEFT].y + top - s[LOWER_LEFT].y + bottom;
    // The compiled original adds the last two in this order.
    s[CENTER] = Vec2(size.x - s[LEFT].x - s[RIGHT].x + right + left, size.y - s[UPPER_CENTER].y - s[LOWER_CENTER].y + bottom + top);
    s[RIGHT].y = size.y - s[UPPER_RIGHT].y + top - s[LOWER_RIGHT].y + bottom;
    s[LOWER_CENTER].x = size.x - s[LOWER_RIGHT].x + left - s[LOWER_LEFT].x + right;
    Vec2* const p = partPosition;
    p[UPPER_LEFT] = Vec2(0, 0);
    p[UPPER_CENTER] = Vec2(s[UPPER_LEFT].x - left, 0);
    p[UPPER_RIGHT] = Vec2(size.x - s[UPPER_RIGHT].x, 0);
    p[LEFT] = Vec2(0, s[UPPER_LEFT].y - top);
    p[CENTER] = Vec2(s[LEFT].x - left, s[UPPER_CENTER].y - top);
    p[RIGHT] = Vec2(size.x - s[RIGHT].x, s[UPPER_RIGHT].y - top);
    p[LOWER_LEFT] = Vec2(0, size.y - s[LOWER_LEFT].y);
    p[LOWER_CENTER] = Vec2(s[LOWER_LEFT].x - left, size.y - s[LOWER_CENTER].y);
    p[LOWER_RIGHT] = Vec2(size.x - s[LOWER_RIGHT].x, size.y - s[LOWER_RIGHT].y);
    UpdateTexture();
}

// f_006a60c0
void Grid::UpdateTexture()
{
    if (!texture)
        return;
    const float x = 1 / (float)(unsigned int)texture->width, y = 1 / (float)(unsigned int)texture->height;
    for (int i = 0; i < PARTS; ++i) {
        startPart[i] = Vec2((partStart[i].x + stateStart.x) * x, (partStart[i].y + stateStart.y) * y);
        sizePart[i] = Vec2((partEnd[i].x - partStart[i].x) * x, (partEnd[i].y - partStart[i].y) * y);
    }
}

// 006a7e40
void Grid::SetTextureOffset(Vec2 value)
{
    textureOffset = value;
    if (flags & GRID_ONE_STATE)
        stateStart = value;
    UpdateTexture();
}

// 006a7e90
void Grid::SetState(unsigned int state)
{
    if (flags & GRID_ONE_STATE)
        return;
    stateStart = stateOffset * (float)state + textureOffset;
    UpdateTexture();
}

// 00694010
void ButtonBase::LoadButton(const Node& node, Context* context)
{
    ReadNumber(node, "Void1", &void1);
    ReadNumber(node, "Void2", &void2);
    if (IsTrue(node, "NoDefaultSound"))
        flags |= BUTTON_NO_SOUND;
    Control::Load(node, context);
}

// 00693ee0. The original also has the mouse looked at again.
void ButtonBase::SetDisabled(bool disabled)
{
    if (disabled == ((flags & FLAG_DISABLED) != 0))
        return;
    SetState(disabled ? 3 : 0);
    Control::SetDisabled(disabled);
}

// 00693c40
void ButtonBase::Layout()
{
    Control::Layout();
    SetState(state);
}

// 00692330
void Button::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    std::string text;
    if (node.GetAttribute(&text, "String")) {
        flags |= BUTTON_HAS_TEXT;
        if (!label)
            label.reset(new Label);
        label->LoadText(node, context);
        if (node.GetAttribute(&text, "TextAnchor")) {
            flags |= BUTTON_TEXT_ANCHOR;
            label->flags |= ReadAnchor(text);
        }
        Vec2 at;
        if (ReadPoint(node, "TextOffset", &at))
            label->SetOffset(at);
    }
    ReadTexture(node, "Texture", &picture.texture);
    ReadPoint(node, "TextureOffset", &textureOffset);
    ReadColor(node, "Color", &picture.color);
    if (ReadPoint(node, "StateOffsetIncrement", &stateOffset))
        flags |= BUTTON_OWN_STEP;
    if (IsTrue(node, "NoStateChange"))
        flags |= BUTTON_ONE_STATE;
    LoadButton(node, context);
}

// 00691ae0
void Button::Layout()
{
    if (!picture.texture)
        flags |= BUTTON_NO_TEXTURE;
    if (!(flags & BUTTON_OWN_STEP))
        stateOffset.y = size.y;
    picture.size = picture.textureSize = size;
    picture.start = textureOffset;
    picture.Update();
    if (label) {
        label->parent = this;
        label->context = context;
        if (!(flags & BUTTON_TEXT_ANCHOR))
            label->flags |= FLAG_CENTER_X | FLAG_CENTER_Y;
        label->Layout();
    }
    ButtonBase::Layout();
}

// 00691da0
void Button::SetSize(Vec2 value)
{
    picture.size = value;
    Control::SetSize(value);
}

// 006929d0
void Button::SetState(unsigned int value)
{
    ButtonBase::SetState(value);
    if (!(flags & BUTTON_ONE_STATE)) {
        picture.start = stateOffset * (float)value + textureOffset;
        picture.Update();
    }
}

// 006922c0, 006a3c70. A button without a text gets one.
void ButtonBase::SetText(const char* value)
{
    flags |= BUTTON_HAS_TEXT;
    if (!label) {
        label.reset(new Label);
        label->parent = this;
        label->context = context;
        if (GetType() == TYPE_GRID_BUTTON || !(flags & BUTTON_TEXT_ANCHOR))
            label->flags |= FLAG_CENTER_X | FLAG_CENTER_Y;
        label->Layout();
    }
    label->SetText(value);
}

// 00691c00
bool Button::SetTexture(const char* file)
{
    const Texture* const texture = Manager::Get().LoadTexture(file);
    if (!texture)
        return false;
    flags &= ~BUTTON_NO_TEXTURE;
    picture.SetTexture(texture);
    SetState(state);
    return true;
}

// 00691e80
void Button::SetTextureOffset(Vec2 value)
{
    textureOffset = value;
    if (flags & BUTTON_ONE_STATE) {
        picture.start = value;
        picture.Update();
    }
}

// 006a3cd0
void GridButton::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    std::string text;
    if (node.GetAttribute(&text, "String")) {
        flags |= BUTTON_HAS_TEXT;
        if (!label)
            label.reset(new Label);
        label->LoadText(node, context);
        Vec2 at;
        if (ReadPoint(node, "TextOffset", &at))
            label->SetOffset(at);
    }
    Node data;
    if (node.FirstChild(&data, "GridData", 8)) {
        grid.Load(data, context);
        grid.parent = this;
    }
    Color color;
    if (ReadColor(node, "Color", &color))
        grid.SetColor(color);
    LoadButton(node, context);
}

// 006a3960
void GridButton::Layout()
{
    grid.SetSize(size);
    grid.Layout();
    if (label) {
        label->parent = this;
        label->context = context;
        label->flags |= FLAG_CENTER_X | FLAG_CENTER_Y;
        label->Layout();
    }
    ButtonBase::Layout();
}

// 006a3840
void GridButton::SetSize(Vec2 value)
{
    size = value;
    grid.SetSize(value);
}

// f_006a4270
void GridButton::SizeToChildren()
{
    size = GetChildrenSize() + grid.padding * 2.0f;
    UpdateExtent();
    ReprocessAnchoring();
    UpdateBounds();
    grid.Control::SetSize(size);
}

// 006a36e0
void GridButton::SetState(unsigned int value)
{
    ButtonBase::SetState(value);
    grid.SetState(value);
}

static void ReadDirection(const Node& node, int* direction)
{
    std::string text;
    if (!node.GetAttribute(&text, "Direction"))
        return;
    if (StartsWith(text, 'U'))
        *direction = Bar::TO_TOP;
    else if (StartsWith(text, 'D'))
        *direction = Bar::TO_BOTTOM;
    else if (StartsWith(text, 'L'))
        *direction = Bar::TO_LEFT;
}

// f_00690740
void Bar::SetPercent(float value)
{
    const float part = value < 0 ? 0 : value > 1 ? 1 : value;
    const Vec2 all = size;
    switch (direction) {
    case TO_TOP:
        background.size = Vec2(all.x, RoundAway((1.0f - part) * all.y));
        foreground.position.y = background.size.y;
        foreground.size = Vec2(all.x, all.y - background.size.y);
        break;
    case TO_BOTTOM:
        foreground.size = Vec2(all.x, RoundAway(all.y * part));
        background.position.y = foreground.size.y;
        background.size = Vec2(all.x, all.y - foreground.size.y);
        break;
    case TO_LEFT:
        background.size = Vec2(RoundAway((1.0f - part) * all.x), all.y);
        foreground.position.x = background.size.x;
        foreground.size = Vec2(all.x - background.size.x, all.y);
        break;
    case TO_RIGHT:
        foreground.size = Vec2(RoundAway(all.x * part), all.y);
        background.position.x = foreground.size.x;
        background.size = Vec2(all.x - foreground.size.x, all.y);
        break;
    }
}

// 00690ab0
void Bar::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    ReadColor(node, "FGColor", &foregroundColor);
    if (ReadColor(node, "BGColor", &backgroundColor))
        flags |= BAR_HAS_BACKGROUND;
    ReadDirection(node, &direction);
    Control::Load(node, context);
}

// f_00690680
void Bar::Layout()
{
    foreground.size = background.size = size;
    foreground.SetColor(foregroundColor);
    background.SetColor(backgroundColor);
    foreground.Layout();
    background.Layout();
    Control::Layout();
}

// 006ac690 in f_0068cb20
void Meter::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    if (!ReadTexture(node, "Texture", &texture))
        texture = Manager::Get().LoadTexture("Assets/UI/Art/Controls/MeterTest.dds");
    if (IsTrue(node, "HasShadow"))
        flags |= METER_HAS_SHADOW;
    ReadColor(node, "Color", &color);
    ReadNumber(node, "ShadowAlpha", &shadowAlpha);
    Control::Load(node, context);
}
// 006ac800, 006ac830
void Meter::SetPercent(float value) { percent = value < 0 ? 0 : value > 1 ? 1 : value; }
void Meter::SetShadowPercent(float value) { shadowPercent = value < 0 ? 0 : value > 1 ? 1 : value; }

// 006c24b0
void TextureBar::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    if (ReadColor(node, "ShadowColor", &shadowColor))
        flags |= TEXTURE_BAR_HAS_SHADOW;
    if (IsTrue(node, "HasShadow"))
        flags |= TEXTURE_BAR_HAS_SHADOW;
    const Texture* texture = nullptr;
    if (ReadTexture(node, "Texture", &texture) && texture) {
        picture.texture = shadow.texture = texture;
        picture.textureSize = shadow.textureSize = Vec2((float)texture->width, (float)texture->height);
    }
    ReadPoint(node, "TextureOffset", &textureOffset);
    ReadDirection(node, &direction);
    Control::Load(node, context);
}

// f_006c1b70
void TextureBar::Layout()
{
    picture.size = shadow.size = size;
    picture.start = shadow.start = textureOffset;
    picture.Update();
    shadow.Update();
    shadow.color = shadowColor;
    Control::Layout();
}

static void Fill(Picture& picture, Vec2& offset, int direction, float part, const Vec2& size, const Vec2& start)
{
    const bool vertical = direction == Bar::TO_TOP || direction == Bar::TO_BOTTOM;
    const float length = RoundAway((vertical ? size.y : size.x) * part);
    (vertical ? picture.size.y : picture.size.x) = length;
    (vertical ? picture.textureSize.y : picture.textureSize.x) = length;
    if (direction == Bar::TO_TOP) {
        picture.start.y = start.y - length;
        offset.y = size.y - length;
    } else if (direction == Bar::TO_LEFT) {
        picture.start.x = start.x - length;
        offset.x = size.x - length;
    }
    picture.Update();
}

// 006c1e80
void TextureBar::SetPercent(float value)
{
    percent = value < 0 ? 0 : value > 1 ? 1 : value;
    Fill(picture, pictureOffset, direction, percent, size, textureOffset);
}

// 006c2090
void TextureBar::SetShadowPercent(float value)
{
    shadowPercent = value < 0 ? 0 : value > 1 ? 1 : value;
    if (shadowPercent > 0) {
        flags |= TEXTURE_BAR_HAS_SHADOW;
        Fill(shadow, shadowOffset, direction, shadowPercent, size, textureOffset);
    } else {
        flags &= ~TEXTURE_BAR_HAS_SHADOW;
    }
}

// f_006b9610
void TextButton::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    LoadText(node, context);
    LoadButton(node, context);
}

// f_006b8e30. What the XML leaves out comes from the context, even if the control's style gave it. The original keeps
// a style's number, and the fonts don't all have the same order.
void TextButton::LoadText(const Node& node, Context* owner)
{
    static const char* const colorNames[] = {"NormalState", "MouseOver", "ButtonDown", "Disabled"};
    static const char* const styleNames[] = {"FontStyle", "MouseOverStyle", "ButtonDownStyle", "DisabledStyle"};
    std::string value;
    for (int i = 0; i < 4; ++i) {
        if (node.GetAttribute(&value, colorNames[i]))
            owner->FindColorSet(value.c_str(), &stateColors[i]);
        else
            stateColors[i] = i ? stateColors[0] : owner->colors;
    }
    text.colors = stateColors[0];
    text.flags |= LABEL_OWN_COLORS;
    text.LoadText(node, owner);
    if (!node.GetAttribute(&styleFont, "Font"))
        styleFont = owner->font.empty() ? "TwCenMT14" : owner->font;
    std::string style = owner->fontStyle;
    node.GetAttribute(&style, styleNames[0]);
    text.fontStyle = style;
    for (int i = 0; i < 4; ++i) {
        stateStyles[i] = style;
        if (i)
            node.GetAttribute(&stateStyles[i], styleNames[i]);
    }
}

// f_006b89f0
void TextButton::Layout()
{
    text.Layout();
    size = text.size;
    ButtonBase::Layout();
}

// f_006b8a20
void TextButton::SetState(unsigned int value)
{
    ButtonBase::SetState(value);
    text.colors = stateColors[value];
    text.flags |= LABEL_OWN_COLORS;
    text.fontStyle = stateStyles[value];
}

// f_00697190. The box reads the same element, so it has the button's children too.
void BoxButton::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    box.Load(node, context);
    box.SetOffset(Vec2());
    LoadButton(node, context);
}

// f_00697010
void BoxButton::Layout()
{
    box.Layout();
    ButtonBase::Layout();
}

// f_00696810
CheckBox::CheckBox()
{
    size = button.size = Vec2(32, 32);
}

// f_00695c80
void CheckBox::Load(const Node& node, Context* context)
{
    std::string value;
    LoadStyle(node, context);
    text.LoadText(node, context);
    text.flags |= node.GetAttribute(&value, "TextAnchor") ? ReadAnchor(value) : FLAG_CENTER_Y;
    text.flags |= node.GetAttribute(&value, "TextAnchorSide") ? ReadAnchorSide(value) : FLAG_OUTSIDE_X;
    Vec2 at;
    if (ReadPoint(node, "TextOffset", &at))
        text.SetOffset(at);
    ReadTexture(node, "ButtonTexture", &button.picture.texture);
    ReadTexture(node, "CheckTexture", &check.texture);
    if (IsTrue(node, "IsChecked"))
        flags |= CHECK_BOX_CHECKED;
    ReadPoint(node, "CheckTextureOffset", &check.start);
    ReadPoint(node, "CheckOffset", &checkOffset);
    ReadPoint(node, "CheckSize", &checkSize);
    ReadPoint(node, "ButtonSize", &button.size);
    LoadButton(node, context);
}

// f_00695690
void CheckBox::Layout()
{
    if (!button.picture.texture)
        button.picture.texture = Manager::Get().LoadTexture("Assets/UI/Art/Controls/CheckBox.dds");
    if (!check.texture)
        check.texture = Manager::Get().LoadTexture("Assets/UI/Art/Controls/CheckMark.dds");
    size = button.size;
    button.parent = this;
    button.Layout();
    text.parent = &button;
    text.Layout();
    check.size = check.textureSize = checkSize;
    check.Update();
    ButtonBase::Layout();
}

// f_00695800
void CheckBox::SetState(unsigned int value)
{
    button.SetState(value);
    text.SetState(value);
    ButtonBase::SetState(value);
}

// f_006b0cd0
void RadioButton::Layout()
{
    std::vector<RadioButton*>& all = Manager::Get().radioButtons;
    if (std::find(all.begin(), all.end(), this) == all.end())
        all.push_back(this);
    CheckBox::Layout();
}

// f_006b0c80
RadioButton::~RadioButton()
{
    if (!Manager::Exists())
        return;
    std::vector<RadioButton*>& all = Manager::Get().radioButtons;
    all.erase(std::remove(all.begin(), all.end(), this), all.end());
}

// 006b04a0. The original makes one number of the group's name and the context.
void RadioButton::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    std::string value;
    if (node.GetAttribute(&value, "RadioGroup")) {
        group = value.substr(0, 32);
        hasGroup = true;
    }
    CheckBox::Load(node, context);
}

// 006b5230
void Slider::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    ReadNumber(node, "WheelSteps", &wheelSteps);
    ReadNumber(node, "Gutter", &gutter);
    track.LoadParts(node);
    Node child;
    if (node.FirstChild(&child, "Shuttle", 7)) {
        shuttle.Load(child, context);
        shuttle.parent = this;
    }
    if (IsTrue(node, "Vertical")) {
        flags |= SLIDER_VERTICAL;
        track.flags |= SLIDER_VERTICAL;
        shuttle.flags |= SLIDER_VERTICAL;
    }
    LoadButton(node, context);
    std::string text;
    if (node.GetAttribute(&text, "Length"))
        (flags & SLIDER_VERTICAL ? size.y : size.x) = ToFloat(text);
    track.size = size;
    ReadNumber(node, "Value", &value);
}

void Slider::UpdateRange()
{
    const float room = flags & SLIDER_VERTICAL ? size.y - shuttle.size.y : size.x - shuttle.size.x;
    range = (short)(int)(room - (float)(gutter * 2));
}

// 006b4fe0
void Slider::Layout()
{
    track.flags &= ~(FLAG_CENTER_X | FLAG_RIGHT | FLAG_OUTSIDE_X | FLAG_CENTER_Y | FLAG_BOTTOM | FLAG_OUTSIDE_Y);
    track.Layout();
    if (flags & SLIDER_VERTICAL)
        shuttle.flags = (shuttle.flags & ~(FLAG_RIGHT | FLAG_OUTSIDE_X)) | FLAG_CENTER_X;
    else
        shuttle.flags = (shuttle.flags & ~(FLAG_BOTTOM | FLAG_OUTSIDE_Y)) | FLAG_CENTER_Y;
    shuttle.Layout();
    UpdateRange();
    SetValue(value);
    ButtonBase::Layout();
}

// 006b4c20
void Slider::SetSize(Vec2 wanted)
{
    if (flags & SLIDER_VERTICAL)
        size.y = wanted.y;
    else
        size.x = wanted.x;
    UpdateRange();
    track.size = size;
    track.UpdateParts();
    UpdateExtent();
    UpdatePosition();
    UpdateBounds();
}

// 006b4e10
void Slider::SetState(unsigned int wanted)
{
    ButtonBase::SetState(wanted);
    shuttle.SetState(wanted);
}

// 006b4b50
void Slider::SetValue(float wanted)
{
    value = 0 > wanted ? 0 : wanted > 1 ? 1 : wanted;
    const float place = (float)std::floor((double)range * value + gutter);
    shuttle.SetOffset(flags & SLIDER_VERTICAL ? Vec2(0, place) : Vec2(place, 0));
}

// 006b4d60
void Slider::SetShuttleRatio(float ratio)
{
    if (flags & SLIDER_VERTICAL)
        shuttle.size.y = size.y * ratio;
    else
        shuttle.size.x = size.x * ratio;
    shuttle.UpdateParts();
    UpdateRange();
    SetValue(value);
}

// 006b24f0
void ScrollPanel::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    std::string text;
    if (node.GetAttribute(&text, "AutoScrollBar") && (StartsWith(text, 'F') || StartsWith(text, '0')))
        flags |= PANEL_DISABLES_BAR;
    if (IsTrue(node, "HideScrollBar"))
        flags |= PANEL_BAR_HIDDEN;
    if (IsTrue(node, "Vertical"))
        flags |= PANEL_VERTICAL;
    if (IsTrue(node, "FullClip"))
        flags |= PANEL_FULL_CLIP;
    Node child;
    if (node.FirstChild(&child, "UpButton", 8)) {
        upButton.reset(new Button);
        upButton->Load(child, context);
        upButton->parent = this;
    }
    if (node.FirstChild(&child, "DownButton", 10)) {
        downButton.reset(new Button);
        downButton->Load(child, context);
        downButton->parent = this;
    }
    if (node.FirstChild(&child, "ScrollBar", 9)) {
        scrollBar.reset(new Slider);
        scrollBar->Load(child, context);
        scrollBar->parent = this;
    }
    Control::Load(node, context);
    innerSize = size;
}

// 006b48c0
void ScrollPanel::Layout()
{
    if (upButton) {
        upButton->Layout();
        upButton->handlers[ButtonBase::EVENT_LEFT_CLICK] = [this](int, int) { SetScrollValue(scrollValue - step); }; // f_006b3e40
    }
    if (downButton) {
        downButton->Layout();
        downButton->handlers[ButtonBase::EVENT_LEFT_CLICK] = [this](int, int) { SetScrollValue(scrollValue + step); }; // f_006b3e60
    }
    if (scrollBar) {
        scrollBar->Layout();
        scrollBar->valueHandler = [this](float value, int, int) { SetScrollValue(value); }; // f_006b3e80
    }
    Control::Layout();
    CalculateInternalSize();
    ReprocessAnchoring();
}

// 006b1e80
void ScrollPanel::UpdatePosition()
{
    Control::UpdatePosition();
    if (upButton)
        upButton->ReprocessAnchoring();
    if (downButton)
        downButton->ReprocessAnchoring();
    if (scrollBar)
        scrollBar->ReprocessAnchoring();
}

// 006b2280, 006b4ce0
void ScrollPanel::SetSize(Vec2 value)
{
    size = value;
    if (scrollBar) {
        const Vec2 up = upButton ? upButton->size : Vec2(), down = downButton ? downButton->size : Vec2();
        const float length = flags & PANEL_VERTICAL ? size.y - up.y - down.y : size.x - up.x - down.x;
        scrollBar->SetSize(scrollBar->flags & SLIDER_VERTICAL ? Vec2(scrollBar->size.x, length) : Vec2(length, scrollBar->size.y));
    }
    UpdateExtent();
    UpdatePosition();
    UpdateBounds();
}

// 006b1ee0
void ScrollPanel::RegisterNames(NameTable& owner)
{
    if (scrollBar)
        scrollBar->RegisterNames(owner);
    if (upButton)
        upButton->RegisterNames(owner);
    if (downButton)
        downButton->RegisterNames(owner);
    Control::RegisterNames(owner);
}

// As the original turns a number into a whole one from 0 up
static float ToWhole(double value)
{
    if (!(std::fabs(value) < 9223372036854775808.0))
        return 0;
    return (float)(unsigned int)(long long)value;
}

// 006b4380
void ScrollPanel::CalculateInternalSize()
{
    innerBounds = {0, 0, size.x, size.y};
    for (const Control* child : children) {
        if (child->flags & FLAG_HIDDEN)
            continue;
        if (child->flags & (FLAG_OUTSIDE_X | FLAG_OUTSIDE_Y)) {
            flags |= PANEL_HAS_FIXED;
            continue;
        }
        innerBounds.right = std::max(innerBounds.right, child->extent.x);
        innerBounds.bottom = std::max(innerBounds.bottom, child->extent.y);
    }
    const bool vertical = flags & PANEL_VERTICAL;
    const float start = vertical ? innerBounds.top : innerBounds.left, end = vertical ? innerBounds.bottom : innerBounds.right;
    const float shown = vertical ? size.y : size.x, length = end - start;
    scrollStart = start;
    scrollEnd = shown - end;
    innerSize = vertical ? Vec2(size.x, length) : Vec2(length, size.y);
    ratio = length == 0 ? shown : shown / length;
    step = 0.7f > ratio ? shown * 0.1f / length : 0.5f;
    if (scrollBar) {
        scrollBar->SetShuttleRatio(ratio);
        scrollBar->wheelSteps = ToWhole(1.0 / step);
    }
    const bool fits = ratio >= 1 || ratio == 0;
    if (flags & PANEL_DISABLES_BAR) {
        if (upButton)
            upButton->SetDisabled(fits);
        if (downButton)
            downButton->SetDisabled(fits);
        if (scrollBar)
            scrollBar->SetDisabled(fits);
    } else {
        flags = fits ? flags | PANEL_BAR_HIDDEN : flags & ~PANEL_BAR_HIDDEN;
    }
    SetScrollValue(scrollValue);
}

// f_006b39a0
void ScrollPanel::SetScrollValue(float wanted)
{
    if (wanted > 1)
        CallScript(downEndScript, 0, (Control*)this);
    else if (0 > wanted)
        CallScript(upEndScript, 0, (Control*)this);
    scrollValue = 0 > wanted ? 0 : wanted > 1 ? 1 : wanted;
    const float place = (float)std::floor(((double)scrollEnd - scrollStart) * scrollValue + scrollStart);
    (flags & PANEL_VERTICAL ? scroll.y : scroll.x) = place;
    if (scrollBar)
        scrollBar->SetValue(wanted);
}

PullDown::~PullDown()
{
    // These are the pull-down's own, not on the heap.
    const auto remove = [](Control& parent, const Control* child) {
        parent.children.erase(std::remove(parent.children.begin(), parent.children.end(), child), parent.children.end());
    };
    remove(grid, &panel);
    remove(panel, &stack);
}

// f_006af960. With a style it runs twice, so the list is in the grid twice, as in the original.
void PullDown::Load(const Node& node, Context* context)
{
    Manager& manager = Manager::Get();
    LoadStyle(node, context);
    ReadNumber(node, "ScrollThreshold", &scrollThreshold);
    std::string text;
    if ((node.GetAttribute(&text, "AutoSizePopUp") || node.GetAttribute(&text, "AutoSizePopup")) && IsTrueText(text))
        flags |= PULL_DOWN_AUTO_SIZE;
    if (IsTrue(node, "SpaceForScroll"))
        flags |= PULL_DOWN_SCROLL_SPACE;
    Node child;
    if (node.FirstChild(&child, "ButtonData", 10) && child.FirstChild(&child, nullptr, 0)) {
        // The original shows a message box, and crashes if there is no control at all.
        Control* const control = manager.MakeControl(child, context);
        const ControlType type = control ? control->GetType() : TYPE_BASE;
        if (type != TYPE_BUTTON && type != TYPE_GRID_BUTTON && type != TYPE_TEXT_BUTTON && type != TYPE_BOX_BUTTON)
            manager.Log("The button of a pull-down isn't a button");
        button.reset(control);
        if (control)
            control->parent = this;
    }
    if (node.FirstChild(&child, "GridData", 8)) {
        grid.Load(child, context);
        grid.flags &= ~FLAG_LOADED;
    }
    grid.parent = this;
    if (node.FirstChild(&child, "ScrollPanelData", 15)) {
        panel.Load(child, context);
        panel.flags &= ~FLAG_LOADED;
    }
    grid.AddChild(&panel);
    if (node.FirstChild(&child, "StackData", 9)) {
        stack.Load(child, context);
        stack.flags &= ~FLAG_LOADED;
    }
    panel.AddChild(&stack);
    if (node.FirstChild(&child, "InstanceData", 12)) {
        do {
            Node first;
            if (child.GetAttribute(&text, "Name") && child.FirstChild(&first, nullptr, 0))
                templates[text] = first;
        } while (child.NextSibling(&child, "InstanceData", 12));
    }
    Control::Load(node, context);
}

// f_006aed70
void PullDown::Layout()
{
    scrollSpace = 0;
    panel.flags = (panel.flags & ~(FLAG_RIGHT | FLAG_BOTTOM)) | FLAG_CENTER_X | FLAG_CENTER_Y;
    if (flags & PULL_DOWN_SCROLL_SPACE) {
        // The original takes the up button's width, not the bar's.
        if (const Button* const up = panel.upButton.get())
            scrollSpace = std::fabs(up->offset.x) + up->size.x;
        panel.SetOffset(Vec2((float)(std::floor(scrollSpace * 0.5f) * -1.0), 0));
    }
    entryWidth = size.x - grid.padding.x * 2.0f - scrollSpace;
    if (button) {
        button->size = size;
        button->Layout();
        if (ButtonBase* const base = dynamic_cast<ButtonBase*>(button.get()))
            base->handlers[ButtonBase::EVENT_LEFT_CLICK] = base->handlers[ButtonBase::EVENT_RIGHT_CLICK] = [this](int, int) { Toggle(); }; // f_006adb20
    }
    panel.size.x = entryWidth;
    grid.size = size;
    grid.Layout();
    Control::Layout();
}

// f_006adb60
void PullDown::CalculateInternals()
{
    const bool autoSize = flags & PULL_DOWN_AUTO_SIZE;
    stack.CalculateSize();
    panel.SetSize(Vec2(autoSize ? entryWidth : stack.size.x, std::min(stack.size.y, (float)scrollThreshold)));
    panel.CalculateInternalSize();
    grid.UpdateGrid();
    grid.SetSize(Vec2(autoSize ? size.x : scrollSpace + grid.size.x - grid.padding.x * 2.0f, grid.size.y));
    grid.ReprocessAnchoring();
}

// f_006afd30, 00674f90
Control* PullDown::BuildEntry(const char* name, NameTable& table)
{
    Manager& manager = Manager::Get();
    const auto found = templates.find(name);
    if (found == templates.end())
        return nullptr;
    Control* const entry = manager.MakeControl(found->second, context);
    if (entry) {
        stack.AddChild(entry);
        entry->RegisterNames(table);
        entry->Layout();
    }
    ButtonBase* const chosen = dynamic_cast<ButtonBase*>(table.LookUpControl("Button"));
    if (!chosen) {
        // The original shows a message box.
        manager.Log(std::string("\"Button\" control not defined in instance ") + name);
        return entry;
    }
    chosen->handlers[ButtonBase::EVENT_LEFT_CLICK] = [this](int void1, int void2) { Choose(void1, void2); };
    if (flags & PULL_DOWN_AUTO_SIZE)
        chosen->SetSize(Vec2(entryWidth, chosen->size.y));
    return entry;
}

// f_006ad840
void PullDown::RegisterNames(NameTable& owner)
{
    if (button)
        button->RegisterNames(owner);
    grid.RegisterNames(owner);
    panel.RegisterNames(owner);
    stack.RegisterNames(owner);
    Control::RegisterNames(owner);
}

// f_006ad8b0
void PullDown::SetDisabled(bool disabled)
{
    if (button)
        button->SetDisabled(disabled);
    Control::SetDisabled(disabled);
}

// 006a12b0
void EditBox::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    text.LoadText(node, context);
    static const struct {
        const char* name;
        unsigned int flag;
    } switches[] = {
        {"NumberInput", EDIT_NUMBERS}, {"EditMode", EDIT_ALWAYS}, {"KeepFocus", EDIT_KEEPS_FOCUS}, {"CallOnChar", EDIT_CALLS_ON_CHAR},
        {"Obscure", EDIT_OBSCURED},
    };
    for (const auto& s : switches) {
        if (IsTrue(node, s.name))
            flags |= s.flag;
    }
    if (!ReadColor(node, "CursorColor", &cursor.color))
        cursor.color = Color(1, 1, 0.75f, 1);
    if (!ReadColor(node, "HighlightColor", &highlight.color))
        highlight.color = Color(0.35f, 0.35f, 0.35f, 1);
    unsigned int length = (unsigned int)maxLength;
    const bool found = ReadNumber(node, "MaxLength", &length);
    maxLength = (int)length;
    if (found && length > 0) {
        // Up to four bytes for each character
        const unsigned int bytes = length * 4 + 1;
        maxBytes = (int)bytes;
        if (bytes >= 512) {
            maxBytes = 513;
            maxLength = -1;
        }
    }
    ReadNumber(node, "FocusStop", &focusStop);
    Control::Load(node, context);
}

// f_006a0790
void EditBox::Layout()
{
    Control::Layout();
    text.parent = this;
    text.flags |= FLAG_CENTER_Y;
    if (flags & EDIT_OBSCURED)
        text.flags |= LABEL_OBSCURED;
    text.Layout();
    text.flags &= ~LABEL_READS_TAGS;
    cursor.parent = this;
    cursor.size = Vec2(1, size.y);
    cursor.Layout();
    highlight.parent = this;
    highlight.flags |= FLAG_CENTER_Y;
    highlight.Layout();
}

// f_006a0300
void EditBox::Update(float seconds)
{
    if (flags & EDIT_FOCUSED) {
        cursorTime += seconds;
        if (cursorTime >= 0.5f) {
            cursorTime = 0;
            flags ^= EDIT_SHOWS_CURSOR;
        }
    }
    Control::Update(seconds);
}

// f_00699cf0
void Control::Update(float seconds)
{
    for (size_t i = 0; i < children.size(); ++i) {
        if (!(children[i]->flags & (FLAG_HIDDEN | FLAG_ONLY_UNDER_MOUSE)))
            children[i]->Update(seconds);
    }
}

// 00699d40
void Control::Restart()
{
    for (size_t i = 0; i < children.size(); ++i) {
        if (!(children[i]->flags & (FLAG_HIDDEN | FLAG_ONLY_UNDER_MOUSE)))
            children[i]->Restart();
    }
}

// f_0068b500
float Animation::ApplyCurve(float value) const
{
    if (flags & ANIMATION_REVERSED)
        value = 1.0f - value;
    if (curve == CURVE_POWER)
        return (float)std::pow((double)value, (double)power);
    if (curve == CURVE_ROOT)
        return (float)std::pow((double)value, 1.0 / (double)power);
    return value;
}

// f_0068bf80. The original also tells a script about each end (f_0068e860).
void Animation::Update(float seconds)
{
    if (!(flags & ANIMATION_STOPPED)) {
        if (pauseLeft > 0) {
            pauseLeft -= seconds;
        } else {
            progress += speed * seconds;
            if (progress < 1) {
                SetProgress(ApplyCurve(progress));
            } else {
                SetProgress(ApplyCurve(1));
                switch (cycle) {
                case CYCLE_ONCE:
                    flags = (flags & ~ANIMATION_REVERSED) | ANIMATION_STOPPED;
                    progress = 1;
                    break;
                case CYCLE_LOOP:
                    progress = 0;
                    // It stays at the end for the pause there.
                    SetProgress(ApplyCurve(endPause > 0 ? 1.0f : 0.0f));
                    pauseLeft = endPause > 0 ? endPause : pause;
                    break;
                case CYCLE_BOUNCE:
                case CYCLE_ONE_BOUNCE:
                    progress = 0;
                    flags ^= ANIMATION_REVERSED;
                    if (flags & ANIMATION_REVERSED) {
                        pauseLeft = endPause;
                    } else if (cycle == CYCLE_ONE_BOUNCE) {
                        progress = 1;
                        flags |= ANIMATION_STOPPED;
                    } else {
                        pauseLeft = pause;
                    }
                    break;
                }
                CallScript(endScript, 0, (Control*)this, progress); // f_0068e860
            }
        }
    }
    Control::Update(seconds);
}

// 0068bf30. This also starts one that was stopped.
void Animation::Restart()
{
    pauseLeft = pause;
    progress = 0;
    flags = (flags & ~ANIMATION_REVERSED) | ANIMATION_STOPPED;
    SetProgress(0);
    flags &= ~ANIMATION_STOPPED;
    Control::Restart();
}

// f_0068c930
void Animation::LoadAnimation(const Node& node, Context* context)
{
    ReadNumber(node, "Speed", &speed);
    ReadNumber(node, "Pause", &pause);
    ReadNumber(node, "EndPause", &endPause);
    std::string text;
    if (node.GetAttribute(&text, "Cycle")) {
        if (SameText(text, "Once"))
            cycle = CYCLE_ONCE;
        else if (SameText(text, "Bounce"))
            cycle = CYCLE_BOUNCE;
        else if (SameText(text, "OneBounce"))
            cycle = CYCLE_ONE_BOUNCE;
    }
    if (node.GetAttribute(&text, "Function")) {
        if (StartsWith(text, 'S'))
            curve = CURVE_POWER;
        else if (StartsWith(text, 'R'))
            curve = CURVE_ROOT;
    }
    if (IsTrue(node, "Stopped"))
        flags |= ANIMATION_STOPPED;
    ReadNumber(node, "FunctionPower", &power);
    Control::Load(node, context);
}

// f_0068b450
void Animation::LayoutAnimation()
{
    Control::Layout();
    pauseLeft = pause;
    SetProgress(0);
}

// 0068d140
void AlphaAnimation::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    ReadNumber(node, "AlphaStart", &alphaStart);
    ReadNumber(node, "AlphaBegin", &alphaStart);
    ReadNumber(node, "AlphaEnd", &alphaEnd);
    std::string text;
    if (node.GetAttribute(&text, "Texture")) {
        picture.reset(new Picture);
        picture->texture = Manager::Get().LoadTexture(text.c_str());
    }
    if (picture)
        ReadPoint(node, "TextureOffset", &picture->start);
    LoadAnimation(node, context);
}

// 0068b850
void AlphaAnimation::Layout()
{
    if (picture) {
        picture->size = picture->textureSize = size;
        picture->Update();
    }
    LayoutAnimation();
}

// 0068c3c0
void AlphaAnimation::SetSize(Vec2 value)
{
    if (picture)
        picture->size = value;
    Control::SetSize(value);
}

// 0068c380
void AlphaAnimation::SetProgress(float value)
{
    branchAlpha = (1 - value) * alphaStart + alphaEnd * value;
}

// 0068d000
void SlideAnimation::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    if (!ReadPoint(node, "Start", &slideStart))
        ReadPoint(node, "Begin", &slideStart);
    ReadPoint(node, "End", &slideEnd);
    LoadAnimation(node, context);
}

// f_0068b7c0
void SlideAnimation::Layout()
{
    if (parent)
        size = parent->size;
    offset = slideStart;
    LayoutAnimation();
}

// f_0068c2b0
void SlideAnimation::SetProgress(float value)
{
    SetOffset(slideStart * (1 - value) + slideEnd * value);
}

// 0068cb20
void ScrollAnimation::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    ReadTexture(node, "Texture", &picture.texture);
    ReadMask(node, &picture);
    LoadAnimation(node, context);
}

// f_0068b560
void ScrollAnimation::Layout()
{
    Control::Layout();
    picture.size = picture.textureSize = size;
    picture.sampler = 9;
    picture.Update();
}

// f_0068c170
void ScrollAnimation::SetProgress(float value)
{
    picture.start = picture.startPart = Vec2(0, value);
}

// 0068ce10. "Speed" is in frames a second, and Layout works out the animation's own.
void FlipAnimation::Load(const Node& node, Context* context)
{
    LoadStyle(node, context);
    if (ReadPoint(node, "StepSize", &step)) {
        ReadNumber(node, "FrameCount", &lastFrame);
        --lastFrame;
    }
    ReadNumber(node, "Speed", &frameRate);
    ReadTexture(node, "Texture", &picture.texture);
    ReadMask(node, &picture);
    ReadNumber(node, "Columns", &columns);
    LoadAnimation(node, context);
}

// 0068b680
void FlipAnimation::Layout()
{
    speed = 1.0f / ((float)lastFrame / frameRate);
    Control::Layout();
    picture.size = picture.textureSize = size;
    picture.Update();
    if (columns == 0)
        columns = 1;
}

// 0068b6f0
void FlipAnimation::SetFrame(int wanted)
{
    frame = wanted < 0 ? 0 : wanted > lastFrame ? lastFrame : wanted;
    picture.start = Vec2((float)(frame % columns) * step.x, (float)(frame / columns) * step.y);
    picture.Update();
}

// 0068b750
void FlipAnimation::SetProgress(float value)
{
    const float at = (float)lastFrame * value;
    SetFrame(at >= -2147483648.0f && at < 2147483648.0f ? (int)std::nearbyint(at) : INT_MIN); // as fistp does
}

}
}
