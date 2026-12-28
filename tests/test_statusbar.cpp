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

static std::optional<TextCommand> text(Ui& ui, const std::string& s) {
    UiAccess::paint(ui);
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text == s) return t;
    return std::nullopt;
}

static void testStatus() {
    Window window{"status", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int presses = 0;
    int inside = 0;
    ui.add(column({}, button({"body", nullptr, nullptr}, "Body", nullptr), dialog({"ask", nullptr}, "Ask", label({}, "Sure?"))));
    ui.add(statusBar({"status", nullptr}, label({"line", nullptr}, "Line 3"), label({}, "UTF-8"), button({"bell", nullptr, nullptr}, "Bell", nullptr)));
    ui.onClick("body", [&inside](Ui&) { ++inside; });
    ui.onClick("bell", [&presses](Ui&) { ++presses; });
    CHECK(ui.setStyle("window{padding:0}"));
    auto status = text(ui, "Line 3");
    CHECK(status && status->y > 260 && status->size == 13);
    CHECK(text(ui, "UTF-8") && text(ui, "UTF-8")->x > status->x);
    ui.change("line", "Line 42");
    CHECK(UiAccess::needsRedraw(ui) && text(ui, "Line 42"));
    auto bell = text(ui, "Bell");
    click(ui, bell->x + 2, bell->y + 4);
    CHECK(presses == 1);
    key(ui, Key::Tab);
    key(ui, Key::Tab);
    key(ui, Key::Space);
    CHECK(presses == 2 && inside == 0);
    key(ui, Key::Tab);
    key(ui, Key::Space);
    CHECK(inside == 1);
    ui.setVisible("ask", true);
    UiAccess::paint(ui);
    click(ui, bell->x + 2, bell->y + 4);
    CHECK(presses == 2);
    ui.setVisible("ask", false);
    UiAccess::paint(ui);
    CHECK(ui.setStyle("window{padding:0} statusbar { background: #ff0000; padding: 10px; } statusbar label { color: #00ff00; }"));
    status = text(ui, "Line 42");
    CHECK(status && status->color == (Color{0, 255, 0, 255}) && status->x == 10);
    bool red = false;
    for (const RectCommand& r : UiAccess::drawList(ui).rects()) red = red || (r.color == (Color{255, 0, 0, 255}) && r.width == 400);
    CHECK(red);
    ui.setVisible("status", false);
    CHECK(!text(ui, "Line 42"));
}

int main() {
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::printf("no font, skipped\n");
        return 77;
    }
    testStatus();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("ok\n");
    return 0;
}
