#include <cmath>
#include <cstdio>
#include <cx/gui/ui.hpp>
#include <optional>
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

static void mouse(Ui& ui, EventType type, float x, float y, MouseButton button = MouseButton::Left) {
    Event e;
    e.type = type;
    e.x = x;
    e.y = y;
    e.button = button;
    UiAccess::handle(ui, e);
}

static void click(Ui& ui, float x, float y) {
    mouse(ui, EventType::MouseDown, x, y);
    mouse(ui, EventType::MouseUp, x, y);
}

static void rightClick(Ui& ui, float x, float y) {
    mouse(ui, EventType::MouseDown, x, y, MouseButton::Right);
    mouse(ui, EventType::MouseUp, x, y, MouseButton::Right);
}

static void key(Ui& ui, Key k, bool shift = false) {
    Event e;
    e.type = EventType::KeyDown;
    e.key = k;
    e.shift = shift;
    UiAccess::handle(ui, e);
}

static std::optional<TextCommand> text(Ui& ui, const std::string& s) {
    UiAccess::paint(ui);
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text == s) return t;
    return std::nullopt;
}

static void press(Ui& ui, const std::string& s) {
    auto t = text(ui, s);
    CHECK(t);
    if (t) click(ui, t->x + 2, t->y + 4);
}

static Font font;

struct Fixture {
    Window window{"context", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    int copies = 0;
    int deep = 0;
    int gone = 0;
    int area = 0;
    int other = 0;

    Fixture() {
        ui.setFont(font, 16);
        ui.add(column({}, button({"target", nullptr, nullptr}, "Target", nullptr),
                      contextMenu({}, "target", item({"copy", nullptr}, "Copy", nullptr), separator(), submenu({}, "More", item({"deep", nullptr}, "Deep", nullptr)), item({"gone", nullptr}, "Gone", nullptr)),
                      button({"other", nullptr, nullptr}, "Other", nullptr), label({"area", nullptr}, "Area"), contextMenu({}, "area", item({"here", nullptr}, "Here", nullptr)),
                      button({"off", nullptr, nullptr}, "Off", nullptr), contextMenu({}, "off", item({}, "Hidden", nullptr))));
        ui.setShortcut("copy", "Ctrl+C");
        ui.setEnabled("gone", false);
        ui.setEnabled("off", false);
        ui.onClick("copy", [this](Ui&) { ++copies; });
        ui.onClick("deep", [this](Ui&) { ++deep; });
        ui.onClick("gone", [this](Ui&) { ++gone; });
        ui.onClick("here", [this](Ui&) { ++area; });
        ui.onClick("other", [this](Ui&) { ++other; });
        CHECK(ui.setStyle("window{padding:0} column{gap:0}"));
        UiAccess::paint(ui);
    }
};

static void testOpen() {
    Fixture f;
    CHECK(!text(f.ui, "Copy"));
    rightClick(f.ui, 20, 10);
    auto copy = text(f.ui, "Copy");
    CHECK(copy && copy->x > 20 && copy->x < 60 && copy->y > 10 && copy->y < 30);
    CHECK(text(f.ui, "Ctrl+C") && text(f.ui, "Ctrl+C")->x > copy->x);
    CHECK(text(f.ui, "More") && text(f.ui, "Gone"));
    press(f.ui, "Copy");
    CHECK(f.copies == 1 && !text(f.ui, "Copy"));
    rightClick(f.ui, 20, 10);
    press(f.ui, "Gone");
    CHECK(f.gone == 0 && text(f.ui, "Copy"));
    key(f.ui, Key::Escape);
    CHECK(!text(f.ui, "Copy"));
    rightClick(f.ui, 20, 10);
    click(f.ui, 380, 280);
    CHECK(!text(f.ui, "Copy") && f.other == 0);
    rightClick(f.ui, 20, 10);
    rightClick(f.ui, 380, 280);
    CHECK(!text(f.ui, "Copy"));
}

static void testSubmenu() {
    Fixture f;
    rightClick(f.ui, 20, 10);
    auto more = text(f.ui, "More");
    CHECK(more);
    if (!more) return;
    mouse(f.ui, EventType::MouseMove, more->x + 2, more->y + 4);
    auto deep = text(f.ui, "Deep");
    CHECK(deep && deep->x > more->x + 40);
    press(f.ui, "Deep");
    CHECK(f.deep == 1 && !text(f.ui, "Copy") && !text(f.ui, "Deep"));
}

static void testTargets() {
    Fixture f;
    rightClick(f.ui, 20, 45);
    CHECK(!text(f.ui, "Copy") && !text(f.ui, "Here"));
    rightClick(f.ui, 10, 72);
    CHECK(text(f.ui, "Here"));
    press(f.ui, "Here");
    CHECK(f.area == 1);
    rightClick(f.ui, 10, 98);
    CHECK(!text(f.ui, "Hidden"));
}

static void testEdges() {
    Window window{"edges", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(column({"board", nullptr}, label({}, "Board")));
    ui.add(contextMenu({}, "board", item({"copy", nullptr}, "Copy", nullptr), item({}, "Paste", nullptr), item({}, "Gone", nullptr)));
    ui.setShortcut("copy", "Ctrl+C");
    CHECK(ui.setStyle("window{padding:0} column{width:400px;height:300px}"));
    UiAccess::paint(ui);
    rightClick(ui, 20, 10);
    auto copy = text(ui, "Copy");
    CHECK(copy && copy->y > 10);
    key(ui, Key::Escape);
    rightClick(ui, 20, 295);
    copy = text(ui, "Copy");
    auto gone = text(ui, "Gone");
    CHECK(copy && gone && gone->y < 295 && copy->y > 150);
    key(ui, Key::Escape);
    rightClick(ui, 398, 10);
    auto ctrl = text(ui, "Ctrl+C");
    copy = text(ui, "Copy");
    CHECK(ctrl && copy && ctrl->x < 398 && copy->x < 330 && copy->y > 10);
}

static void testKeys() {
    Fixture f;
    key(f.ui, Key::Tab);
    key(f.ui, Key::F10, true);
    auto copy = text(f.ui, "Copy");
    CHECK(copy && copy->y > 32);
    key(f.ui, Key::Escape);
    CHECK(!text(f.ui, "Copy"));
    key(f.ui, Key::Menu);
    CHECK(text(f.ui, "Copy"));
    key(f.ui, Key::Escape);
    key(f.ui, Key::Tab);
    key(f.ui, Key::Menu);
    CHECK(!text(f.ui, "Copy"));
    key(f.ui, Key::F10);
    CHECK(!text(f.ui, "Copy"));
}

static void testStyle() {
    Fixture f;
    CHECK(f.ui.setStyle("window{padding:0} column{gap:0} column > button:first-child { color: #00ff00; } contextmenu item { color: #ff0000; } contextmenu menu::popup { background: #0000ff; }"));
    UiAccess::paint(f.ui);
    CHECK(text(f.ui, "Target") && text(f.ui, "Target")->color == (Color{0, 255, 0, 255}));
    rightClick(f.ui, 20, 10);
    CHECK(text(f.ui, "Copy") && text(f.ui, "Copy")->color == (Color{255, 0, 0, 255}));
    bool blue = false;
    for (const RectCommand& r : UiAccess::drawList(f.ui).rects()) blue = blue || (!r.is_shadow && r.color == (Color{0, 0, 255, 255}) && r.x >= 20);
    CHECK(blue);
}

int main() {
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::printf("no font, skipped\n");
        return 77;
    }
    testOpen();
    testSubmenu();
    testTargets();
    testEdges();
    testKeys();
    testStyle();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("ok\n");
    return 0;
}
