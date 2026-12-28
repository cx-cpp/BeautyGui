#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cx/gui/ui.hpp>
#include <fstream>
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

using namespace cx::gui;
using namespace cx::gui::detail;

static Event mouse(EventType type, float x, float y) {
    Event e;
    e.type = type;
    e.x = x;
    e.y = y;
    e.button = MouseButton::Left;
    return e;
}

static void move(Ui& ui, float x, float y) { UiAccess::handle(ui, mouse(EventType::MouseMove, x, y)); }

static void click(Ui& ui, float x, float y) {
    UiAccess::handle(ui, mouse(EventType::MouseDown, x, y));
    UiAccess::handle(ui, mouse(EventType::MouseUp, x, y));
}

static void key(Ui& ui, Key k) {
    Event e;
    e.type = EventType::KeyDown;
    e.key = k;
    UiAccess::handle(ui, e);
}

static void wheel(Ui& ui, float x, float y, float dy) {
    Event e;
    e.type = EventType::MouseWheel;
    e.x = x;
    e.y = y;
    e.dy = dy;
    UiAccess::handle(ui, e);
}

static bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

static bool colorIs(Color c, int r, int g, int b) { return c.r == r && c.g == g && c.b == b; }

static bool has(const std::vector<RectCommand>& rects, float x, float y, float w, float h) {
    for (const RectCommand& r : rects)
        if (near(r.x, x) && near(r.y, y) && near(r.width, w) && near(r.height, h)) return true;
    return false;
}

static const std::string kClassic =
    "* { all: unset; } menu::popup { all: unset; background: #22252c; border: 1px solid #464b55; padding: 4px 0; margin: -1px; } dropdown::popup { all: unset; background: #22252c; border: 1px solid #464b55; padding: 4px 0; } dropdown::arrow { all: unset; width: 9px; height: 5px; mark-shape: triangle; }"
    "option:hover { background: #4b505a; } scrollbar, scrollbar::thumb { all: unset; } scrollbar { width: 10px; } scrollbar::thumb { min-height: 20px; background: #3c4048; } ";

static const float kBoxX = 88;
static const float kBoxY = 22;
static float optionY(int i) { return 55 + 28 * static_cast<float>(i); }

struct Fixture {
    Window window{"combo", 300, 200};
    Renderer renderer{window};
    Ui ui{window, renderer};
    int changes = 0;
    int presses = 0;

    explicit Fixture(bool with_function = true) {
        ui.add(column({}, dropdown({"quality", nullptr}, {"Low", "Medium", "High"}, 1), button({"b", nullptr, nullptr}, "B", nullptr)));
        if (with_function) ui.onChange("quality", [this](Ui&) { ++changes; });
        ui.onClick("b", [this](Ui&) { ++presses; });
        ui.setStyle(kClassic);
        UiAccess::paint(ui);
    }

    const std::vector<RectCommand>& rects() { return UiAccess::drawList(ui).rects(); }
    bool panel() { return has(rects(), 8, 36, 162, 94); }
    void paint() { UiAccess::paint(ui); }
    int quality() { return ui.getIndex("quality"); }
};

static void testLayout() {
    Fixture f;
    CHECK(has(f.rects(), 8, 8, 160, 28));
    CHECK(has(f.rects(), 147, 20, 9, 5));
    CHECK(has(f.rects(), 8, 44, 160, 28));
    CHECK(!f.panel());
    CHECK(!UiAccess::needsRedraw(f.ui));
}

static void testOpenClick() {
    Fixture f;
    click(f.ui, kBoxX, kBoxY);
    CHECK(UiAccess::needsRedraw(f.ui));
    f.paint();
    CHECK(f.panel());
    CHECK(has(f.rects(), 9, 69, 160, 28));
    CHECK(has(f.rects(), 147, 79, 10, 8));
    CHECK(colorIs(f.renderer.pixel(50, 50), 34, 37, 44));
    CHECK(colorIs(f.renderer.pixel(50, 80), 75, 80, 90));

    click(f.ui, 88, optionY(2));
    CHECK(f.quality() == 2);
    CHECK(f.changes == 1);
    CHECK(f.presses == 0);
    f.paint();
    CHECK(!f.panel());
    CHECK(!UiAccess::needsRedraw(f.ui));

    click(f.ui, kBoxX, kBoxY);
    f.paint();
    CHECK(has(f.rects(), 147, 107, 10, 8));
    click(f.ui, 88, optionY(2));
    CHECK(f.quality() == 2);
    CHECK(f.changes == 1);
    f.paint();
    CHECK(!f.panel());
}

static void testCloseWithoutChoosing() {
    Fixture f;
    click(f.ui, kBoxX, kBoxY);
    f.paint();
    click(f.ui, kBoxX, kBoxY);
    f.paint();
    CHECK(!f.panel());
    CHECK(f.quality() == 1);

    click(f.ui, kBoxX, kBoxY);
    f.paint();
    click(f.ui, 250, 180);
    f.paint();
    CHECK(!f.panel());
    CHECK(f.quality() == 1);
    CHECK(f.changes == 0);

    click(f.ui, kBoxX, kBoxY);
    f.paint();
    click(f.ui, 220, 50);
    click(f.ui, 220, 50);
    f.paint();
    CHECK(!f.panel());

    click(f.ui, kBoxX, kBoxY);
    f.paint();
    click(f.ui, 88, 39);
    f.paint();
    CHECK(f.panel());
    key(f.ui, Key::Escape);
    f.paint();
    CHECK(!f.panel());
    CHECK(f.quality() == 1);
    CHECK(f.changes == 0);
    CHECK(f.presses == 0);
}

static void testOutsideClickBlocks() {
    Window window{"combo", 300, 200};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setStyle(kClassic);
    int presses = 0;
    ui.add(row({}, dropdown({}, {"A", "B"}, 0), button({"go", nullptr, nullptr}, "Go", nullptr)));
    ui.onClick("go", [&presses](Ui&) { ++presses; });
    UiAccess::paint(ui);
    click(ui, kBoxX, kBoxY);
    UiAccess::paint(ui);
    move(ui, 250, 20);
    UiAccess::paint(ui);
    CHECK(colorIs(renderer.pixel(250, 20), 60, 64, 72));
    click(ui, 250, 20);
    CHECK(presses == 0);
    UiAccess::paint(ui);
    click(ui, 250, 20);
    CHECK(presses == 1);
}

static void testKeyboard() {
    Fixture f;
    click(f.ui, kBoxX, kBoxY);
    f.paint();
    key(f.ui, Key::Down);
    CHECK(UiAccess::needsRedraw(f.ui));
    f.paint();
    CHECK(colorIs(f.renderer.pixel(50, optionY(2)), 75, 80, 90));
    CHECK(colorIs(f.renderer.pixel(50, optionY(1)), 34, 37, 44));
    key(f.ui, Key::Down);
    key(f.ui, Key::Up);
    key(f.ui, Key::Up);
    key(f.ui, Key::Up);
    f.paint();
    CHECK(colorIs(f.renderer.pixel(50, optionY(0)), 75, 80, 90));
    CHECK(f.quality() == 1);
    key(f.ui, Key::Enter);
    CHECK(f.quality() == 0);
    CHECK(f.changes == 1);
    f.paint();
    CHECK(!f.panel());

    key(f.ui, Key::Enter);
    f.paint();
    CHECK(f.panel());
    CHECK(colorIs(f.renderer.pixel(50, optionY(0)), 75, 80, 90));
    key(f.ui, Key::Escape);
    f.paint();
    CHECK(!f.panel());

    key(f.ui, Key::Down);
    f.paint();
    CHECK(f.panel());
    key(f.ui, Key::Down);
    key(f.ui, Key::Down);
    key(f.ui, Key::Down);
    key(f.ui, Key::Enter);
    CHECK(f.quality() == 2);
    CHECK(f.changes == 2);

    key(f.ui, Key::Space);
    f.paint();
    CHECK(f.panel());
    key(f.ui, Key::Escape);
    key(f.ui, Key::A);
    f.paint();
    CHECK(!f.panel());
}

static void testMouseAndKeys() {
    Fixture f;
    click(f.ui, kBoxX, kBoxY);
    f.paint();
    move(f.ui, 88, optionY(0));
    f.paint();
    CHECK(colorIs(f.renderer.pixel(50, optionY(0)), 75, 80, 90));
    CHECK(colorIs(f.renderer.pixel(50, optionY(1)), 34, 37, 44));
    key(f.ui, Key::Down);
    f.paint();
    CHECK(colorIs(f.renderer.pixel(50, optionY(0)), 34, 37, 44));
    CHECK(colorIs(f.renderer.pixel(50, optionY(1)), 75, 80, 90));
    move(f.ui, 90, optionY(0));
    f.paint();
    CHECK(colorIs(f.renderer.pixel(50, optionY(1)), 75, 80, 90));
    move(f.ui, 90, optionY(2));
    f.paint();
    CHECK(colorIs(f.renderer.pixel(50, optionY(1)), 34, 37, 44));
    CHECK(colorIs(f.renderer.pixel(50, optionY(2)), 75, 80, 90));
    key(f.ui, Key::Enter);
    CHECK(f.quality() == 2);
}

static void testVariable() {
    Fixture f;
    f.ui.change("quality", 0);
    CHECK(UiAccess::needsRedraw(f.ui));
    f.paint();
    CHECK(!UiAccess::needsRedraw(f.ui));
    click(f.ui, kBoxX, kBoxY);
    f.paint();
    CHECK(has(f.rects(), 147, 51, 10, 8));
    f.ui.change("quality", 2);
    CHECK(UiAccess::needsRedraw(f.ui));
    f.paint();
    CHECK(has(f.rects(), 147, 107, 10, 8));
    CHECK(!has(f.rects(), 147, 51, 10, 8));
    f.ui.change("quality", -1);
    f.paint();
    CHECK(!has(f.rects(), 147, 51, 10, 8) && !has(f.rects(), 147, 79, 10, 8) && !has(f.rects(), 147, 107, 10, 8));
    CHECK(!UiAccess::needsRedraw(f.ui));
    key(f.ui, Key::Down);
    key(f.ui, Key::Enter);
    CHECK(f.quality() == 1);
    f.ui.change("quality", 3);
    f.paint();
    CHECK(!UiAccess::needsRedraw(f.ui));
    click(f.ui, kBoxX, kBoxY);
    key(f.ui, Key::Up);
    key(f.ui, Key::Enter);
    CHECK(f.quality() == 2);
    CHECK(f.changes == 2);
}

static void testNoFunction() {
    Fixture f(false);
    click(f.ui, kBoxX, kBoxY);
    f.paint();
    click(f.ui, 88, optionY(0));
    CHECK(f.quality() == 0);
}

static void testLinkedList() {
    Window window{"combo", 300, 260};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setStyle(kClassic);
    std::string chosen;
    std::vector<std::string> devices = {"Speakers", "Headphones"};
    ui.add(column({}, dropdown({"device", nullptr}, devices, 0)));
    ui.onChange("device", [&chosen](Ui& self) { chosen = self.getText("device"); });
    auto sync = [&] { ui.change("device", devices); };
    auto device = [&ui] { return ui.getIndex("device"); };
    UiAccess::paint(ui);
    CHECK(!UiAccess::needsRedraw(ui));

    devices.push_back("USB");
    sync();
    CHECK(UiAccess::needsRedraw(ui));
    UiAccess::paint(ui);
    CHECK(!UiAccess::needsRedraw(ui));
    click(ui, kBoxX, kBoxY);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 8, 36, 162, 94));
    click(ui, 88, optionY(2));
    CHECK(device() == 2);
    CHECK(chosen == "USB");

    devices[0] = "Speaker";
    sync();
    CHECK(UiAccess::needsRedraw(ui));
    UiAccess::paint(ui);
    CHECK(!UiAccess::needsRedraw(ui));

    click(ui, kBoxX, kBoxY);
    UiAccess::paint(ui);
    move(ui, 88, optionY(2));
    UiAccess::paint(ui);
    devices.pop_back();
    sync();
    CHECK(UiAccess::needsRedraw(ui));
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 8, 36, 162, 66));
    move(ui, 88, optionY(0));
    move(ui, 88, optionY(1));
    UiAccess::paint(ui);
    devices.push_back("HDMI");
    devices.push_back("Bluetooth");
    sync();
    UiAccess::paint(ui);
    UiAccess::paint(ui);
    CHECK(!UiAccess::needsRedraw(ui));
    CHECK(has(UiAccess::drawList(ui).rects(), 8, 36, 162, 122));
    click(ui, 88, optionY(3));
    CHECK(device() == 3);
    CHECK(chosen == "Bluetooth");

    devices.clear();
    sync();
    UiAccess::paint(ui);
    CHECK(!UiAccess::needsRedraw(ui));
    click(ui, kBoxX, kBoxY);
    UiAccess::paint(ui);
    key(ui, Key::Down);
    key(ui, Key::Enter);
    CHECK(device() == 3);
    UiAccess::paint(ui);
    CHECK(!has(UiAccess::drawList(ui).rects(), 8, 36, 162, 10));
}

static void testLongList() {
    Window window{"combo", 300, 200};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setStyle(kClassic);
    std::vector<std::string> list;
    for (int i = 0; i < 20; ++i) list.push_back("Item " + std::to_string(i));
    ui.add(column({}, dropdown({"value", nullptr}, list, 0)));
    auto value = [&ui] { return ui.getIndex("value"); };
    UiAccess::paint(ui);
    click(ui, kBoxX, kBoxY);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 8, 36, 162, 164));
    CHECK(has(UiAccess::drawList(ui).rects(), 159, 41, 10, 154.f * 154.f / 560.f));
    CHECK(has(UiAccess::drawList(ui).rects(), 9, 41, 150, 28));

    wheel(ui, 88, 100, -1);
    CHECK(UiAccess::needsRedraw(ui));
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 159, 41 + (154 - 154.f * 154.f / 560.f) * 48 / 406, 10, 154.f * 154.f / 560.f));
    click(ui, 88, 55);
    CHECK(value() == 2);

    click(ui, kBoxX, kBoxY);
    UiAccess::paint(ui);
    for (int i = 0; i < 10; ++i) key(ui, Key::Down);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 9, 167, 150, 28));
    key(ui, Key::Enter);
    CHECK(value() == 12);
    UiAccess::paint(ui);

    wheel(ui, 88, 100, -1);
    CHECK(!UiAccess::needsRedraw(ui));
}

static void testAbove() {
    Window window{"combo", 300, 200};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setStyle(kClassic);
    ui.add(column({}, button({}, "1", nullptr), button({}, "2", nullptr), button({}, "3", nullptr), button({}, "4", nullptr), dropdown({"value", nullptr}, {"A", "B", "C"}, 0)));
    UiAccess::paint(ui);
    click(ui, kBoxX, 158);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 8, 58, 162, 94));
    click(ui, 88, 100);
    CHECK(ui.getIndex("value") == 1);
}

static void testEnabled() {
    Window window{"combo", 300, 200};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setStyle(kClassic);
    ui.add(column({}, dropdown({"value", nullptr}, {"A", "B", "C"}, 0)));
    UiAccess::paint(ui);
    click(ui, kBoxX, kBoxY);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 8, 36, 162, 94));
    ui.setEnabled("value", false);
    CHECK(UiAccess::needsRedraw(ui));
    UiAccess::paint(ui);
    CHECK(!has(UiAccess::drawList(ui).rects(), 8, 36, 162, 94));
    CHECK(!UiAccess::needsRedraw(ui));
    click(ui, kBoxX, kBoxY);
    UiAccess::paint(ui);
    CHECK(!has(UiAccess::drawList(ui).rects(), 8, 36, 162, 94));
    key(ui, Key::Enter);
    UiAccess::paint(ui);
    CHECK(!has(UiAccess::drawList(ui).rects(), 8, 36, 162, 94));
    ui.setEnabled("value", true);
    UiAccess::paint(ui);
    click(ui, kBoxX, kBoxY);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 8, 36, 162, 94));
}

static void testMenuBar() {
    Window window{"combo", 300, 200};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setStyle(kClassic);
    int news = 0;
    ui.add(menuBar({}, menu({}, "File", item({"new", nullptr}, "New", nullptr))));
    ui.add(column({}, dropdown({}, {"A", "B", "C"}, 0)));
    ui.onClick("new", [&news](Ui&) { ++news; });
    UiAccess::paint(ui);
    click(ui, kBoxX, kBoxY + 28);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 8, 64, 162, 94));
    click(ui, 44, 14);
    UiAccess::paint(ui);
    CHECK(!has(UiAccess::drawList(ui).rects(), 8, 64, 162, 94));
    CHECK(!has(UiAccess::drawList(ui).rects(), 3, 27, 162, 38));
    click(ui, 44, 14);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 3, 27, 162, 38));
    click(ui, 88, 46);
    CHECK(news == 1);
}

static void testStyle() {
    Fixture f;
    CHECK(f.ui.setStyle(kClassic + "dropdown { background: #102030; border-width: 1px; border-color: #ff0000 } dropdown::popup { background: #102030 } option:hover { background: #00ff00 } option:checked { color: #0000ff }"));
    f.paint();
    CHECK(colorIs(f.renderer.pixel(50, 20), 16, 32, 48));
    CHECK(colorIs(f.renderer.pixel(8, 20), 255, 0, 0));
    click(f.ui, kBoxX, kBoxY);
    f.paint();
    CHECK(colorIs(f.renderer.pixel(50, 50), 16, 32, 48));
    CHECK(colorIs(f.renderer.pixel(50, optionY(1)), 0, 255, 0));
    key(f.ui, Key::Down);
    f.paint();
    CHECK(colorIs(f.renderer.pixel(50, optionY(1)), 16, 32, 48));
    CHECK(colorIs(f.renderer.pixel(50, optionY(2)), 0, 255, 0));
    CHECK(!f.ui.setStyle("combobox { color: red }"));
}

static bool exists(const char* path) { return std::ifstream(path).good(); }

static void testText() {
    const char* path = std::getenv("CX_GUI_TEST_FONT");
    if (!path) path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
    if (!exists(path)) {
        std::printf("skipped text checks: no font\n");
        return;
    }
    Window window{"combo", 300, 200};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setStyle(kClassic);
    Font font;
    CHECK(font.load(path));
    ui.setFont(font, 16);
    std::vector<std::string> list = {"Low", "Medium"};
    ui.add(column({}, dropdown({"value", nullptr}, list, 0), label({}, "Value 0")));
    UiAccess::paint(ui);
    const auto& t = UiAccess::drawList(ui).texts();
    CHECK(t.size() == 2 && t[0].text == "Low" && t[1].text == "Value 0");
    float width = UiAccess::drawList(ui).rects()[0].width;
    list[1] = "Very long medium";
    ui.change("value", list);
    UiAccess::paint(ui);
    CHECK(UiAccess::drawList(ui).rects()[0].width > width);
    ui.change("value", -1);
    UiAccess::paint(ui);
    CHECK(UiAccess::drawList(ui).texts().size() == 1);
    ui.change("value", 1);
    UiAccess::paint(ui);
    CHECK(UiAccess::drawList(ui).texts()[0].text == "Very long medium");
    click(ui, 20, 20);
    UiAccess::paint(ui);
    std::vector<std::string> seen;
    for (const TextCommand& c : UiAccess::drawList(ui).texts()) seen.push_back(c.text);
    CHECK(seen.size() == 4 && seen[2] == "Low" && seen[3] == "Very long medium");
}

int main() {
    testLayout();
    testOpenClick();
    testCloseWithoutChoosing();
    testOutsideClickBlocks();
    testKeyboard();
    testMouseAndKeys();
    testVariable();
    testNoFunction();
    testLinkedList();
    testLongList();
    testAbove();
    testEnabled();
    testMenuBar();
    testStyle();
    testText();
    std::printf(failed ? "%d FAILED\n" : "all checks passed\n", failed);
    return failed != 0;
}
