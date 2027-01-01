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
        "Grid", "CheckBox", "ScrollPanel", "Bar", "Box", "BoxButton", "Meter", "TextButton", "WorldAnchor", "Radio", "Slider", "GridButton",
        "EditBox", "PullDown", "TextureBar", "Line"};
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
    } else if (const ScrollPanel* const panel = dynamic_cast<const ScrollPanel*>(&control)) {
        const Vec2 inner = panel->innerSize;
        if (panel->size.x <= 0 || panel->size.y <= 0 || inner.x < panel->size.x || inner.y < panel->size.y || panel->ratio <= 0 || panel->ratio > 1)
            return false;
        // The menu's lists are empty, so the shuttle fills the bar.
        const Slider* const bar = panel->scrollBar.get();
        if (bar && (!bar->track.texture || !bar->shuttle.texture || bar->size.y <= 0 || bar->shuttle.size.y != bar->size.y * panel->ratio))
            return false;
    } else if (const PullDown* const list = dynamic_cast<const PullDown*>(&control)) {
        // Every one of the game's has a button, a list and what its entries are made from.
        if (!list->button || list->button->size.x != list->size.x || list->button->size.y != list->size.y || !list->grid.texture ||
            list->grid.size.x != list->size.x || list->entryWidth <= 0 || list->panel.size.x != list->entryWidth || list->templates.empty())
            return false;
    }
    for (const Control* child : control.children) {
        if (!CheckInner(*child, counts))
            return false;
    }
    return true;
}

// Makes an entry from each of the pull-downs' templates and clicks it.
static bool CheckEntries(Control& control, int* total)
{
    if (PullDown* const list = dynamic_cast<PullDown*>(&control)) {
        for (const auto& found : list->templates) {
            Context table;
            const size_t before = list->stack.children.size();
            if (!list->BuildEntry(found.first.c_str(), table) || list->stack.children.size() != before + 1)
                return false;
            ButtonBase* const button = dynamic_cast<ButtonBase*>(table.LookUpControl("Button"));
            if (!button || (list->flags & PULL_DOWN_AUTO_SIZE && button->size.x != list->entryWidth))
                return false;
            list->CalculateInternals();
            int first = 0, second = 0;
            list->selectionHandler = [&](int a, int b) { first = a; second = b; };
            button->void1 = 3;
            button->void2 = 4;
            list->Toggle();
            const bool opened = list->flags & PULL_DOWN_OPEN;
            button->Click(ButtonBase::EVENT_LEFT_CLICK);
            list->selectionHandler = nullptr;
            if (!opened || first != 3 || second != 4 || list->flags & PULL_DOWN_OPEN)
                return false;
            ++*total;
        }
    }
    for (Control* child : control.children) {
        if (!CheckEntries(*child, total))
            return false;
    }
    return true;
}

// How many controls of the two trees are at different places
static int CountDifferent(const Control& a, const Control& b, int* total)
{
    ++*total;
    int different = a.position.x != b.position.x || a.position.y != b.position.y || a.size.x != b.size.x || a.size.y != b.size.y;
    if (different)
        std::printf("  %s %s: %g,%g %gx%g, not %g,%g %gx%g\n", NameOf(a.GetType()), a.name.c_str(), a.position.x, a.position.y, a.size.x, a.size.y,
            b.position.x, b.position.y, b.size.x, b.size.y);
    for (size_t i = 0; i < a.children.size() && i < b.children.size(); ++i)
        different += CountDifferent(*a.children[i], *b.children[i], total);
    return different + (a.children.size() != b.children.size());
}

// Every screen's ".." is the screen it is in, or itself, also if it is in another control.
static bool CheckOuter(const Control& control, int* deeper)
{
    if (const Context* const screen = dynamic_cast<const Context*>(&control)) {
        if (screen->flags & FLAG_LAID_OUT && screen->LookUpControl("..") != (screen->context ? screen->context : screen))
            return false;
        *deeper += screen->context && screen->parent != screen->context;
    }
    for (const Control* child : control.children) {
        if (!CheckOuter(*child, deeper))
            return false;
    }
    return true;
}

// What ToolTips.lua does, then the mouse over the top panel
static const char* CheckTips(Manager& manager)
{
    ToolTips& tips = *manager.tips;
    tips.SetFile("Assets/UI/FrontEnd/ToolTips");
    Control* const root = tips.LookUpControl("ToolTipRoot");
    Control* const store = tips.LookUpControl("ToolTipStore");
    Label* const text = dynamic_cast<Label*>(tips.LookUpControl("ToolTipText"));
    Grid* const grid = dynamic_cast<Grid*>(tips.LookUpControl("ToolTipGrid"));
    if (!root || !store || !text || !grid)
        return "the tips' own controls";
    tips.RegisterBasicControls(root, store, text, grid);
    const size_t before = store->children.size();
    Context panel;
    panel.SetFile("Assets/UI/InGame/TopPanel");
    // Read again, it takes the first one's place.
    Context again;
    again.SetFile("Assets/UI/InGame/TopPanel");
    if (store->children.size() != before + 1)
        return "the top panel's tip";
    Context table;
    tips.GetTypeControls("TooltipTypeTopPanel", table);
    const Control* const label = table.LookUpControl("TooltipLabel");
    Control* const gold = panel.LookUpControl("GoldPerTurn");
    if (!label || !gold)
        return "the top panel's names";
    const Control* const tip = label->parent;
    int asked = 0;
    gold->SetTipHandler([&](Control& control) { asked += &control == gold; });
    manager.mouse = Vec2(100, 50);
    tips.SetTarget(gold);
    tips.Follow();
    if (asked != 1 || root->flags & FLAG_HIDDEN || tip->flags & FLAG_HIDDEN || !(grid->flags & FLAG_HIDDEN) || root->position.x != 100 ||
        tip->position.x != 30 || tip->position.y != 5)
        return "the top panel's tip under the mouse";
    // Text only, at the other side of the screen
    gold->SetTipType(nullptr);
    gold->SetTip("Gold");
    tips.SetTarget(gold);
    manager.mouse = Vec2((float)manager.GetWidth(), 50);
    tips.Follow();
    if (text->text != "Gold" || !(tip->flags & FLAG_HIDDEN) || grid->flags & FLAG_HIDDEN || !(grid->flags & FLAG_RIGHT))
        return "a tip that is only text";
    tips.Follow();
    if (!(root->flags & FLAG_HIDDEN))
        return "hide the tip";
    return nullptr;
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
    const Context* const menu = dynamic_cast<const Context*>(front->LookUpControl("MainMenu"));
    int deeper = 0;
    if (!menu || menu->LookUpControl("../MainMenu/Civ5Logo") != logo || menu->LookUpControl("/frontend/MainMenu/Civ5Logo") != logo ||
        menu->LookUpControl("/FrontEnd") != front || menu->LookUpControl("/InGame") || menu->LookUpControl("/") || front->LookUpControl(".") ||
        !CheckOuter(*front, &deeper))
        return Fail("paths");
    std::printf("Screens inside another control: %d\n", deeper);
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
    if (!CheckInner(*front, counts) || !counts[TYPE_CHECK_BOX] || !counts[TYPE_EDIT_BOX] || !counts[TYPE_TEXT_BUTTON] || !counts[TYPE_SLIDER] ||
        !counts[TYPE_SCROLL_PANEL] || !counts[TYPE_PULL_DOWN])
        return Fail("the screens behind the menu");
    std::printf("Check boxes: %d, edit boxes: %d, text buttons: %d, sliders: %d, scroll panels: %d, pull-downs: %d\n", counts[TYPE_CHECK_BOX], counts[TYPE_EDIT_BOX], counts[TYPE_TEXT_BUTTON],
        counts[TYPE_SLIDER], counts[TYPE_SCROLL_PANEL], counts[TYPE_PULL_DOWN]);

    std::printf("Not ported yet, on the screens behind the menu:");
    for (const auto& kind : manager.GetMissing())
        std::printf(" %s (%d)", kind.first.c_str(), kind.second);
    std::printf("\n");

    // A smaller window, and the same screens read at that size
    manager.SetScreenSize(1280, 720);
    Context small;
    small.SetFile("Assets/UI/FrontEnd/FrontEnd");
    if (logo->position.x != 1280 - 630)
        return Fail("move the logo");
    int total = 0;
    if (CountDifferent(*front, small, &total))
        return Fail("fit the screens to a smaller window");
    std::printf("Resized: %d controls\n", total);

    int entries = 0;
    if (!CheckEntries(*front, &entries) || !entries || !g_log.empty())
        return Fail("the pull-downs' entries");
    std::printf("Pull-down entries: %d\n", entries);

    if (const char* const wrong = CheckTips(manager))
        return Fail(wrong);
    if (!g_log.empty())
        return Fail("read the tips");
    std::printf("Tips: shown and hidden\n");

    std::printf("Menu layout test: passed\n");
    return 0;
}
