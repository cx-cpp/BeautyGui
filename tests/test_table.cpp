#include <cmath>
#include <cstdio>
#include <cx/gui/ui.hpp>
#include <optional>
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

static void mouse(Ui& ui, EventType type, float x, float y, MouseButton button = MouseButton::Left, bool ctrl = false, bool shift = false) {
    Event e;
    e.type = type;
    e.x = x;
    e.y = y;
    e.button = button;
    e.ctrl = ctrl;
    e.shift = shift;
    UiAccess::handle(ui, e);
}

static void clickWith(Ui& ui, float x, float y, bool ctrl, bool shift) {
    mouse(ui, EventType::MouseDown, x, y, MouseButton::Left, ctrl, shift);
    mouse(ui, EventType::MouseUp, x, y, MouseButton::Left, ctrl, shift);
}

static void rightClick(Ui& ui, float x, float y) {
    mouse(ui, EventType::MouseDown, x, y, MouseButton::Right);
    mouse(ui, EventType::MouseUp, x, y, MouseButton::Right);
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

static void twice(Ui& ui, float x, float y) {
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

static std::optional<TextCommand> text(Ui& ui, const std::string& s) {
    UiAccess::paint(ui);
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text == s) return t;
    return std::nullopt;
}

using Rows = std::vector<std::vector<std::string>>;

static const char* const kSheet = "window{padding:0} column{gap:0} table{height:118px}";

struct Fixture {
    Window window{"table", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    int changes = 0;
    int opens = 0;
    Rows rows = {{"beta", "10"}, {"alpha", "9"}, {"gamma", "100"}, {"delta", "2"}};

    Fixture() {
        ui.setFont(font, 16);
        ui.add(column({}, table({"table", nullptr}, {"Name", "Size"}, rows, 0)));
        ui.onChange("table", [this](Ui&) { ++changes; });
        ui.onOpen("table", [this](Ui&, int) { ++opens; });
        CHECK(ui.setStyle(kSheet));
        UiAccess::paint(ui);
    }
    int row() { return ui.getIndex("table"); }
};

static void testSelect() {
    Fixture f;
    auto beta = text(f.ui, "beta");
    auto alpha = text(f.ui, "alpha");
    CHECK(beta && alpha && alpha->y > beta->y && !text(f.ui, "delta"));
    click(f.ui, alpha->x, alpha->y + 4);
    CHECK(f.row() == 1 && f.changes == 1);
    twice(f.ui, alpha->x, alpha->y + 4);
    CHECK(f.opens == 1 && f.changes == 1);
    key(f.ui, Key::Down);
    key(f.ui, Key::Down);
    CHECK(f.row() == 3 && f.changes == 3 && text(f.ui, "delta"));
    key(f.ui, Key::Home);
    CHECK(f.row() == 0);
    key(f.ui, Key::Enter);
    CHECK(f.opens == 2);
    key(f.ui, Key::G);
    CHECK(f.row() == 2);
    f.ui.change("table", 3);
    CHECK(UiAccess::needsRedraw(f.ui) && text(f.ui, "delta"));
    f.rows.push_back({"epsilon", "7"});
    f.ui.change("table", f.rows);
    CHECK(UiAccess::needsRedraw(f.ui));
    key(f.ui, Key::End);
    CHECK(f.row() == 4 && text(f.ui, "epsilon"));
}

static void testSort() {
    Fixture f;
    auto size = text(f.ui, "Size");
    click(f.ui, size->x + 2, size->y + 4);
    CHECK(text(f.ui, "delta") && text(f.ui, "alpha") && text(f.ui, "beta") && !text(f.ui, "gamma"));
    CHECK(text(f.ui, "delta")->y < text(f.ui, "alpha")->y && text(f.ui, "alpha")->y < text(f.ui, "beta")->y);
    click(f.ui, size->x + 2, size->y + 4);
    CHECK(text(f.ui, "gamma") && text(f.ui, "gamma")->y < text(f.ui, "beta")->y);
    CHECK(f.row() == 0);
    key(f.ui, Key::Down);
    CHECK(f.row() == 1);
    auto name = text(f.ui, "Name");
    click(f.ui, name->x + 2, name->y + 4);
    key(f.ui, Key::Home);
    CHECK(f.row() == 1);
}

static void testResize() {
    Fixture f;
    float before = text(f.ui, "Size")->x;
    float edge = before - 10;
    mouse(f.ui, EventType::MouseMove, edge - 1, 10);
    CHECK(UiAccess::cursor(f.ui) == Cursor::ResizeX);
    mouse(f.ui, EventType::MouseDown, edge - 1, 10);
    mouse(f.ui, EventType::MouseMove, edge + 59, 10);
    mouse(f.ui, EventType::MouseUp, edge + 59, 10);
    CHECK(std::abs(text(f.ui, "Size")->x - (before + 60)) < 1.5f && std::abs(text(f.ui, "10")->x - (before + 60)) < 1.5f);
    mouse(f.ui, EventType::MouseDown, edge + 59, 10);
    mouse(f.ui, EventType::MouseMove, 0, 10);
    mouse(f.ui, EventType::MouseUp, 0, 10);
    CHECK(text(f.ui, "Size")->x < before && text(f.ui, "Size")->x > 40);
}

static void testStyle() {
    Fixture f;
    CHECK(f.ui.setStyle(std::string(kSheet) + " tablehead { background: #ff0000; } tablecolumn { color: #00ff00; } tablerow:checked { background: #0000ff; color: #ffff00; } tablerow { padding: 10px 0; }"));
    CHECK(text(f.ui, "Name")->color == (Color{0, 255, 0, 255}) && text(f.ui, "beta")->color == (Color{255, 255, 0, 255}));
    bool red = false;
    bool blue = false;
    for (const RectCommand& r : UiAccess::drawList(f.ui).rects()) {
        red = red || r.color == (Color{255, 0, 0, 255});
        blue = blue || (r.color == (Color{0, 0, 255, 255}) && r.height >= 36);
    }
    CHECK(red && blue);
}

static void testMulti() {
    Fixture f;
    auto beta = text(f.ui, "beta");
    auto alpha = text(f.ui, "alpha");
    auto gamma = text(f.ui, "gamma");
    CHECK(f.ui.getIndices("table") == std::vector<int>{0});
    CHECK(f.ui.getRow("table") == (std::vector<std::string>{"beta", "10"}));
    clickWith(f.ui, gamma->x, gamma->y + 4, true, false);
    CHECK(f.ui.getIndices("table") == (std::vector<int>{0, 2}) && f.row() == 2 && f.changes == 1);
    CHECK(f.ui.getRow("table") == (std::vector<std::string>{"gamma", "100"}));
    clickWith(f.ui, gamma->x, gamma->y + 4, true, false);
    CHECK(f.ui.getIndices("table") == std::vector<int>{0} && f.row() == 0 && f.changes == 2);
    clickWith(f.ui, gamma->x, gamma->y + 4, false, true);
    CHECK(f.ui.getIndices("table") == std::vector<int>{2} && f.row() == 2);
    click(f.ui, beta->x, beta->y + 4);
    clickWith(f.ui, gamma->x, gamma->y + 4, false, true);
    CHECK(f.ui.getIndices("table") == (std::vector<int>{0, 1, 2}) && f.row() == 2);
    click(f.ui, alpha->x, alpha->y + 4);
    CHECK(f.ui.getIndices("table") == std::vector<int>{1} && f.row() == 1);
    key(f.ui, Key::A, false, true);
    CHECK(f.ui.getIndices("table") == (std::vector<int>{0, 1, 2, 3}) && f.row() == 1);
    key(f.ui, Key::Down);
    CHECK(f.ui.getIndices("table") == std::vector<int>{2} && f.row() == 2);
    f.ui.change("table", std::vector<int>{0, 3});
    CHECK(f.ui.getIndices("table") == (std::vector<int>{0, 3}) && f.row() == 3);
    f.ui.change("table", std::vector<int>{});
    CHECK(f.ui.getIndices("table").empty() && f.row() == -1 && f.ui.getRow("table").empty());
    f.ui.change("table", 1);
    CHECK(f.ui.getIndices("table") == std::vector<int>{1});
    f.ui.change("table", std::vector<int>{0, 1, 2, 3});
    f.rows.pop_back();
    f.ui.change("table", f.rows);
    CHECK(f.ui.getIndices("table") == (std::vector<int>{0, 1, 2}));
    bool blue = false;
    CHECK(f.ui.setStyle(std::string(kSheet) + " tablerow:checked { background: #0000ff; }"));
    clickWith(f.ui, beta->x, beta->y + 4, false, false);
    clickWith(f.ui, gamma->x, gamma->y + 4, true, false);
    UiAccess::paint(f.ui);
    int count = 0;
    for (const RectCommand& r : UiAccess::drawList(f.ui).rects())
        if (r.color == (Color{0, 0, 255, 255})) ++count;
    blue = count == 2;
    CHECK(blue);
}

static void testRight() {
    Window window{"table", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(column({}, table({"table", nullptr}, {"Name", "Size"}, {{"beta", "10"}, {"alpha", "9"}, {"gamma", "100"}}, -1)));
    ui.add(contextMenu({}, "table", item({"copy", nullptr}, "Copy", nullptr)));
    CHECK(ui.setStyle(kSheet));
    UiAccess::paint(ui);
    auto alpha = text(ui, "alpha");
    auto gamma = text(ui, "gamma");
    rightClick(ui, alpha->x, alpha->y + 4);
    CHECK(ui.getIndices("table") == std::vector<int>{1} && ui.getIndex("table") == 1 && text(ui, "Copy"));
    key(ui, Key::Escape);
    clickWith(ui, gamma->x, gamma->y + 4, true, false);
    rightClick(ui, alpha->x, alpha->y + 4);
    CHECK(ui.getIndices("table") == (std::vector<int>{1, 2}) && text(ui, "Copy"));
    key(ui, Key::Escape);
    auto beta = text(ui, "beta");
    rightClick(ui, beta->x, beta->y + 4);
    CHECK(ui.getIndices("table") == std::vector<int>{0} && ui.getRow("table") == (std::vector<std::string>{"beta", "10"}));
}

static void testCells() {
    Window window{"table", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(column({}, table({"table", nullptr}, {"Name", "Size"}, {
        {{"src", "icons.folder"}, ""},
        {{"main.cpp", "icons.file"}, "2 KB"}
    }, 0)));
    CHECK(ui.setStyle(kSheet));
    auto src = text(ui, "src");
    auto size = text(ui, "2 KB");
    CHECK(src && size && src->x > 20);
    auto images = [&] {
        int n = 0;
        for (const RectCommand& r : UiAccess::drawList(ui).rects())
            if (r.image) ++n;
        return n;
    };
    CHECK(images() == 2);
    CHECK(ui.getRow("table") == (std::vector<std::string>{"src", ""}));
    ui.change("table", std::vector<std::vector<Cell>>{{"a", "b"}, {Cell{"c", "icons.file"}, "d"}});
    CHECK(text(ui, "a") && text(ui, "c") && images() == 1);
    std::vector<std::vector<std::string>> plain = {{"x", "1"}};
    ui.change("table", plain);
    CHECK(text(ui, "x") && images() == 0);
    CHECK(ui.getError().empty());
}

static void testReveal() {
    Window window{"table", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    Rows rows;
    for (int i = 0; i < 12; ++i) rows.push_back({"row" + std::to_string(i), std::to_string(i)});
    ui.add(column({}, table({"table", nullptr}, {"Name", "Size"}, rows, 0)));
    CHECK(ui.setStyle(kSheet));
    CHECK(text(ui, "row0") && !text(ui, "row10"));
    ui.change("table", std::vector<int>{1, 10});
    CHECK(text(ui, "row10") && !text(ui, "row0"));
}

static void testDragOut() {
    Fixture f;
    std::vector<std::string> got;
    int asks = 0;
    UiAccess::dragOutHook([&got](const std::vector<std::string>& paths) { got = paths; });
    f.ui.onDragOut("table", [&asks](Ui& ui) {
        ++asks;
        std::vector<std::string> paths;
        for (int i : ui.getIndices("table")) paths.push_back("/files/" + std::to_string(i));
        return paths;
    });
    auto alpha = text(f.ui, "alpha");
    auto gamma = text(f.ui, "gamma");
    mouse(f.ui, EventType::MouseDown, alpha->x, alpha->y + 4);
    mouse(f.ui, EventType::MouseMove, alpha->x + 2, alpha->y + 5);
    CHECK(asks == 0);
    mouse(f.ui, EventType::MouseMove, alpha->x + 30, alpha->y + 4);
    CHECK(asks == 1 && got == std::vector<std::string>{"/files/1"});
    mouse(f.ui, EventType::MouseMove, alpha->x + 60, alpha->y + 4);
    mouse(f.ui, EventType::MouseUp, alpha->x + 60, alpha->y + 4);
    CHECK(asks == 1);
    clickWith(f.ui, gamma->x, gamma->y + 4, true, false);
    CHECK(f.ui.getIndices("table") == (std::vector<int>{1, 2}));
    mouse(f.ui, EventType::MouseDown, gamma->x, gamma->y + 4);
    CHECK(f.ui.getIndices("table") == (std::vector<int>{1, 2}));
    mouse(f.ui, EventType::MouseMove, gamma->x + 30, gamma->y + 4);
    mouse(f.ui, EventType::MouseUp, gamma->x + 30, gamma->y + 4);
    CHECK(asks == 2 && got == (std::vector<std::string>{"/files/1", "/files/2"}) && f.ui.getIndices("table") == (std::vector<int>{1, 2}));
    click(f.ui, gamma->x, gamma->y + 4);
    CHECK(f.ui.getIndices("table") == std::vector<int>{2} && f.row() == 2);
    f.ui.onDragOut("table", [](Ui&) { return std::vector<std::string>{}; });
    got.clear();
    mouse(f.ui, EventType::MouseDown, alpha->x, alpha->y + 4);
    mouse(f.ui, EventType::MouseMove, alpha->x + 30, alpha->y + 4);
    mouse(f.ui, EventType::MouseUp, alpha->x + 30, alpha->y + 4);
    CHECK(got.empty());
    UiAccess::dragOutHook(nullptr);
}

int main() {
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::printf("no font, skipped\n");
        return 77;
    }
    testSelect();
    testSort();
    testResize();
    testStyle();
    testMulti();
    testRight();
    testCells();
    testReveal();
    testDragOut();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("ok\n");
    return 0;
}
