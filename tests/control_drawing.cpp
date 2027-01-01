// Draws made-up trees of controls and gives them input. Prints what goes to the renderer and what the controls did, to compare
// with the original's answers.
// Floats are printed as their bits.
// usage: control_drawing <script> [expected output]
#include "Database/Connection.h"
#include "Engine/Interface.h"
#include "Engine/LuaHost.h"
#include "../overrides/exe/interface_events.h"
#include "../overrides/exe/interface_lua.h"
#include "XmlDoc_1000afe0.h"
#include "XmlParser_1000b080.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace Engine::UI;

static std::string s_out;
static void Print(const char* format, ...)
{
    char text[512];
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
        const bool isNumber = (bits & 0x7fffffff) <= 0x7f800000;
        Print(" %x", bits == 0x80000000u ? 0 : isNumber ? bits : 0x7fc00000);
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
static unsigned int ReadFlags()
{
    unsigned int value = 0;
    if (std::fscanf(s_file, "%x", &value) != 1)
        std::printf("Bad flags in the script\n");
    return value;
}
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
static Color ReadColor()
{
    Color value;
    value.r = ReadFloat();
    value.g = ReadFloat();
    value.b = ReadFloat();
    value.a = ReadFloat();
    return value;
}

static std::deque<Texture> s_textures;
static const Texture* ReadTexture()
{
    const int number = ReadInt();
    return number < 0 ? nullptr : &s_textures[number];
}
static int NumberOf(const Texture* texture)
{
    for (size_t i = 0; i < s_textures.size(); ++i) {
        if (texture && s_textures[i].file == texture->file)
            return (int)i;
    }
    return -1;
}

static Control* Make(int kind)
{
    switch (kind) {
    case 0: return new Box;
    case 1: return new Image;
    case 2: return new Stack;
    case 3: return new Grid;
    case 4: return new GridButton;
    case 5: return new Button;
    case 6: return new AlphaAnimation;
    case 7: return new SlideAnimation;
    case 8: return new ScrollAnimation;
    case 9: return new TextButton;
    case 10: return new CheckBox;
    case 11: return new Bar;
    case 12: return new TextureBar;
    case 13: return new BoxButton;
    case 14: return new RadioButton;
    case 15: return new EditBox;
    case 16: return new Slider;
    case 17: return new ScrollPanel;
    case 18: return new PullDown;
    case 19: return new FlipAnimation;
    case 20: return new Line;
    default: return new WorldAnchor;
    }
}

static Label* GetLabel(Control* control)
{
    if (auto* const button = dynamic_cast<TextButton*>(control))
        return &button->text;
    if (auto* const box = dynamic_cast<CheckBox*>(control))
        return &box->text.text;
    if (auto* const box = dynamic_cast<EditBox*>(control))
        return &box->text;
    if (auto* const button = dynamic_cast<ButtonBase*>(control))
        return button->label.get();
    return nullptr;
}

static Context s_context;
static void LoadControl(Control& control)
{
    char text[4000] = "";
    if (!std::fgets(text, sizeof(text), s_file))
        std::printf("No XML in the script\n");
    XmlDoc_1000afe0 document;
    document.Document().Parse(std::strchr(text, '<'));
    XmlNode_1000b080* const first = document.Document().m_firstNode;
    Node node;
    std::memcpy((void*)&node, &first, sizeof(first));
    control.Load(node, &s_context);
}

static Control* ReadControl(int kind)
{
    const Vec2 labelSize = ReadVec2();
    Control* const control = Make(kind);
    LoadControl(*control);
    if (Label* const label = GetLabel(control))
        label->size = labelSize;
    return control;
}

static void SetLook(Control* control, const Texture* texture, const Texture* mask)
{
    const auto set = [&](Picture& picture) {
        picture.texture = texture;
        picture.mask = mask;
    };
    if (auto* const image = dynamic_cast<Image*>(control)) {
        set(image->picture);
        if (texture)
            image->textureSize = Vec2((float)texture->width, (float)texture->height);
    } else if (auto* const button = dynamic_cast<Button*>(control)) {
        set(button->picture);
    } else if (auto* const alpha = dynamic_cast<AlphaAnimation*>(control)) {
        alpha->picture.reset(new Picture);
        set(*alpha->picture);
    } else if (auto* const scroll = dynamic_cast<ScrollAnimation*>(control)) {
        set(scroll->picture);
    } else if (auto* const flip = dynamic_cast<FlipAnimation*>(control)) {
        set(flip->picture);
    } else if (auto* const box = dynamic_cast<CheckBox*>(control)) {
        box->button.picture.texture = texture;
        box->check.texture = mask;
    } else if (auto* const grid = dynamic_cast<Grid*>(control)) {
        grid->texture = texture;
    } else if (auto* const gridButton = dynamic_cast<GridButton*>(control)) {
        gridButton->grid.texture = texture;
    } else if (auto* const slider = dynamic_cast<Slider*>(control)) {
        slider->track.texture = texture;
        slider->shuttle.texture = mask;
    } else if (auto* const panel = dynamic_cast<ScrollPanel*>(control)) {
        if (panel->upButton)
            set(panel->upButton->picture);
        if (panel->downButton)
            set(panel->downButton->picture);
        if (panel->scrollBar) {
            panel->scrollBar->track.texture = texture;
            panel->scrollBar->shuttle.texture = mask;
        }
    } else if (auto* const pullDown = dynamic_cast<PullDown*>(control)) {
        SetLook(pullDown->button.get(), texture, mask);
        SetLook(&pullDown->grid, mask, texture);
        SetLook(&pullDown->panel, texture, mask);
    } else if (auto* const bar = dynamic_cast<TextureBar*>(control)) {
        bar->picture.texture = texture;
        set(bar->shadow);
    }
}

// Gives a control what its textures' files would.
static void ReadLook(Control* control)
{
    const Texture* const texture = ReadTexture();
    SetLook(control, texture, ReadTexture());
    control->SetColor(ReadColor());
}

static void AddBox(Control& parent)
{
    Box* const box = new Box;
    box->offset = ReadVec2();
    box->size = ReadVec2();
    box->SetColor(ReadColor());
    parent.AddChild(box);
}

// 60 numbers in a line: as many as a picture has.
static void PrintConstants(const ConstantsBuffer& constants, size_t start)
{
    for (; start < constants.bytes.size(); start += 240) {
        PrintFloats(&constants.bytes[start], (int)std::min<size_t>(constants.bytes.size() - start, 240) / 4);
        Print("\n");
    }
}

static void PrintRange(const DrawBatch::Range& range)
{
    PrintFloats(&range.rect, 4);
    Print(" %d %u %d %d\n", range.owner, range.offset, range.size, range.flags);
}

static void PrintCorners(const LineVertex* corners)
{
    for (int i = 0; i < 4; ++i) {
        PrintFloats(&corners[i], 5);
        Print(" %x", corners[i].color);
    }
}

static void PrintBatch(const DrawBatch& batch, size_t constants, size_t commands, size_t grids, size_t lines)
{
    PrintConstants(batch.constants, constants);
    for (; commands < batch.commands.size(); ++commands) {
        const DrawBatch::Command& command = batch.commands[commands];
        Print("command %d %d %d %d %d %d range", NumberOf(command.texture), NumberOf(command.mask), command.record,
            command.sampler, command.range, command.flags);
        PrintRange(batch.ranges[command.range]);
    }
    for (; grids < batch.grids.size(); ++grids) {
        const DrawBatch::GridCommand& grid = batch.grids[grids];
        Print("grid %d %d %d range", NumberOf(grid.texture), grid.range, grid.flags);
        PrintRange(batch.ranges[grid.range]);
    }
    for (; lines < batch.lines.size(); ++lines) {
        const DrawBatch::LineCommand& line = batch.lines[lines];
        Print("line");
        PrintCorners(line.vertices);
        Print(" %d %d range", line.range, line.flags);
        PrintRange(batch.ranges[line.range]);
    }
}

static void PrintQueue(const DrawQueue& queue, size_t constants, size_t entries)
{
    PrintConstants(queue.constants, constants);
    for (; entries < queue.entries.size(); ++entries) {
        const DrawQueue::Entry& entry = queue.entries[entries];
        const DrawRecord& record = queue.pool->records[entry.record];
        Print("entry %u %d %d %u %d", entry.record, entry.program, entry.flags, entry.offset, entry.size);
        Print(" record %d %d %d %d", record.type, record.indices, record.vertices, record.count);
        for (int i = 0; i < 4; ++i)
            Print(" %d,%d", record.textures[i], record.samplers[i]);
        Print(" %d users %d", record.textureCount, queue.pool->users[entry.record]);
        if (record.line)
            PrintCorners(record.line);
        Print("\n");
    }
}

static void PrintCamera(const char* name, const CameraConstants& camera)
{
    Print("%s", name);
    PrintFloats(camera.screen, 48);
    // Microsoft's library differs in the last bits.
    for (const Vec3& axis : {camera.right, camera.up})
        Print(" %.2f %.2f %.2f", axis.x + 1e-5, axis.y + 1e-5, axis.z + 1e-5);
    PrintFloats(&camera.pixel, 1);
    Print("\n");
}

static void PrintFrame(const Manager& manager, DrawQueue& queue)
{
    InterfaceFrame frame;
    const size_t constants = queue.constants.bytes.size(), entries = queue.entries.size();
    const size_t worldConstants = queue.world ? queue.world->constants.bytes.size() : 0, worldEntries = queue.world ? queue.world->entries.size() : 0;
    manager.Draw(7, queue, &frame);
    Print("present\n");
    PrintCamera("pictures", frame.pictures);
    PrintCamera("text", frame.text);
    PrintCamera("grids", frame.grids);
    Print("lines");
    PrintFloats(frame.lines, 16);
    Print("\n");
    for (const InterfaceFrame::Batch& batch : frame.batches)
        Print("batch %d on %d as %d %d %g from %d to %d\n", batch.queue == &queue, batch.target, batch.blend, batch.raster, batch.clearDepth, (int)batch.first, (int)batch.end);
    PrintQueue(queue, constants, entries);
    if (queue.world) {
        Print("in the world\n");
        PrintQueue(*queue.world, worldConstants, worldEntries);
    }
}

static std::vector<Control*> s_controls;

static void GetParts(Control* control, Control* parts[3])
{
    auto* panel = dynamic_cast<ScrollPanel*>(control);
    if (auto* const pullDown = dynamic_cast<PullDown*>(control))
        panel = &pullDown->panel;
    parts[0] = panel ? panel->upButton.get() : nullptr;
    parts[1] = panel ? panel->downButton.get() : nullptr;
    parts[2] = panel ? panel->scrollBar.get() : nullptr;
}

static Control* GetPart(Control* control, int number)
{
    if (number == 0)
        return control;
    if (number == 4)
        return dynamic_cast<PullDown&>(*control).button.get();
    Control* parts[3];
    GetParts(control, parts);
    return parts[number - 1];
}

static void PrintNames(const char* title, const std::vector<Control*>& list)
{
    Print("%s", title);
    for (const Control* control : list) {
        std::string found = control ? " unknown" : " none";
        for (size_t i = 0; control && i < s_controls.size(); ++i) {
            if (!s_controls[i])
                continue;
            const auto check = [&](const Control* other, const std::string& part) {
                if (other == control)
                    found = " " + std::to_string(i) + part;
            };
            check(s_controls[i], "");
            Control* parts[3];
            GetParts(s_controls[i], parts);
            for (int j = 0; j < 3; ++j)
                check(parts[j], ".part" + std::to_string(j));
            if (auto* const pullDown = dynamic_cast<PullDown*>(s_controls[i])) {
                check(pullDown->button.get(), ".button");
                check(&pullDown->grid, ".grid");
                check(&pullDown->panel, ".panel");
                check(&pullDown->stack, ".stack");
            }
        }
        Print("%s", found.c_str());
    }
}

// Lua's messages, without the stack
static void PrintMessage(const char* title, std::string text)
{
    text.resize(std::min(text.size(), text.find("stack traceback")));
    std::replace(text.begin(), text.end(), '\n', ' ');
    s_out += title + text + "\n";
}

// p(...) in a script
static int PrintValues(lua_State* L)
{
    const int count = lua_gettop(L);
    for (int i = 1; i <= count; ++i) {
        if (i > 1)
            Print(" ");
        switch (lua_type(L, i)) {
        case LUA_TNIL: Print("nil"); break;
        case LUA_TBOOLEAN: Print(lua_toboolean(L, i) ? "true" : "false"); break;
        case LUA_TSTRING: Print("'%s'", lua_tostring(L, i)); break;
        case LUA_TNUMBER: {
            const float number = (float)lua_tonumber(L, i);
            Print("n");
            PrintFloats(&number, 1);
            break;
        }
        case LUA_TTABLE: {
            lua_getfield(L, i, "CData");
            if (lua_islightuserdata(L, -1)) {
                void* const object = lua_touserdata(L, -1);
                lua_getmetatable(L, i);
                lua_getfield(L, -1, "CTypeName");
                const std::string type = lua_tostring(L, -1);
                Print("%s", type.c_str());
                if (type == "UIManager" || type == "ToolTipManager")
                    Print(type == "UIManager" ? " manager" : " tips");
                else
                    PrintNames("", {static_cast<Control*>(object)});
            } else {
                Print("{");
                for (const char* const name : {"x", "y", "z", "w"}) {
                    lua_getfield(L, i, name);
                    const float number = (float)lua_tonumber(L, -1);
                    if (lua_isnumber(L, -1)) {
                        Print(" %s", name);
                        PrintFloats(&number, 1);
                    }
                }
                Print("}");
            }
            lua_settop(L, count);
            break;
        }
        default: Print("%s", luaL_typename(L, i)); break;
        }
    }
    Print("\n");
    return 0;
}

// A screen read from text, without a file, its script and its layout
class TextScreen : public Context {
public:
    explicit TextScreen(lua_State* L) { m_thread = L; }
    ~TextScreen() { m_thread = nullptr; }
    void Layout() override { Control::Layout(); }
    void Read(const std::string& text)
    {
        lua_newtable(m_thread);
        lua_setglobal(m_thread, "Controls");
        m_document.Parse(text);
        ReadDocument();
        flags |= FLAG_LOADED;
    }
};

static std::vector<int> s_dropped; // the next script deletes them
static void PrintInput(const Manager& manager);

// A line of Lua, with the controls in c, the interface in ui and the tips in tt
static void RunScript(Manager& manager)
{
    char text[8000] = "";
    if (!std::fgets(text, sizeof(text), s_file))
        std::printf("No script\n");
    lua_State* const L = manager.scripts->GetState();
    lua_pushcfunction(L, PrintValues);
    lua_setglobal(L, "p");
    lua_newtable(L);
    for (size_t i = 0; i < s_controls.size(); ++i) {
        PushControl(L, s_controls[i]);
        lua_rawseti(L, -2, (int)i);
    }
    lua_setglobal(L, "c");
    PushObject(L, TypeOf<Manager>::Get(), &manager);
    lua_setglobal(L, "ui");
    PushObject(L, TypeOf<ToolTips>::Get(), manager.tips.get());
    lua_setglobal(L, "tt");
    if (luaL_loadbuffer(L, text + 1, std::strlen(text + 1), "s") || lua_pcall(L, 0, 0, 0))
        PrintMessage("error ", lua_tostring(L, -1));
    lua_settop(L, 0);
    for (const int i : s_dropped)
        s_controls[i] = nullptr;
    s_dropped.clear();
    Print("script\n");
    for (size_t i = 0; i < s_controls.size(); ++i) {
        const Control* const control = s_controls[i];
        if (!control)
            continue;
        Print("place %d", (int)i);
        PrintFloats(&control->position, 2);
        PrintFloats(&control->offset, 2);
        PrintFloats(&control->size, 2);
        PrintFloats(&control->bounds, 4);
        PrintNames(" under", {control->parent});
        Print("\n");
    }
    PrintInput(manager);
}

// Gives the scripts Events.
static void StartEvents(lua_State* L)
{
    lua_newtable(L);
    lua_pushthread(L);
    lua_pushvalue(L, LUA_GLOBALSINDEX);
    lua_settable(L, -3);
    lua_setglobal(L, "Threads");
    lua_pushcfunction(L, PrintValues);
    lua_setglobal(L, "p");
    GiveEvents_007582c0(L, L);
}

// A line of Lua without controls
static void RunLine(lua_State* L)
{
    char text[8000] = "";
    if (!std::fgets(text, sizeof(text), s_file))
        std::printf("No script\n");
    if (luaL_loadbuffer(L, text + 1, std::strlen(text + 1), "s") || lua_pcall(L, 0, 0, 0))
        PrintMessage("error ", lua_tostring(L, -1));
    lua_settop(L, 0);
    Print("run\n");
}

static void PrintPart(const Control* part)
{
    if (part)
        Print(" part %x %d", part->flags, dynamic_cast<const ButtonBase&>(*part).state);
}

static Label s_tipText;

// The tip, and every control's place
static void PrintTips(const Manager& manager)
{
    PrintNames("target", {manager.tips->GetTarget()});
    PrintNames(" shown", {manager.tips->GetShown()});
    Print(" type '%s' text '%s'\n", manager.tips->GetCurrent().c_str(), s_tipText.text.c_str());
    for (size_t i = 0; i < s_controls.size(); ++i) {
        const Control* const control = s_controls[i];
        if (!control)
            continue;
        Print("control %d %x", (int)i, control->flags);
        PrintFloats(&control->position, 2);
        PrintFloats(&control->offset, 2);
        PrintFloats(&control->size, 2);
        PrintFloats(&control->bounds, 4);
        Print("\n");
    }
}

// False if the word isn't about tips.
static bool RunTips(Manager& manager, const std::string& what)
{
    ToolTips& tips = *manager.tips;
    char word[64];
    const auto readWord = [&] {
        if (std::fscanf(s_file, "%63s", word) != 1)
            word[0] = 0;
        return std::string(word) == "-" ? std::string() : std::string(word);
    };
    if (what == "tipbasics") {
        Control* const root = s_controls[ReadInt()];
        Control* const store = s_controls[ReadInt()];
        tips.RegisterBasicControls(root, store, &s_tipText, dynamic_cast<Grid*>(s_controls[ReadInt()]));
    } else if (what == "tipadd") {
        Control* const tip = s_controls[ReadInt()];
        const int old = ReadInt();
        const std::string name = readWord();
        tips.RemoveType(name);
        if (old >= 0)
            s_controls[old] = nullptr;
        tips.AddType(name, tip);
    } else if (what == "tiptext") {
        Control* const control = s_controls[ReadInt()];
        const std::string text = readWord();
        control->SetTip(text == "none" ? nullptr : text.c_str());
    } else if (what == "tiptype") {
        Control* const control = s_controls[ReadInt()];
        const std::string type = readWord();
        control->SetTipType(type == "none" ? nullptr : type.c_str());
    } else if (what == "tiptarget") {
        const int number = ReadInt();
        tips.SetTarget(number < 0 ? nullptr : s_controls[number]);
    } else if (what == "tipset") {
        tips.SetToolTipType(readWord());
    } else if (what == "tipfollow") {
        tips.Follow();
    } else if (what == "tipforget") {
        tips.Forget(s_controls[ReadInt()]);
    } else {
        return false;
    }
    Print("%s\n", what.c_str());
    PrintTips(manager);
    return true;
}

static std::vector<Context*> s_screens;
static std::vector<Control*> s_inTips;

static void PrintMouse(const Manager& manager)
{
    Print("mouse");
    for (const Vec2 value : {manager.mouse, manager.GetPressPlace(), manager.mouseChange, manager.mousePlace, manager.mousePlaceChange})
        PrintFloats(&value, 2);
    Print(" buttons %x keys %x pressed %d dragging %d\n", manager.mouseButtons, manager.heldKeys, manager.IsPressed(), manager.IsDragging());
}

static void PrintInput(const Manager& manager)
{
    for (size_t i = 0; i < s_controls.size(); ++i) {
        Control* const control = s_controls[i];
        if (!control)
            continue;
        Print("control %d %x", (int)i, control->flags);
        if (auto* const button = dynamic_cast<ButtonBase*>(control))
            Print(" state %d", button->state);
        if (auto* const button = dynamic_cast<ButtonBase*>(control))
            PrintFloats(&button->clickPlace, 2);
        if (auto* const slider = dynamic_cast<Slider*>(control)) {
            PrintFloats(&slider->value, 1);
            Print(" %d", slider->grabbed);
        }
        if (auto* const edit = dynamic_cast<EditBox*>(control))
            PrintFloats(&edit->cursorTime, 1);
        if (auto* const anchor = dynamic_cast<WorldAnchor*>(control)) {
            PrintFloats(&anchor->position, 2);
            PrintFloats(&anchor->bounds, 4);
            PrintFloats(&anchor->extent, 2);
            PrintFloats(&anchor->distance, 2);
            PrintFloats(&anchor->reach, 4);
            PrintFloats(&anchor->place, 3);
        }
        if (auto* const animation = dynamic_cast<Animation*>(control)) {
            PrintFloats(&animation->progress, 2);
            PrintFloats(&animation->pauseLeft, 1);
            PrintFloats(&animation->branchAlpha, 1);
            PrintFloats(&animation->position, 2);
        }
        if (auto* const scroll = dynamic_cast<ScrollAnimation*>(control))
            PrintFloats(&scroll->picture.start, 2);
        if (auto* const flip = dynamic_cast<FlipAnimation*>(control)) {
            PrintFloats(&flip->picture.start, 2);
            PrintFloats(&flip->picture.startPart, 2);
            Print(" %d %d %d", flip->frame, flip->lastFrame, flip->columns);
        }
        auto* panel = dynamic_cast<ScrollPanel*>(control);
        if (auto* const pullDown = dynamic_cast<PullDown*>(control)) {
            PrintPart(pullDown->button.get());
            PrintFloats(&pullDown->GetKeptPoint(), 2);
            Print(" %x %x", pullDown->grid.flags, pullDown->panel.flags);
            panel = &pullDown->panel;
        }
        if (panel) {
            PrintFloats(&panel->scroll, 2);
            PrintFloats(&panel->scrollValue, 1);
            PrintPart(panel->upButton.get());
            PrintPart(panel->downButton.get());
            PrintPart(panel->scrollBar.get());
            if (panel->scrollBar)
                PrintFloats(&panel->scrollBar->value, 1);
        }
        Print("\n");
    }
    PrintNames("hovered", manager.hovered);
    PrintNames(" entered", manager.entered);
    PrintNames(" tip", {manager.tips->GetTarget()});
    PrintNames(" modals", manager.GetModals());
    PrintNames(" closed", manager.GetClosedModals());
    Print("\n");
}

// The bits of `events` are the button's events. The last one is for a new check or value.
static void Listen(ButtonBase& button, int number, int events)
{
    button.void1 = 100 + number;
    button.void2 = 200 + number;
    for (int i = 0; i < ButtonBase::EVENTS; ++i) {
        if (events >> i & 1)
            button.handlers[i] = [=](int a, int b) { Print("told %d event %d %d %d\n", number, i, a, b); };
    }
    if (!(events >> 7 & 1))
        return;
    if (auto* const box = dynamic_cast<CheckBox*>(&button))
        box->checkHandler = [=](bool checked, int a, int b) { Print("told %d check %d %d %d\n", number, checked, a, b); };
    if (auto* const slider = dynamic_cast<Slider*>(&button)) {
        slider->valueHandler = [=](float value, int a, int b) {
            Print("told %d value", number);
            PrintFloats(&value, 1);
            Print(" %d %d\n", a, b);
        };
    }
}

// False if the word isn't about input.
static bool RunInput(Manager& manager, const std::string& what, Control* control, int number)
{
    if (what == "listen") {
        Listen(dynamic_cast<ButtonBase&>(*control), number, ReadInt());
        return true;
    }
    if (what == "underlist") { // what is shown or hidden while the mouse is over the control
        const bool shown = ReadInt() != 0;
        Control* const other = s_controls[ReadInt()];
        (shown ? control->shownUnderMouse : control->hiddenUnderMouse).push_back(other);
        if (shown)
            other->flags |= FLAG_ONLY_UNDER_MOUSE;
        return true;
    }
    if (what == "pass") {
        const unsigned int message = ReadFlags();
        const int wide = ReadInt(), extra = ReadInt();
        const bool taken = control->PassInput(message, message == 0x20a ? (int)((unsigned int)wide << 16) : wide, extra, ReadVec2());
        Print("pass %d %x taken %d\n", number, message, taken);
    } else if (what == "enter") {
        if (control->flags & FLAG_WATCHES_MOUSE)
            manager.entered.push_back(control);
        control->MouseEnter();
        Print("enter %d\n", number);
    } else if (what == "leave") {
        manager.RemoveEntered(control);
        control->MouseLeave();
        Print("leave %d\n", number);
    } else if (what == "click") {
        Control* const part = GetPart(control, ReadInt());
        const int event = ReadInt();
        Print("click %d\n", number);
        if (part)
            dynamic_cast<ButtonBase&>(*part).Click((ButtonBase::Event)event);
    } else if (what == "update") {
        const float seconds = ReadFloat();
        control->Update(seconds);
        Print("update %d\n", number);
    } else if (what == "restart") {
        control->Restart();
        Print("restart %d\n", number);
    } else if (what == "worldplace") {
        dynamic_cast<WorldAnchor&>(*control).SetWorldPosition(ReadVec3());
        Print("worldplace %d\n", number);
    } else if (what == "line") {
        Line& line = dynamic_cast<Line&>(*control);
        line.SetStart(ReadVec2());
        line.SetEnd(ReadVec2());
        line.SetWidth(ReadFloat());
        Print("line %d\n", number);
    } else if (what == "showframe") {
        dynamic_cast<FlipAnimation&>(*control).SetFrame(ReadInt());
        Print("showframe %d\n", number);
    } else if (what == "choose") {
        PullDown& list = dynamic_cast<PullDown&>(*control);
        list.selectionHandler = [=](int a, int b) { Print("told %d choice %d %d\n", number, a, b); };
        const int first = ReadInt();
        Print("choose %d\n", number);
        list.Choose(first, ReadInt());
    } else if (what == "check") {
        Print("check %d\n", number);
        dynamic_cast<CheckBox&>(*control).SetCheckAndTell(ReadInt() != 0);
    } else if (what == "slide") {
        Control* const part = GetPart(control, ReadInt());
        const float value = ReadFloat();
        Print("slide %d\n", number);
        if (part)
            dynamic_cast<Slider&>(*part).SetValueAndTell(value);
    } else if (what == "toggle") {
        Print("toggle %d\n", number);
        dynamic_cast<PullDown&>(*control).Toggle();
    } else if (what == "modal") { // 2 takes it away
        const int kind = ReadInt();
        Print("modal %d\n", number);
        if (kind == 2)
            manager.PopModal(control);
        else
            manager.PushModal(control, kind != 0);
    } else {
        return false;
    }
    PrintInput(manager);
    return true;
}

int main(int argc, char** argv)
{
    s_file = argc > 1 ? std::fopen(argv[1], "rb") : nullptr;
    if (!s_file) {
        std::printf("Can't open the script\n");
        return 1;
    }
    Manager manager(1920, 1080, nullptr, nullptr);
    manager.captureHandler = [](bool capture) { Print("capture %d\n", capture); };
    manager.dragHandler = [](const Vec2& from, const Vec2& to) {
        Print("drag");
        PrintFloats(&from, 2);
        PrintFloats(&to, 2);
        Print("\n");
    };
    Database::Connection database;
    Engine::LuaHost scripts(database, [](const char* text) { PrintMessage("log ", text); });
    manager.scripts = &scripts;
    DrawBatch batch;
    DrawQueue queue;
    batch.owner = 77;
    queue.program = 88;
    queue.indices = 99;
    queue.vertices = 111;
    DrawQueue worldQueue;
    worldQueue.pool = queue.pool;
    queue.world = &worldQueue;
    worldQueue.program = 88;
    worldQueue.indices = 99;
    worldQueue.vertices = 111;
    worldQueue.gridProgram = 33;
    worldQueue.gridIndices = 44;
    worldQueue.gridVertices = 55;
    worldQueue.lineProgram = 66;
    queue.gridProgram = 33;
    queue.lineProgram = 66;
    queue.gridIndices = 44;
    queue.gridVertices = 55;
    std::vector<Control*>& controls = s_controls;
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
            texture.file = "t" + std::to_string(s_textures.size());
            s_textures.push_back(texture);
            manager.AddTexture(texture);
        } else if (what == "context") {
            const int parent = ReadInt();
            char text[8000] = "";
            if (!std::fgets(text, sizeof(text), s_file))
                std::printf("No screen\n");
            TextScreen* const screen = new TextScreen(scripts.GetState());
            screen->Read(text + 1);
            controls.push_back(screen);
            if (parent >= 0)
                controls[parent]->AddChild(screen);
        } else if (what == "missing") { // what stands for textures that can't be read
            Texture texture = s_textures.at(ReadInt());
            texture.file = "Assets/UI/MissingTexture.dds";
            manager.AddTexture(texture);
        } else if (what == "view") {
            for (int i = 0; i < 16; ++i)
                batch.viewProjection[i / 4][i % 4] = ReadFloat();
            for (DrawBatch::WorldView* const view : {&batch.pictureView, &batch.gridView}) {
                for (int i = 0; i < 16; ++i)
                    view->viewProjection[i / 4][i % 4] = ReadFloat();
                view->right = ReadVec3();
                view->up = ReadVec3();
            }
        } else if (what == "control") {
            const int parent = ReadInt(), kind = ReadInt();
            controls.push_back(ReadControl(kind));
            if (parent >= 0)
                controls[parent]->AddChild(controls.back());
        } else if (what == "layout") {
            controls[0]->Layout();
        } else if (what == "screen") {
            const int width = ReadInt();
            manager.SetScreenSize(width, ReadInt());
        } else if (what == "mouse") {
            manager.mouse = ReadVec2();
        } else if (what == "hideworld") {
            manager.hideWorldAnchors = ReadInt() != 0;
        } else if (what == "bounds") {
            manager.showBounds = ReadInt() != 0;
        } else if (what == "camera") {
            WorldCamera camera;
            camera.mode = (WorldCamera::Mode)ReadInt();
            camera.copies.resize(ReadInt());
            camera.zoom = ReadFloat();
            camera.flatScale = ReadVec2();
            camera.flatOffset = ReadVec2();
            camera.flatWidth = ReadInt();
            camera.flatHeight = ReadInt();
            for (int i = 0; i < 16; ++i)
                camera.projection[i / 4][i % 4] = ReadFloat();
            for (WorldCamera::Copy& copy : camera.copies) {
                copy.offset = ReadVec3();
                for (int i = 0; i < 16; ++i)
                    copy.view[i / 4][i % 4] = ReadFloat();
            }
            manager.SetWorldCamera(camera);
            Print("camera\n");
            PrintInput(manager);
        } else if (what == "buttons") {
            manager.mouseButtons = ReadInt();
        } else if (what == "release") {
            const unsigned int message = ReadFlags();
            Print("release %x\n", message);
            manager.ReleaseMouse(message);
            PrintInput(manager);
        } else if (what == "layoutof") {
            controls[ReadInt()]->Layout();
        } else if (what == "onscreen") { // in a screen of its own, on top of the others
            Context* const screen = new Context;
            screen->AddChild(controls[ReadInt()]);
            manager.AddScreen(screen);
            screen->SetHidden(ReadInt() != 0);
            s_screens.push_back(screen);
        } else if (what == "intips") {
            s_inTips.push_back(controls[ReadInt()]);
            manager.tips->AddChild(s_inTips.back());
        } else if (what == "present") {
            queue.world = ReadInt() ? &worldQueue : nullptr;
            PrintFrame(manager, queue);
            queue.world = &worldQueue;
        } else if (what == "message") {
            const unsigned int message = ReadFlags();
            const int wide = ReadInt(), x = ReadInt(), y = ReadInt();
            const bool taken = manager.HandleMessage(message, wide, (int)((unsigned int)y << 16 | (x & 0xffff)));
            Print("message %x taken %d\n", message, taken);
            PrintMouse(manager);
            PrintInput(manager);
        } else if (what == "deliver") {
            manager.SendReleases();
            Print("deliver\n");
            PrintInput(manager);
        } else if (what == "frame") {
            Print("frame\n");
            manager.hovered.clear();
            manager.tips->SetTarget(nullptr);
            manager.Update(0);
            PrintInput(manager);
        } else if (what == "script") {
            RunScript(manager);
        } else if (what == "libs") {
            StartEvents(scripts.GetState());
        } else if (what == "run") {
            RunLine(scripts.GetState());
        } else if (what == "sendall") {
            DispatchEvents_004958b0();
            Print("sent\n");
        } else if (what == "drop") {
            s_dropped.push_back(ReadInt());
        } else if (RunTips(manager, what)) {
        } else if (what == "end") {
            manager.tips->Reset();
            s_tipText.SetText("");
            std::vector<Control*> roots;
            for (Control* const control : controls) {
                if (control && !control->parent && s_screens.empty())
                    roots.push_back(control);
            }
            for (Control* const root : roots)
                delete root;
            for (Context* const screen : s_screens)
                delete screen;
            s_screens.clear();
            for (Control* const control : s_inTips)
                manager.tips->RemoveChild(control);
            s_inTips.clear();
            controls.clear();
        } else {
            const int number = ReadInt();
            Control* const control = controls[number];
            if (what == "look") {
                ReadLook(control);
            } else if (what == "flags") {
                control->flags |= ReadFlags();
            } else if (what == "bar") {
                TextureBar& bar = dynamic_cast<TextureBar&>(*control);
                bar.pictureOffset = ReadVec2();
                bar.shadowOffset = ReadVec2();
            } else if (what == "inner") { // in the control's text
                Label* label = GetLabel(control);
                if (!label) {
                    label = new Label;
                    dynamic_cast<ButtonBase&>(*control).label.reset(label);
                    control->flags |= BUTTON_HAS_TEXT;
                }
                AddBox(*label);
            } else if (what == "ingrid") {
                AddBox(dynamic_cast<GridButton&>(*control).grid);
            } else if (what == "state") {
                dynamic_cast<ButtonBase&>(*control).SetState(ReadInt());
            } else if (what == "value") {
                dynamic_cast<Slider&>(*control).SetValue(ReadFloat());
            } else if (what == "ratio") {
                dynamic_cast<Slider&>(*control).SetShuttleRatio(ReadFloat());
            } else if (what == "disable") {
                control->SetDisabled(ReadInt() != 0);
            } else if (what == "scroll") {
                dynamic_cast<ScrollPanel&>(*control).SetScrollValue(ReadFloat());
            } else if (what == "inside") {
                dynamic_cast<ScrollPanel&>(*control).CalculateInternalSize();
            } else if (what == "again") { // as with a style
                LoadControl(*control);
            } else if (what == "entry") {
                dynamic_cast<PullDown&>(*control).stack.AddChild(controls[ReadInt()]);
            } else if (what == "fit") {
                dynamic_cast<PullDown&>(*control).CalculateInternals();
            } else if (what == "progress") {
                dynamic_cast<Animation&>(*control).SetProgress(ReadFloat());
            } else if (what == "size") {
                control->SetSize(ReadVec2());
            } else if (!RunInput(manager, what, control, number)) {
                const bool queued = what[0] == 'q';
                const std::string kind = queued ? what.substr(1) : what;
                DrawPass pass = queued ? DrawPass(queue) : DrawPass(batch);
                const Vec2 point = ReadVec2();
                const float alpha = ReadFloat();
                pass.unknown54 = ReadFloat();
                pass.depth = ReadFloat();
                Rect clip;
                Vec3 world;
                if (kind == "clipped") {
                    clip.left = ReadFloat();
                    clip.top = ReadFloat();
                    clip.right = ReadFloat();
                    clip.bottom = ReadFloat();
                    pass.clip = &clip;
                } else if (kind == "world") {
                    world = ReadVec3();
                    pass.world = &world;
                } else if (kind != "draw") {
                    std::printf("Unknown word in the script: %s\n", word);
                    return 1;
                }
                const size_t constants = queued ? queue.constants.bytes.size() : batch.constants.bytes.size();
                const size_t draws = queued ? queue.entries.size() : batch.commands.size();
                const size_t worldConstants = worldQueue.constants.bytes.size(), worldEntries = worldQueue.entries.size();
                const size_t grids = batch.grids.size(), lines = batch.lines.size();
                control->Draw(pass, point, alpha);
                Print("%s %d skipped %d\n", word, number, batch.skipped);
                if (queued) {
                    PrintQueue(queue, constants, draws);
                    if (worldQueue.entries.size() > worldEntries) {
                        Print("in the world\n");
                        PrintQueue(worldQueue, worldConstants, worldEntries);
                    }
                } else {
                    PrintBatch(batch, constants, draws, grids, lines);
                }
            }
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
