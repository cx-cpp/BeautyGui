#include <cmath>
#include <cstdio>
#include <cx/gui/ui.hpp>
#include <string>

static int failed = 0;
#define CHECK(c)                                               \
    do {                                                       \
        if (!(c)) {                                            \
            std::printf("FAILED line %d: %s\n", __LINE__, #c); \
            ++failed;                                          \
        }                                                      \
    } while (0)

using namespace cx::gui;
using namespace cx::gui::detail;

static void mouse(Ui& ui, EventType type, float x, float y) {
    Event e;
    e.type = type;
    e.x = x;
    e.y = y;
    e.button = MouseButton::Left;
    UiAccess::handle(ui, e);
}

static void click(Ui& ui, float x, float y) {
    mouse(ui, EventType::MouseDown, x, y);
    mouse(ui, EventType::MouseUp, x, y);
}

static void key(Ui& ui, Key k, bool shift = false, bool ctrl = false) {
    Event e;
    e.type = EventType::KeyDown;
    e.key = k;
    e.shift = shift;
    e.ctrl = ctrl;
    UiAccess::handle(ui, e);
}

static void type(Ui& ui, const std::string& s) {
    Event e;
    e.type = EventType::Text;
    e.text = s;
    UiAccess::handle(ui, e);
}

static bool shows(Ui& ui, const std::string& s) {
    UiAccess::paint(ui);
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text == s) return true;
    return false;
}

static Font font;

static void drag(Ui& ui, float x0, float y0, float x1, float y1) {
    mouse(ui, EventType::MouseMove, x0, y0);
    mouse(ui, EventType::MouseDown, x0, y0);
    mouse(ui, EventType::MouseMove, x1, y1);
    mouse(ui, EventType::MouseUp, x1, y1);
}

static float handleAt(Ui& ui, bool vertical, float span) {
    UiAccess::paint(ui);
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (vertical ? r.height == 1 && r.width == span : r.width == 1 && r.height == span) return vertical ? r.y : r.x;
    return -1;
}

static void testHorizontal() {
    Window window{"split", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int presses = 0;
    ui.add(hsplit({}, button({"left", nullptr, nullptr}, "Left", nullptr), button({"right", nullptr, nullptr}, "Right", nullptr)));
    ui.onClick("left", [&presses](Ui&) { ++presses; });
    ui.onClick("right", [&presses](Ui&) { ++presses; });
    CHECK(ui.setStyle("window{padding:0} hsplit{height:300px} hsplit > button:first-child{width:25%}"));
    CHECK(handleAt(ui, false, 300) == 100);
    drag(ui, 100, 150, 200, 150);
    CHECK(handleAt(ui, false, 300) == 200);
    drag(ui, 202, 150, 5, 150);
    CHECK(handleAt(ui, false, 300) == 24);
    drag(ui, 24, 150, 399, 150);
    CHECK(handleAt(ui, false, 300) == 375);
    key(ui, Key::Left);
    CHECK(handleAt(ui, false, 300) == 365);
    key(ui, Key::Home);
    CHECK(handleAt(ui, false, 300) == 24);
    click(ui, 300, 150);
    CHECK(presses == 1);
}

static void testVertical() {
    Window window{"split", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(column({}, vsplit({}, label({}, "Top"), label({}, "Bottom")), hsplit({"off", nullptr}, label({}, "A"), label({}, "B"))));
    ui.setEnabled("off", false);
    CHECK(ui.setStyle("window{padding:0} column{gap:0} vsplit{height:201px} hsplit{height:60px} vsplit > label:first-child{min-height:50px}"));
    CHECK(handleAt(ui, true, 400) == 100);
    drag(ui, 10, 100, 10, 20);
    CHECK(handleAt(ui, true, 400) == 50);
    drag(ui, 10, 50, 10, 300);
    CHECK(handleAt(ui, true, 400) == 200 - 24);
    float b = handleAt(ui, false, 60);
    drag(ui, 200, 230, 300, 230);
    CHECK(b == 200 && handleAt(ui, false, 60) == b);
}

static void doubleClick(Ui& ui, float x, float y) {
    click(ui, x, y);
    Event e;
    e.type = EventType::MouseDown;
    e.x = x;
    e.y = y;
    e.button = MouseButton::Left;
    e.clicks = 2;
    UiAccess::handle(ui, e);
    mouse(ui, EventType::MouseUp, x, y);
}

static bool hasColor(Ui& ui, Color c) {
    UiAccess::paint(ui);
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (r.color == c) return true;
    return false;
}

static void testMin() {
    Window window{"split", 400, 400};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(column({}, vsplit({}, label({}, "Edit"), label({}, "Panel"))));
    CHECK(ui.setStyle("window{padding:0} column{gap:0} vsplit{height:301px} vsplit > label:first-child{height:70%; min-height:100px} vsplit > label:last-child{min-height:60px} vsplit:collapsed::handle{background:#ff0000}"));
    CHECK(handleAt(ui, true, 400) == 210);
    drag(ui, 10, 210, 10, 290);
    CHECK(handleAt(ui, true, 400) == 240);
    drag(ui, 10, 240, 10, 20);
    CHECK(handleAt(ui, true, 400) == 100);
    CHECK(!hasColor(ui, Color{255, 0, 0, 255}));
    doubleClick(ui, 10, 100);
    CHECK(!shows(ui, "Edit") && shows(ui, "Panel"));
    CHECK(hasColor(ui, Color{255, 0, 0, 255}));
    doubleClick(ui, 10, 0);
    CHECK(shows(ui, "Edit") && handleAt(ui, true, 400) == 100);
    click(ui, 10, 100);
    key(ui, Key::Enter);
    CHECK(!shows(ui, "Edit"));
    key(ui, Key::Enter);
    CHECK(shows(ui, "Edit"));
}

static void testCollapseSides() {
    Window window{"split", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(column({}, hsplit({}, label({}, "Side"), label({}, "Main"))));
    CHECK(ui.setStyle("window{padding:0} column{gap:0} hsplit{height:100px}"));
    CHECK(handleAt(ui, false, 100) == 200);
    doubleClick(ui, 200, 50);
    CHECK(!shows(ui, "Side") && shows(ui, "Main"));
    doubleClick(ui, 0, 50);
    CHECK(shows(ui, "Side") && handleAt(ui, false, 100) == 200);
}

int main() {
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::printf("no font, skipped\n");
        return 77;
    }
    testHorizontal();
    testVertical();
    testMin();
    testCollapseSides();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("ok\n");
    return 0;
}
