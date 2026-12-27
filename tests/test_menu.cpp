#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <cx/gui/ui.hpp>
#include <fstream>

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

static Event mouse(EventType type, float x, float y, MouseButton b = MouseButton::Left) {
    Event e;
    e.type = type;
    e.x = x;
    e.y = y;
    e.button = b;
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

static bool colorIs(Color c, int r, int g, int b) { return c.r == r && c.g == g && c.b == b; }

static bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

static bool matches(const RectCommand& r, float x, float y, float w, float h) {
    const float* b = r.shape.border;
    bool outer = near(r.x, x) && near(r.y, y) && near(r.width, w) && near(r.height, h);
    bool inner = near(r.x + b[3], x) && near(r.y + b[0], y) && near(r.width - b[1] - b[3], w) && near(r.height - b[0] - b[2], h);
    return outer || inner;
}

static int indexOf(const std::vector<RectCommand>& rects, float x, float y, float w, float h) {
    for (std::size_t i = 0; i < rects.size(); ++i)
        if (matches(rects[i], x, y, w, h)) return static_cast<int>(i);
    return -1;
}

static bool has(const std::vector<RectCommand>& rects, float x, float y, float w, float h) {
    return indexOf(rects, x, y, w, h) >= 0;
}

static const Color kIdleButton{60, 64, 72, 255};

static const char* const kClassic =
    "* { all: unset; } menu::popup, dropdown::popup { all: unset; background: #22252c; border: 1px solid #464b55; padding: 4px 0; } menu::popup { margin: -1px; } item:hover { background: #4b505a; }"
    "scrollbar, scrollbar::thumb { all: unset; } scrollbar { width: 10px; } scrollbar::thumb { min-height: 20px; background: #3c4048; }";

struct Fixture {
    Window window{"menu", 300, 200};
    Renderer renderer{window};
    Ui ui{window, renderer};
    int a = 0;
    int b = 0;
    int news = 0;
    int opens = 0;
    int quits = 0;
    int zooms = 0;
    int abouts = 0;

    Fixture() {
        ui.add(menuBar({}, menu({}, "File", item({"new", nullptr}, "New", nullptr), item({"open", nullptr}, "Open", nullptr), separator(), item({"quit", nullptr}, "Quit", nullptr)),
                       menu({}, "View", item({"zoom", nullptr}, "Zoom", nullptr)), menu({}, "Help", item({"about", nullptr}, "About", nullptr))));
        ui.add(column({}, row({}, button({"a", nullptr, nullptr}, "A", nullptr), button({"b", nullptr, nullptr}, "B", nullptr))));
        ui.setShortcut("new", "Ctrl+N");
        ui.onClick("new", [this](Ui&) { ++news; });
        ui.onClick("open", [this](Ui&) { ++opens; });
        ui.onClick("quit", [this](Ui&) { ++quits; });
        ui.onClick("zoom", [this](Ui&) { ++zooms; });
        ui.onClick("about", [this](Ui&) { ++abouts; });
        ui.onClick("a", [this](Ui&) { ++a; });
        ui.onClick("b", [this](Ui&) { ++b; });
        ui.setStyle(kClassic);
        UiAccess::paint(ui);
    }

    const std::vector<RectCommand>& rects() { return UiAccess::drawList(ui).rects(); }
    bool filePanel() { return has(rects(), 4, 28, 160, 101); }
    bool viewPanel() { return has(rects(), 84, 28, 160, 36); }
    bool helpPanel() { return has(rects(), 140, 28, 160, 36); }
    void paint() { UiAccess::paint(ui); }
};

static void testLayout() {
    Fixture f;
    const auto& r = f.rects();
    CHECK(r.size() == 3);
    CHECK(has(r, 8, 36, 160, 28));
    CHECK(has(r, 176, 36, 160, 28));
    CHECK(has(r, 0, 0, 300, 28));
    CHECK(colorIs(f.renderer.pixel(290, 14), 24, 26, 32));
    CHECK(!f.filePanel());
}

static void testOpenClose() {
    Fixture f;
    click(f.ui, 44, 14);
    CHECK(UiAccess::needsRedraw(f.ui));
    f.paint();
    CHECK(f.filePanel());
    CHECK(has(f.rects(), 3, 27, 162, 103));
    CHECK(has(f.rects(), 4, 0, 80, 28));
    CHECK(colorIs(f.renderer.pixel(84, 30), 34, 37, 44));
    CHECK(colorIs(f.renderer.pixel(10, 14), 60, 64, 72));
    CHECK(colorIs(f.renderer.pixel(20, 45), 34, 37, 44));

    click(f.ui, 44, 14);
    f.paint();
    CHECK(!f.filePanel());

    click(f.ui, 44, 14);
    click(f.ui, 124, 14);
    f.paint();
    CHECK(!f.filePanel());
    CHECK(f.viewPanel());

    click(f.ui, 124, 14);
    f.paint();
    CHECK(!f.viewPanel());
}

static void testHoverSwitch() {
    Fixture f;
    move(f.ui, 44, 14);
    f.paint();
    CHECK(!f.filePanel());
    CHECK(colorIs(f.renderer.pixel(10, 14), 75, 80, 90));

    click(f.ui, 44, 14);
    move(f.ui, 124, 14);
    CHECK(UiAccess::needsRedraw(f.ui));
    f.paint();
    CHECK(!f.filePanel());
    CHECK(f.viewPanel());

    move(f.ui, 130, 20);
    CHECK(!UiAccess::needsRedraw(f.ui));

    move(f.ui, 290, 14);
    f.paint();
    CHECK(f.viewPanel());
}

static void testItemClick() {
    Fixture f;
    click(f.ui, 44, 14);
    click(f.ui, 84, 46);
    CHECK(f.news == 1 && f.a == 0);
    f.paint();
    CHECK(!f.filePanel());

    click(f.ui, 44, 14);
    click(f.ui, 84, 74);
    CHECK(f.opens == 1 && f.news == 1);
    f.paint();
    CHECK(!f.filePanel());

    click(f.ui, 44, 14);
    click(f.ui, 84, 111);
    CHECK(f.quits == 1);

    click(f.ui, 44, 14);
    click(f.ui, 84, 92);
    f.paint();
    CHECK(f.filePanel());
    CHECK(f.news == 1 && f.opens == 1 && f.quits == 1);

    click(f.ui, 84, 30);
    f.paint();
    CHECK(f.filePanel());

    click(f.ui, 84, 46);
    CHECK(f.news == 2 && f.a == 0);
}

static void testOutsideClick() {
    Fixture f;
    click(f.ui, 44, 14);
    click(f.ui, 250, 50);
    CHECK(f.b == 0);
    f.paint();
    CHECK(!f.filePanel());
    click(f.ui, 250, 50);
    CHECK(f.b == 1);

    click(f.ui, 44, 14);
    click(f.ui, 250, 150);
    f.paint();
    CHECK(!f.filePanel());

    click(f.ui, 44, 14);
    click(f.ui, 290, 14);
    f.paint();
    CHECK(!f.filePanel());

    click(f.ui, 44, 14);
    UiAccess::handle(f.ui, mouse(EventType::MouseDown, 84, 46));
    UiAccess::handle(f.ui, mouse(EventType::MouseUp, 250, 150));
    CHECK(f.news == 0);
    f.paint();
    CHECK(f.filePanel());
}

static void testEscape() {
    Fixture f;
    key(f.ui, Key::Escape);
    CHECK(!UiAccess::needsRedraw(f.ui));

    click(f.ui, 44, 14);
    f.paint();
    key(f.ui, Key::A);
    CHECK(!UiAccess::needsRedraw(f.ui));
    key(f.ui, Key::Escape);
    CHECK(UiAccess::needsRedraw(f.ui));
    f.paint();
    CHECK(!f.filePanel());
    key(f.ui, Key::Escape);
    CHECK(!UiAccess::needsRedraw(f.ui));
}

static void testBlocking() {
    Fixture f;
    move(f.ui, 250, 50);
    f.paint();
    CHECK(colorIs(f.renderer.pixel(250, 50), 75, 80, 90));

    click(f.ui, 44, 14);
    move(f.ui, 250, 50);
    f.paint();
    CHECK(colorIs(f.renderer.pixel(250, 50), kIdleButton.r, kIdleButton.g, kIdleButton.b));

    move(f.ui, 20, 40);
    f.paint();
    CHECK(colorIs(f.renderer.pixel(20, 40), 75, 80, 90));
    CHECK(colorIs(f.renderer.pixel(20, 100), 34, 37, 44));

    move(f.ui, 30, 30);
    f.paint();
    CHECK(colorIs(f.renderer.pixel(20, 40), 34, 37, 44));
}

static void testRightEdge() {
    Fixture f;
    click(f.ui, 204, 14);
    f.paint();
    CHECK(f.helpPanel());
    CHECK(has(f.rects(), 139, 27, 162, 38));
    click(f.ui, 200, 46);
    CHECK(f.abouts == 1);
}

static void testOrder() {
    Fixture f;
    click(f.ui, 44, 14);
    f.paint();
    int a = indexOf(f.rects(), 8, 36, 160, 28);
    int bar = indexOf(f.rects(), 0, 0, 300, 28);
    int border = indexOf(f.rects(), 3, 27, 162, 103);
    int panel = indexOf(f.rects(), 4, 28, 160, 101);
    CHECK(a >= 0 && bar > a && border > bar && panel > border);
    const auto& items = UiAccess::drawList(f.ui).items();
    CHECK(!items.empty() && !items.back().is_text);
}

static void testFont() {
    const char* path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
    if (!std::ifstream(path).good()) {
        std::printf("note: no font found, font menu check skipped\n");
        return;
    }
    Font font;
    CHECK(font.load(path));
    Fixture f;
    f.ui.setFont(font, 16);
    f.paint();
    float file = font.measure("File", 16) + 24;
    float view = font.measure("View", 16) + 24;
    const auto& texts = UiAccess::drawList(f.ui).texts();
    CHECK(texts.size() == 3 + 2);
    CHECK(has(f.rects(), 0, 0, 300, 28));
    UiAccess::handle(f.ui, mouse(EventType::MouseMove, 10, 14));
    f.paint();
    CHECK(has(f.rects(), 4, 0, file, 28));

    click(f.ui, 10, 14);
    f.paint();
    float width = 24 + font.measure("New", 16) + 32 + font.measure("Ctrl+N", 16);
    CHECK(width > font.measure("File", 16) + 24);
    CHECK(has(f.rects(), 4, 28, width, 101));
    bool found_label = false;
    bool found_shortcut = false;
    for (const TextCommand& t : UiAccess::drawList(f.ui).texts()) {
        if (t.text == "New" && near(t.x, 4 + 12) && near(t.y, 32 + 6)) found_label = true;
        if (t.text == "Ctrl+N" && near(t.x, 4 + width - 12 - font.measure("Ctrl+N", 16)) && near(t.y, 32 + 6)) found_shortcut = true;
    }
    CHECK(found_label);
    CHECK(found_shortcut);
    (void)view;

    f.ui.setFont(font, 32);
    f.paint();
    CHECK(has(f.rects(), 0, 0, 300, 44));
}

static void testReplace() {
    Fixture f;
    move(f.ui, 44, 14);
    click(f.ui, 44, 14);
    int calls = 0;
    f.ui.add(menuBar({}, menu({}, "Only", item({"go", nullptr}, "Go", nullptr))));
    f.ui.onClick("go", [&calls](Ui&) { ++calls; });
    f.paint();
    CHECK(f.rects().size() == 3);
    click(f.ui, 44, 14);
    click(f.ui, 44, 46);
    CHECK(calls == 1);
}

static void testEmpty() {
    Window window("menu", 300, 200);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setStyle(kClassic);
    ui.add(menuBar({}));
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 0, 0, 300, 28));
    click(ui, 10, 10);

    ui.add(menuBar({}, menu({}, "Empty")));
    UiAccess::paint(ui);
    click(ui, 44, 14);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 4, 28, 80, 8));
    click(ui, 44, 14);
    UiAccess::paint(ui);
    CHECK(!has(UiAccess::drawList(ui).rects(), 4, 28, 80, 8));
}

struct SubFixture {
    Window window{"menu", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    std::string picked;
    int news = 0;
    int saves = 0;
    int deep = 0;
    int plain = 0;

    SubFixture() {
        ui.add(menuBar(
            {},
            menu({}, "File", item({"new", nullptr}, "New", nullptr),
                 submenu({"recent", nullptr}, "Recent", item({"recent-a", nullptr}, "a.txt", nullptr), item({"recent-b", nullptr}, "b.txt", nullptr), submenu({}, "More", item({"deep", nullptr}, "Deep", nullptr))),
                 item({"save", nullptr}, "Save", nullptr)),
            menu({}, "View", checkItem({"wrap", nullptr}, "Wrap", false))
        ));
        ui.add(column({"body", nullptr}, button({"a", nullptr, nullptr}, "A", nullptr)));
        setSave(false);
        ui.onClick("new", [this](Ui&) { ++news; });
        ui.onClick("recent-a", [this](Ui& self) { pick(self, "a.txt"); });
        ui.onClick("recent-b", [this](Ui& self) { pick(self, "b.txt"); });
        ui.onClick("deep", [this](Ui&) { ++deep; });
        ui.onClick("save", [this](Ui&) { ++saves; });
        ui.onClick("a", [this](Ui&) { ++plain; });
        ui.setStyle(kClassic);
        UiAccess::paint(ui);
    }
    void setSave(bool on) {
        ui.setEnabled("save", on);
        ui.setEnabled("body", on);
    }
    void setRecent(const std::vector<std::string>& names) {
        std::vector<NodePtr> entries;
        for (const std::string& name : names) entries.push_back(item({}, name, nullptr));
        entries.push_back(submenu({}, "More", item({"deep", nullptr}, "Deep", nullptr)));
        ui.change("recent", std::move(entries));
    }
    void pick(Ui&, const std::string& name) {
        picked = name;
        setRecent({"new.txt"});
    }
    bool panel(float x, float y, float w, float h) {
        UiAccess::paint(ui);
        return has(UiAccess::drawList(ui).rects(), x, y, w, h);
    }
};

static void testSubmenu() {
    SubFixture f;
    click(f.ui, 44, 14);
    CHECK(f.panel(4, 28, 160, 92));
    move(f.ui, 84, 74);
    CHECK(f.panel(164, 56, 160, 92));
    CHECK(f.panel(4, 28, 160, 92));

    click(f.ui, 84, 74);
    CHECK(f.panel(164, 56, 160, 92));

    move(f.ui, 200, 130);
    CHECK(f.panel(324, 112, 160, 36));
    move(f.ui, 340, 130);
    CHECK(f.panel(324, 112, 160, 36));
    move(f.ui, 200, 74);
    CHECK(!f.panel(324, 112, 160, 36));
    CHECK(f.panel(164, 56, 160, 92));

    move(f.ui, 84, 46);
    CHECK(!f.panel(164, 56, 160, 92));

    move(f.ui, 84, 74);
    move(f.ui, 200, 130);
    click(f.ui, 340, 130);
    CHECK(f.deep == 1);
    CHECK(!f.panel(4, 28, 160, 92));

    click(f.ui, 44, 14);
    move(f.ui, 84, 74);
    key(f.ui, Key::Escape);
    CHECK(!f.panel(4, 28, 160, 92));
    click(f.ui, 44, 14);
    CHECK(!f.panel(164, 56, 160, 92));
}

static void testItems() {
    SubFixture f;
    click(f.ui, 44, 14);
    move(f.ui, 84, 74);
    click(f.ui, 200, 102);
    CHECK(f.picked == "b.txt");
    CHECK(!f.panel(4, 28, 160, 92));

    click(f.ui, 44, 14);
    move(f.ui, 84, 74);
    CHECK(f.panel(164, 56, 160, 64));
    UiAccess::handle(f.ui, mouse(EventType::MouseDown, 200, 74));
    move(f.ui, 84, 46);
    move(f.ui, 84, 74);
    UiAccess::handle(f.ui, mouse(EventType::MouseUp, 200, 74));
    UiAccess::paint(f.ui);
    CHECK(f.picked == "b.txt");

    key(f.ui, Key::Escape);
    f.setRecent({});
    click(f.ui, 44, 14);
    move(f.ui, 84, 74);
    CHECK(f.panel(164, 56, 160, 36));
}

static void testCheck() {
    SubFixture f;
    click(f.ui, 124, 14);
    CHECK(!f.panel(96, 42, 10, 8));
    click(f.ui, 120, 46);
    CHECK(f.ui.getChecked("wrap"));
    CHECK(!f.panel(84, 28, 160, 36));
    f.ui.change("wrap", false);
    UiAccess::paint(f.ui);
    CHECK(!UiAccess::needsRedraw(f.ui));
    click(f.ui, 124, 14);
    CHECK(!f.panel(96, 42, 10, 8));
    f.ui.change("wrap", true);
    CHECK(UiAccess::needsRedraw(f.ui));
    CHECK(f.panel(96, 42, 10, 8));
    CHECK(!UiAccess::needsRedraw(f.ui));
}

static void testEnabled() {
    SubFixture f;
    CHECK(!UiAccess::needsRedraw(f.ui));
    click(f.ui, 20, 50);
    CHECK(f.plain == 0);
    move(f.ui, 20, 50);
    UiAccess::paint(f.ui);
    CHECK(colorIs(f.renderer.pixel(20, 50), 60, 64, 72));

    click(f.ui, 44, 14);
    click(f.ui, 84, 102);
    CHECK(f.saves == 0);
    CHECK(f.panel(4, 28, 160, 92));

    f.setSave(true);
    CHECK(UiAccess::needsRedraw(f.ui));
    UiAccess::paint(f.ui);
    CHECK(!UiAccess::needsRedraw(f.ui));
    click(f.ui, 84, 102);
    CHECK(f.saves == 1);
    click(f.ui, 20, 50);
    CHECK(f.plain == 1);
}

static void testNestedEnabled() {
    Window window("menu", 300, 200);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setStyle(kClassic);
    int n = 0;
    ui.add(column({"outer", nullptr}, button({"a", nullptr, nullptr}, "A", nullptr)));
    ui.onClick("a", [&n](Ui&) { ++n; });
    ui.setEnabled("outer", false);
    ui.setEnabled("a", true);
    UiAccess::paint(ui);
    CHECK(!UiAccess::needsRedraw(ui));
    click(ui, 20, 20);
    CHECK(n == 0);
    ui.setEnabled("outer", true);
    CHECK(UiAccess::needsRedraw(ui));
    click(ui, 20, 20);
    CHECK(n == 1);
}

static void testSubmenuEdges() {
    Window window("menu", 300, 120);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setStyle(kClassic);
    ui.add(menuBar({}, menu({}, "A"), menu({}, "B"), menu({}, "C", item({}, "1", nullptr), submenu({}, "Sub", item({}, "x", nullptr), item({}, "y", nullptr)))));
    UiAccess::paint(ui);
    click(ui, 204, 14);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 140, 28, 160, 64));
    move(ui, 200, 74);
    UiAccess::paint(ui);
    CHECK(has(UiAccess::drawList(ui).rects(), 140, 56, 160, 64));

    Window tall("menu", 300, 300);
    Renderer tall_renderer(tall);
    Ui tall_ui(tall, tall_renderer);
    tall_ui.setStyle(kClassic);
    int x = 0;
    tall_ui.add(menuBar({}, menu({}, "A"), menu({}, "B"), menu({}, "C", item({}, "1", nullptr), submenu({}, "Sub", item({"x", nullptr}, "x", nullptr), item({}, "y", nullptr)))));
    tall_ui.onClick("x", [&x](Ui&) { ++x; });
    UiAccess::paint(tall_ui);
    click(tall_ui, 204, 14);
    move(tall_ui, 200, 74);
    UiAccess::paint(tall_ui);
    CHECK(has(UiAccess::drawList(tall_ui).rects(), 140, 88, 160, 64));
    CHECK(has(UiAccess::drawList(tall_ui).rects(), 140, 60, 160, 28));
    move(tall_ui, 200, 80);
    click(tall_ui, 200, 106);
    CHECK(x == 1);
}

static void testAim() {
    SubFixture f;
    f.setSave(true);
    click(f.ui, 44, 14);
    move(f.ui, 84, 74);
    move(f.ui, 110, 90);
    CHECK(UiAccess::aiming(f.ui));
    CHECK(f.panel(164, 56, 160, 92));
    move(f.ui, 140, 100);
    CHECK(UiAccess::aiming(f.ui));
    move(f.ui, 200, 102);
    CHECK(!UiAccess::aiming(f.ui));
    CHECK(f.panel(164, 56, 160, 92));

    move(f.ui, 84, 74);
    move(f.ui, 84, 46);
    CHECK(!UiAccess::aiming(f.ui));
    CHECK(!f.panel(164, 56, 160, 92));

    move(f.ui, 84, 74);
    move(f.ui, 110, 92);
    CHECK(UiAccess::aiming(f.ui));
    UiAccess::stopAiming(f.ui);
    CHECK(!UiAccess::aiming(f.ui));
    CHECK(!f.panel(164, 56, 160, 92));

    move(f.ui, 84, 74);
    move(f.ui, 110, 92);
    click(f.ui, 110, 92);
    CHECK(f.saves == 1);
}

static void press(Ui& ui, Key k, bool ctrl = false, bool shift = false, bool alt = false, bool repeat = false) {
    Event e;
    e.type = EventType::KeyDown;
    e.key = k;
    e.ctrl = ctrl;
    e.shift = shift;
    e.alt = alt;
    e.repeat = repeat;
    UiAccess::handle(ui, e);
}

static void testShortcuts() {
    Window window("menu", 300, 200);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setStyle(kClassic);
    int n = 0, s = 0, f5 = 0, del = 0, odd = 0, minus = 0;
    ui.add(menuBar(
        {},
        menu({}, "File", item({"new", nullptr}, "New", nullptr), item({"save", nullptr}, "Save", nullptr),
             submenu({}, "More", item({"reload", nullptr}, "Reload", nullptr), item({"delete", nullptr}, "Delete", nullptr))),
        menu({"view", nullptr}, "View", checkItem({"wrap", nullptr}, "Wrap", false), item({"smaller", nullptr}, "Smaller", nullptr), item({"odd", nullptr}, "Odd", nullptr), item({"bad", nullptr}, "Bad", nullptr))
    ));
    ui.setShortcut("new", "Ctrl+N");
    ui.setShortcut("save", "ctrl + shift + s");
    ui.setShortcut("reload", "F5");
    ui.setShortcut("delete", "Del");
    ui.setShortcut("wrap", "Alt+W");
    ui.setShortcut("smaller", "Ctrl+-");
    ui.setShortcut("odd", "Hyper+Q");
    ui.setShortcut("bad", "Ctrl+");
    CHECK(ui.getError().find("Hyper+Q") != std::string::npos);
    ui.setEnabled("save", false);
    ui.onClick("new", [&n](Ui&) { ++n; });
    ui.onClick("save", [&s](Ui&) { ++s; });
    ui.onClick("reload", [&f5](Ui&) { ++f5; });
    ui.onClick("delete", [&del](Ui&) { ++del; });
    ui.onClick("smaller", [&minus](Ui&) { ++minus; });
    ui.onClick("odd", [&odd](Ui&) { ++odd; });
    ui.onClick("bad", [&odd](Ui&) { ++odd; });
    UiAccess::paint(ui);
    press(ui, Key::N, true);
    CHECK(n == 1);
    press(ui, Key::N);
    press(ui, Key::N, true, true);
    press(ui, Key::N, true, false, false, true);
    CHECK(n == 1);
    press(ui, Key::S, true, true);
    CHECK(s == 0);
    ui.setEnabled("save", true);
    press(ui, Key::S, true, true);
    CHECK(s == 1);
    press(ui, Key::F5);
    press(ui, Key::Delete);
    press(ui, Key::Minus, true);
    CHECK(f5 == 1 && del == 1 && minus == 1);
    press(ui, Key::W, false, false, true);
    CHECK(ui.getChecked("wrap"));
    ui.setEnabled("view", false);
    press(ui, Key::W, false, false, true);
    CHECK(ui.getChecked("wrap"));
    ui.setEnabled("view", true);
    press(ui, Key::Q);
    press(ui, Key::Q, true);
    press(ui, Key::None, true);
    CHECK(odd == 0);

    click(ui, 44, 14);
    press(ui, Key::N, true);
    CHECK(n == 2);
    UiAccess::paint(ui);
    CHECK(!has(UiAccess::drawList(ui).rects(), 4, 28, 160, 92));
}

static void testFixedEnabled() {
    Window window("menu", 300, 200);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setStyle(kClassic);
    int n = 0, s = 0, v = 0, a = 0, b = 0, c = 0;
    ui.add(menuBar({}, menu({}, "File", item({"new", nullptr}, "New", nullptr), item({"save", nullptr}, "Save", nullptr)), menu({"view", nullptr}, "View", item({"zoom", nullptr}, "Zoom", nullptr))));
    ui.add(column({}, button({"a", nullptr, nullptr}, "A", nullptr), row({"wrap-b", nullptr}, button({"b", nullptr, nullptr}, "B", nullptr)), button({"c", nullptr, nullptr}, "C", nullptr)));
    ui.setShortcut("new", "Ctrl+N");
    ui.setShortcut("save", "Ctrl+S");
    ui.setShortcut("zoom", "Ctrl+Z");
    ui.setEnabled("save", false);
    ui.setEnabled("view", false);
    ui.setEnabled("a", false);
    ui.setEnabled("wrap-b", false);
    ui.setEnabled("c", false);
    ui.onClick("new", [&n](Ui&) { ++n; });
    ui.onClick("save", [&s](Ui&) { ++s; });
    ui.onClick("zoom", [&v](Ui&) { ++v; });
    ui.onClick("a", [&a](Ui&) { ++a; });
    ui.onClick("b", [&b](Ui&) { ++b; });
    ui.onClick("c", [&c](Ui&) { ++c; });
    UiAccess::paint(ui);
    press(ui, Key::N, true);
    press(ui, Key::S, true);
    press(ui, Key::Z, true);
    CHECK(n == 1 && s == 0 && v == 0);
    for (int i = 0; i < 3; ++i) press(ui, Key::Tab);
    press(ui, Key::Space);
    click(ui, 20, 48);
    click(ui, 20, 84);
    CHECK(a == 0 && b == 0 && c == 0);
    ui.setEnabled("c", true);
    UiAccess::paint(ui);
    click(ui, 20, 120);
    CHECK(c == 1);
}

static SDL_Event motion(float x, float y) {
    SDL_Event s{};
    s.type = SDL_EVENT_MOUSE_MOTION;
    s.motion.x = x;
    s.motion.y = y;
    return s;
}

static Uint32 SDLCALL quitLater(void*, SDL_TimerID, Uint32) {
    SDL_Event s{};
    s.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&s);
    return 0;
}

static void testAimTimeout() {
    SubFixture f;
    click(f.ui, 44, 14);
    move(f.ui, 84, 74);
    f.setSave(true);
    SDL_Event s = motion(110, 92);
    CHECK(SDL_PushEvent(&s));
    SDL_AddTimer(900, quitLater, nullptr);
    Font none;
    f.ui.setFont(none);
    f.ui.run();
    CHECK(!UiAccess::aiming(f.ui));
    CHECK(!has(UiAccess::drawList(f.ui).rects(), 164, 56, 160, 92));
    CHECK(has(UiAccess::drawList(f.ui).rects(), 4, 28, 160, 92));
}

static void push(SDL_Event s) { CHECK(SDL_PushEvent(&s)); }

static SDL_Event button(SDL_EventType type, float x, float y) {
    SDL_Event s{};
    s.type = type;
    s.button.button = SDL_BUTTON_LEFT;
    s.button.x = x;
    s.button.y = y;
    return s;
}

static void testRun() {
    Fixture f;
    push(button(SDL_EVENT_MOUSE_BUTTON_DOWN, 44, 14));
    push(button(SDL_EVENT_MOUSE_BUTTON_UP, 44, 14));
    push(button(SDL_EVENT_MOUSE_BUTTON_DOWN, 84, 46));
    push(button(SDL_EVENT_MOUSE_BUTTON_UP, 84, 46));
    SDL_Event quit{};
    quit.type = SDL_EVENT_QUIT;
    push(quit);
    Font none;
    f.ui.setFont(none);
    f.ui.run();
    CHECK(f.news == 1);
    CHECK(UiAccess::closed(f.ui));
}

int main() {
    testLayout();
    testOpenClose();
    testHoverSwitch();
    testItemClick();
    testOutsideClick();
    testEscape();
    testBlocking();
    testRightEdge();
    testOrder();
    testFont();
    testReplace();
    testEmpty();
    testSubmenu();
    testItems();
    testCheck();
    testEnabled();
    testNestedEnabled();
    testSubmenuEdges();
    testAim();
    testAimTimeout();
    testShortcuts();
    testFixedEnabled();
    testRun();
    std::printf(failed ? "%d FAILED\n" : "all checks passed\n", failed);
    return failed != 0;
}
