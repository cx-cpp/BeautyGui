#include <cstdio>
#include <cstdlib>
#include <cx/gui/ui.hpp>
#include <string>
#include <vector>

static int failed = 0;
#define CHECK(c)                                               \
    do {                                                       \
        if (!(c)) {                                            \
            std::printf("FAILED line %d: %s\n", __LINE__, #c); \
            ++failed;                                          \
        }                                                      \
    } while (0)

namespace cx::gui {
struct FrameProbe {
    using Part = Window::FramePart;
    static Part at(Ui& ui, float x, float y) { return ui.framePart(x, y); }
};
}  // namespace cx::gui

using namespace cx::gui;
using namespace cx::gui::detail;
using Part = FrameProbe::Part;

static Font font;

static void mouse(Ui& ui, EventType type, float x, float y, MouseButton button = MouseButton::Left) {
    Event e;
    e.type = type;
    e.x = x;
    e.y = y;
    e.button = button;
    UiAccess::handle(ui, e);
}

static void click(Ui& ui, float x, float y, MouseButton button = MouseButton::Left) {
    mouse(ui, EventType::MouseDown, x, y, button);
    mouse(ui, EventType::MouseUp, x, y, button);
}

static const TextCommand* text(Ui& ui, const std::string& s) {
    UiAccess::paint(ui);
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text == s) return &t;
    return nullptr;
}

static void testTabBar() {
    Window window{"titletabs", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int changes = 0, plus = 0;
    ui.add(titleBar({}, tabBar({"tabs", nullptr}, {"one", "two", "three"}, 0), button({"plus", nullptr, nullptr}, nullptr, "icons.plus")));
    ui.add(column({}, label({}, "body")));
    ui.onChange("tabs", [&changes](Ui&) { ++changes; });
    ui.onClick("plus", [&plus](Ui&) { ++plus; });
    UiAccess::paint(ui);
    const TextCommand* two = text(ui, "two");
    CHECK(two);
    if (!two) return;
    float tx = two->x + 5, ty = two->y + 5;
    CHECK(FrameProbe::at(ui, tx, ty) == Part::Content);
    click(ui, tx, ty);
    CHECK(ui.getIndex("tabs") == 1 && changes == 1);
    const TextCommand* body = text(ui, "body");
    CHECK(body && body->y > ty);
    CHECK(FrameProbe::at(ui, 450, 10) == Part::Title);
    click(ui, 450, 10);
    CHECK(ui.getIndex("tabs") == 1 && plus == 0);
    const TextCommand* three = text(ui, "three");
    float right = three ? three->x + font.measure("three", 16) + 40 : 0;
    CHECK(FrameProbe::at(ui, right + 2, ty) == Part::Content);
    click(ui, right + 2, ty);
    CHECK(plus == 1);
    TabBar tabs = ui.findTabBar("tabs");
    tabs.setDirty(0, true);
    two = text(ui, "two");
    click(ui, two->x + 5, two->y + 5, MouseButton::Middle);
    mouse(ui, EventType::MouseMove, 1, 1);
    CHECK(tabs.getCount() == 2 && tabs.getTitle(1) == "three" && ui.getIndex("tabs") == 1);
    tabs.add("four");
    CHECK(text(ui, "four"));
    Ui other{window, renderer};
    other.setFont(font, 16);
    other.add(column({}, tabBar({}, {"a", "b"}, 0), label({}, "below")));
    UiAccess::paint(other);
    const TextCommand* a = text(other, "a");
    const TextCommand* below = text(other, "below");
    CHECK(a && below && below->y - a->y < 45);
}

static void testMenuBarWidgets() {
    Window window{"titletabs", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int bold = 0, settings = 0;
    ui.add(menuBar(
        {},
        menu({}, "File", item({"new", nullptr}, "New", nullptr)),
        menu({}, "Edit", item({}, "Undo", nullptr)),
        button({"bold", nullptr, nullptr}, "B", nullptr),
        dropdown({"heading", nullptr}, {"Body", "Title"}, 0),
        spacer(),
        button({"gear", nullptr, nullptr}, "Gear", nullptr)
    ));
    ui.add(column({}, label({}, "body")));
    ui.onClick("bold", [&bold](Ui&) { ++bold; });
    ui.onClick("gear", [&settings](Ui&) { ++settings; });
    UiAccess::paint(ui);
    const TextCommand* b = text(ui, "B");
    const TextCommand* gear = text(ui, "Gear");
    CHECK(b && gear && gear->x > 500);
    if (!b || !gear) return;
    click(ui, b->x + 2, b->y + 5);
    click(ui, gear->x + 2, gear->y + 5);
    CHECK(bold == 1 && settings == 1);
    const TextCommand* file = text(ui, "File");
    click(ui, file->x + 2, file->y + 5);
    mouse(ui, EventType::MouseMove, b->x + 2, b->y + 5);
    CHECK(text(ui, "New"));
    const TextCommand* edit = text(ui, "Edit");
    mouse(ui, EventType::MouseMove, edit->x + 2, edit->y + 5);
    CHECK(text(ui, "Undo") && !text(ui, "New"));
    Event esc;
    esc.type = EventType::KeyDown;
    esc.key = Key::Escape;
    UiAccess::handle(ui, esc);
    const TextCommand* body_text = text(ui, "Body");
    CHECK(body_text);
    click(ui, body_text->x + 2, body_text->y + 5);
    const TextCommand* title = text(ui, "Title");
    CHECK(title);
    if (title) click(ui, title->x + 2, title->y + 5);
    CHECK(ui.getIndex("heading") == 1);
}

static void testSpacer() {
    Window window{"titletabs", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.setStyle("window { padding: 0; } row { gap: 0; } .main { flex: 1; }");
    ui.add(column({nullptr, "main"}, row({}, label({}, "L"), spacer(), label({}, "R")), spacer(), label({}, "Bottom")));
    UiAccess::paint(ui);
    const TextCommand* r = text(ui, "R");
    const TextCommand* bottom = text(ui, "Bottom");
    CHECK(r && r->x > 360);
    CHECK(bottom && bottom->y > 260);
}

static void key(Ui& ui, Key k, bool ctrl = false) {
    Event e;
    e.type = EventType::KeyDown;
    e.key = k;
    e.ctrl = ctrl;
    UiAccess::handle(ui, e);
}

static NodePtr note(const std::string& name) {
    return column({}, button({(name + "-press").c_str(), nullptr, nullptr}, name, nullptr), collapse({}, name + " more", false, label({}, name + " inside")));
}

static void testPages() {
    Window window{"pages", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int alpha = 0, beta = 0;
    std::vector<NodePtr> notes;
    notes.push_back(note("alpha"));
    notes.push_back(note("beta"));
    ui.add(pages({"notes", nullptr}, std::move(notes), 0));
    ui.onClick("alpha-press", [&alpha](Ui&) { ++alpha; });
    ui.onClick("beta-press", [&beta](Ui&) { ++beta; });
    UiAccess::paint(ui);
    CHECK(text(ui, "alpha") && !text(ui, "beta"));
    const TextCommand* more = text(ui, "alpha more");
    CHECK(more);
    if (!more) return;
    click(ui, more->x + 5, more->y + 5);
    CHECK(text(ui, "alpha inside"));
    key(ui, Key::Tab);
    key(ui, Key::Enter);
    CHECK(alpha == 1 && beta == 0);
    key(ui, Key::Tab);
    key(ui, Key::Tab);
    key(ui, Key::Enter);
    CHECK(alpha == 2 && beta == 0);
    key(ui, Key::Tab, true);
    CHECK(ui.getIndex("notes") == 1);
    key(ui, Key::Tab);
    key(ui, Key::Enter);
    CHECK(alpha == 2 && beta == 1);
    ui.change("notes", 1);
    CHECK(text(ui, "beta") && !text(ui, "alpha") && !text(ui, "alpha inside"));
    ui.change("notes", 0);
    CHECK(text(ui, "alpha inside"));
    Pages list = ui.findPages("notes");
    list.add(note("gamma"));
    ui.change("notes", 2);
    CHECK(text(ui, "gamma") && !text(ui, "beta"));
    list.remove(0);
    ui.change("notes", 0);
    CHECK(text(ui, "beta") && !text(ui, "gamma") && list.getCount() == 2);
    Ui other{window, renderer};
    other.setFont(font, 16);
    std::vector<NodePtr> fixed;
    fixed.push_back(label({}, "first"));
    fixed.push_back(label({}, "second"));
    other.add(column({}, pages({"fixed", nullptr}, std::move(fixed), 1), label({}, "below")));
    CHECK(text(other, "second") && !text(other, "first"));
    const TextCommand* below = text(other, "below");
    const TextCommand* second = text(other, "second");
    CHECK(below && second && below->y - second->y < 40);
    other.change("fixed", 0);
    CHECK(text(other, "first") && !text(other, "second"));
}

int main() {
    const char* custom = std::getenv("CX_GUI_TEST_FONT");
    if (!font.load(custom ? custom : "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) return 77;
    testTabBar();
    testMenuBarWidgets();
    testSpacer();
    testPages();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
