// Draws made-up trees of controls and prints what goes to the renderer, to compare with the original's answers.
// Floats are printed as their bits.
// usage: control_drawing <script> [expected output]
#include "Engine/Interface.h"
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
    char text[256];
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
        Print(" %x", bits == 0x80000000u ? 0 : bits);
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
        if (&s_textures[i] == texture)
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
    default: return new PullDown;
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

static void PrintBatch(const DrawBatch& batch, size_t constants, size_t commands, size_t grids)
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
}

static void PrintQueue(const DrawQueue& queue, size_t constants, size_t entries)
{
    PrintConstants(queue.constants, constants);
    for (; entries < queue.entries.size(); ++entries) {
        const DrawQueue::Entry& entry = queue.entries[entries];
        const DrawRecord& record = queue.records[entry.record];
        Print("entry %u %d %d %u %d", entry.record, entry.target, entry.flags, entry.offset, entry.size);
        Print(" record %d %d %d %d", record.type, record.indices, record.vertices, record.count);
        for (int i = 0; i < 4; ++i)
            Print(" %d,%d", record.textures[i], record.samplers[i]);
        Print(" %d users %d\n", record.textureCount, queue.users[entry.record]);
    }
}

int main(int argc, char** argv)
{
    s_file = argc > 1 ? std::fopen(argv[1], "rb") : nullptr;
    if (!s_file) {
        std::printf("Can't open the script\n");
        return 1;
    }
    Manager manager(1920, 1080, nullptr, nullptr);
    DrawBatch batch;
    DrawQueue queue;
    batch.owner = 77;
    queue.target = 88;
    queue.indices = 99;
    queue.vertices = 111;
    queue.gridTarget = 33;
    queue.gridIndices = 44;
    queue.gridVertices = 55;
    std::vector<Control*> controls;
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
            texture.tiles = ReadInt();
            texture.index = ReadInt();
            texture.tileSize = ReadFloat();
            s_textures.push_back(texture);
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
        } else if (what == "end") {
            delete controls[0];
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
            } else {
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
                const size_t grids = batch.grids.size();
                control->Draw(pass, point, alpha);
                Print("%s %d skipped %d\n", word, number, batch.skipped);
                if (queued)
                    PrintQueue(queue, constants, draws);
                else
                    PrintBatch(batch, constants, draws, grids);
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
