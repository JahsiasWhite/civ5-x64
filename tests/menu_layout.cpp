// Reads the game's own main menu and places its controls.
// usage: menu_layout <game folder> <databases folder> [width height]
#include "Database/Connection.h"
#include "Engine/Interface.h"
#include "Engine/Packages.h"
#include <cstdio>
#include <cstdlib>
#include "sqlite3.h"
#include <unistd.h>

namespace Localization {
bool Initialize(const wchar_t* icuData, Database::Connection& database, const char* languageTable, const char* language, bool localizedText);
}

using namespace Engine::UI;

static std::vector<std::string> g_log;
static void Log(const char* text) { g_log.push_back(text); }

static int Fail(const std::string& what)
{
    std::printf("FAILED: %s\n", what.c_str());
    for (const std::string& line : g_log)
        std::printf("  %s\n", line.c_str());
    return 1;
}

static const char* NameOf(ControlType type)
{
    static const char* const names[] = {"Container", "Button", "Image", "Label", "Scroll", "Flip", "Slide", "Alpha", "Context", "Stack",
        "Grid", "CheckBox", "ScrollPanel", "Bar", "Box", "BoxButton", "Meter", "TextButton", "WorldAnchor", "Radio", "Slider", "GridButton"};
    return names[type];
}

// Positions are the screen's. A stack gives its children theirs when it draws them.
static void Print(const Control& control, Vec2 origin, int depth)
{
    const Vec2 at(origin.x + control.position.x, origin.y + control.position.y);
    std::printf("%*s%s %s%s %g,%g %gx%g", depth * 2, "", NameOf(control.GetType()), control.name.c_str(),
        control.flags & FLAG_HIDDEN ? " (hidden)" : "", at.x, at.y, control.size.x, control.size.y);
    const ButtonBase* const button = dynamic_cast<const ButtonBase*>(&control);
    const Label* const label = button ? button->label.get() : dynamic_cast<const Label*>(&control);
    if (label)
        std::printf(" [%s, %s]", label->text.c_str(), label->font.c_str());
    std::printf("\n");
    if (depth > 0 && control.GetType() == TYPE_LUA)
        return;
    const Stack* const stack = dynamic_cast<const Stack*>(&control);
    Vec2 next;
    for (const Control* child : control.children) {
        Vec2 from = at;
        if (stack) {
            const Vec2 place = stack->PlaceChild(*child, next);
            if (!(child->flags & (FLAG_OUTSIDE_X | FLAG_OUTSIDE_Y)))
                from = Vec2(origin.x + stack->start.x + place.x, origin.y + stack->start.y + place.y);
        }
        Print(*child, from, depth + 1);
    }
}

// The controls that only the screens behind the menu use.
static bool CheckInner(const Control& control, int* counts)
{
    ++counts[control.GetType()];
    if (const CheckBox* const box = dynamic_cast<const CheckBox*>(&control)) {
        if (box->size.x != box->button.size.x || box->size.y != box->button.size.y || !box->check.texture || !box->button.picture.texture)
            return false;
    } else if (const EditBox* const edit = dynamic_cast<const EditBox*>(&control)) {
        if (edit->size.x <= 0 || edit->cursor.size.y != edit->size.y)
            return false;
    } else if (const Slider* const slider = dynamic_cast<const Slider*>(&control)) {
        const bool vertical = slider->flags & SLIDER_VERTICAL;
        const float length = vertical ? slider->size.y : slider->size.x;
        const float end = vertical ? slider->shuttle.position.y + slider->shuttle.size.y : slider->shuttle.position.x + slider->shuttle.size.x;
        if (!slider->track.texture || !slider->shuttle.texture || length <= 0 || slider->range <= 0 || end > length - slider->gutter)
            return false;
    }
    for (const Control* child : control.children) {
        if (!CheckInner(*child, counts))
            return false;
    }
    return true;
}

int main(int argc, char** argv)
{
    if (argc != 3 && argc != 5)
        return Fail("usage: menu_layout <game folder> <databases folder> [width height]");
    const std::string game = argv[1], databases = argv[2];
    const int width = argc == 5 ? std::atoi(argv[3]) : 1920, height = argc == 5 ? std::atoi(argv[4]) : 1080;
    Database::Connection rules((databases + "/Civ5DebugDatabase.db").c_str(), SQLITE_OPEN_READONLY);
    Database::Connection texts((databases + "/Localization-Merged.db").c_str(), SQLITE_OPEN_READONLY);
    const std::string icu = game + "/Locale/icudt44l.dat";
    if (!Localization::Initialize(std::wstring(icu.begin(), icu.end()).c_str(), texts, "Languages", "en_US", true))
        return Fail("start the localization library");
    if (chdir(game.c_str()) != 0)
        return Fail("the game's folder");
    OpenGameFiles(false, false);
    Engine::OpenPackages(true);

    Manager manager(width, height, &rules, Log);
    // 004d3cc0
    Context* const front = new Context;
    front->SetFile("Assets/UI/FrontEnd/FrontEnd");
    manager.AddScreen(front);
    // Every file, style, colour and texture was found.
    if (!g_log.empty())
        return Fail("read the screens");
    for (const char* name : {"LegalScreen", "MainMenu"}) {
        const Control* const screen = front->LookUpControl(name);
        if (!screen || screen->children.empty() || !(screen->flags & FLAG_LAID_OUT))
            return Fail(name);
        Print(*screen, Vec2(), 0);
    }

    const Control* const logo = front->LookUpControl("MainMenu/Civ5Logo");
    if (!logo || logo->position.x != width - 630 || logo->position.y != 0)
        return Fail("the logo");
    const Stack* const stack = dynamic_cast<const Stack*>(front->LookUpControl("MainMenu/MainStack"));
    Vec2 next;
    float below = 0;
    if (!stack || stack->children.size() != 6)
        return Fail("the menu");
    for (const Control* child : stack->children) {
        const Vec2 place = stack->PlaceChild(*child, next);
        if (place.x != 0 || place.y != below || child->size.x != 320)
            return Fail("the menu's buttons");
        below += child->size.y;
    }
    if (stack->size.x != 320 || stack->size.y != below)
        return Fail("the menu's size");

    int counts[32] = {};
    if (!CheckInner(*front, counts) || !counts[TYPE_CHECK_BOX] || !counts[TYPE_EDIT_BOX] || !counts[TYPE_TEXT_BUTTON] || !counts[TYPE_SLIDER])
        return Fail("the screens behind the menu");
    std::printf("Check boxes: %d, edit boxes: %d, text buttons: %d, sliders: %d\n", counts[TYPE_CHECK_BOX], counts[TYPE_EDIT_BOX], counts[TYPE_TEXT_BUTTON],
        counts[TYPE_SLIDER]);

    std::printf("Not ported yet, on the screens behind the menu:");
    for (const auto& kind : manager.GetMissing())
        std::printf(" %s (%d)", kind.first.c_str(), kind.second);
    std::printf("\nMenu layout test: passed\n");
    return 0;
}
