#include <cmath>
#include <cstdio>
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

using namespace cx::gui;
using namespace cx::gui::detail;

static bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

static void mouse(Ui& ui, EventType type, float x, float y) {
    Event e;
    e.type = type;
    e.x = x;
    e.y = y;
    e.button = MouseButton::Left;
    UiAccess::handle(ui, e);
}

static const RectCommand* find(const Ui& ui, float x, float y, float w, float h) {
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (!r.is_shadow && near(r.x, x) && near(r.y, y) && near(r.width, w) && near(r.height, h)) return &r;
    return nullptr;
}

static const RectCommand* filled(const Ui& ui, float x, float y, float w, float h) {
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (!r.is_shadow && !r.shape.outlined() && near(r.x, x) && near(r.y, y) && near(r.width, w) && near(r.height, h)) return &r;
    return nullptr;
}

static const RectCommand* colored(const Ui& ui, Color c) {
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (!r.is_shadow && r.color == c) return &r;
    return nullptr;
}

static const TextCommand* text(const Ui& ui, const std::string& s) {
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text == s) return &t;
    return nullptr;
}

static Font font;

struct Page {
    Window window{"parts", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    double now = 0;

    Page(NodePtr node, const std::string& css, bool text = true) {
        UiAccess::setClock(ui, [this] { return now; });
        if (text) ui.setFont(font, 16);
        ui.add(std::move(node));
        if (!ui.setStyle(css)) {
            std::printf("FAILED style: %s\n", ui.getError().c_str());
            ++failed;
        }
        UiAccess::paint(ui);
    }
};

static const Color kAccent{59, 108, 246, 255};
static const Color kWhite{255, 255, 255, 255};

static void testParser() {
    Window window("parser", 200, 100);
    Renderer renderer(window);
    Ui ui(window, renderer);
    for (const char* good : {"radio:checked::dot{all:unset}", "::thumb{width:1px}", "scrollbar:hover::thumb{width:1px}", "checkbox::box{background:AccentColor}",
                             "radio::box{border:2px solid currentColor; outline-color:accentcolor}", ".x::label{color:currentcolor}", "column radio:focus::box{width:1px}",
                             "textarea > scrollbar{width:2px}", "dropdown::arrow{color:accentcolor}", "slider::track, progress::fill{all:initial}"}) {
        CHECK(ui.setStyle(good));
        if (!ui.getError().empty()) std::printf("  %s -> %s\n", good, ui.getError().c_str());
    }
    for (const char* bad : {"radio::thumb{width:1px}", "radio::nope{width:1px}", "radio::dot .x{width:1px}", "radio::dot::box{width:1px}", "radio{all:nope}",
                            "progress::thumb{width:1px}", "checkbox::dot{width:1px}", "combo::box{width:1px}"})
        CHECK(!ui.setStyle(bad));
    CHECK(!ui.setStyle("radio::dot .x{width:1px}") && ui.getError().find("must come last") != std::string::npos);
    CHECK(!ui.setStyle("radio::thumb{width:1px}") && ui.getError().find("has no part") != std::string::npos);
}

static void testDefaults() {
    Page p(column({}, checkbox({}, "a", true), checkbox({}, "b", false)), "window{padding:0} column{gap:0}");
    const RectCommand* box = filled(p.ui, 4, 6, 16, 16);
    CHECK(box && box->color == kAccent && near(box->shape.radius[0], 4));
    const RectCommand* mark = filled(p.ui, 7, 10, 10, 8);
    CHECK(mark && mark->color == kWhite);
    const RectCommand* idle = filled(p.ui, 4, 34, 16, 16);
    CHECK(idle && idle->color == kWhite && !filled(p.ui, 7, 38, 10, 8));
    bool gray = false;
    for (const RectCommand& r : UiAccess::drawList(p.ui).rects())
        if (near(r.x, 4) && near(r.y, 34) && r.shape.outlined() && r.color == (Color{154, 161, 172, 255})) gray = true;
    CHECK(gray);
    const TextCommand* a = text(p.ui, "a");
    CHECK(a && near(a->x, 28));
}

static void testRadio() {
    Page p(column({}, radio({"r", nullptr}, {"one", "two"}, 0)),
           "window{padding:0} column{gap:0} radiogroup{gap:0} radio::box{width:30px; height:30px; border:3px solid #ff0000; border-radius:6px; background:#102030} "
           "radio::dot{width:12px; height:12px; border-radius:2px} radio:checked::dot{background:#00ff00} radio::label{color:#0000ff; margin-left:5px}");
    const RectCommand* fill = filled(p.ui, 4, 0, 30, 30);
    CHECK(fill && fill->color == (Color{16, 32, 48, 255}) && near(fill->shape.radius[0], 6));
    const RectCommand* ring = find(p.ui, 4, 0, 30, 30);
    bool red = false;
    for (const RectCommand& r : UiAccess::drawList(p.ui).rects())
        if (near(r.x, 4) && near(r.y, 0) && r.shape.border[0] == 3 && r.color == (Color{255, 0, 0, 255})) red = true;
    CHECK(ring && red);
    const RectCommand* dot = filled(p.ui, 13, 9, 12, 12);
    CHECK(dot && dot->color == (Color{0, 255, 0, 255}) && near(dot->shape.radius[0], 2));
    CHECK(!filled(p.ui, 13, 39, 12, 12));
    const TextCommand* one = text(p.ui, "one");
    CHECK(one && near(one->x, 47) && one->color == (Color{0, 0, 255, 255}));
    const TextCommand* two = text(p.ui, "two");
    CHECK(two && near(two->y - one->y, 30));
    mouse(p.ui, EventType::MouseDown, 60, 45);
    mouse(p.ui, EventType::MouseUp, 60, 45);
    CHECK(p.ui.getIndex("r") == 1);
    UiAccess::paint(p.ui);
    CHECK(filled(p.ui, 13, 39, 12, 12) && !filled(p.ui, 13, 9, 12, 12));
}

static void testUnset() {
    Page p(column({}, radio({}, {"one"}, 0)), "window{padding:0} radio::box, radio::dot{all:unset}");
    CHECK(!find(p.ui, 4, 4, 20, 20) && !find(p.ui, 9, 9, 10, 10));
    const TextCommand* one = text(p.ui, "one");
    CHECK(one && near(one->x, 4));
    CHECK(p.ui.setStyle("window{padding:0} radio::box{all:unset; width:16px; height:16px; background:#ff0000} radio:checked::dot{all:unset}"));
    UiAccess::paint(p.ui);
    CHECK(filled(p.ui, 4, 6, 16, 16) && colored(p.ui, Color{255, 0, 0, 255}));
    one = text(p.ui, "one");
    CHECK(one && near(one->x, 28));
    CHECK(p.ui.setStyle("window{padding:0} radio::box{display:none}"));
    UiAccess::paint(p.ui);
    one = text(p.ui, "one");
    CHECK(one && near(one->x, 4) && !find(p.ui, 9, 9, 10, 10));
    CHECK(p.ui.setStyle("window{padding:0} radio::label{display:none}"));
    UiAccess::paint(p.ui);
    CHECK(!text(p.ui, "one") && find(p.ui, 4, 0, 16, 16));
}

static void testColors() {
    Page p(column({}, checkbox({}, "c", true), radio({}, {"r"}, 0)),
           "window{padding:0; accent-color:#ff0000} column{gap:0} checkbox{color:#00ff00} checkbox::box, checkbox:checked::box{border:2px solid currentcolor; background:none} "
           "checkbox:checked::mark{color:accentcolor} "
           ":root{--dot:#123456} radio:checked::dot{background:var(--dot)} radio::box{border-color:accentcolor}");
    const RectCommand* mark = filled(p.ui, 7, 10, 10, 8);
    CHECK(mark && !filled(p.ui, 4, 6, 16, 16));
    CHECK(p.renderer.pixel(10, 15).r > 200 && p.renderer.pixel(10, 15).g < 80 && p.renderer.pixel(12, 11).g > 200);
    bool green = false;
    for (const RectCommand& r : UiAccess::drawList(p.ui).rects())
        if (near(r.x, 4) && near(r.y, 6) && r.shape.border[0] == 2 && r.color == (Color{0, 255, 0, 255})) green = true;
    CHECK(green);
    const RectCommand* dot = filled(p.ui, 9, 39, 6, 6);
    CHECK(dot && dot->color == (Color{0x12, 0x34, 0x56, 255}));
    bool ring = false;
    for (const RectCommand& r : UiAccess::drawList(p.ui).rects())
        if (near(r.x, 4) && near(r.y, 34) && r.shape.outlined() && r.color == (Color{255, 0, 0, 255})) ring = true;
    CHECK(ring);
}

static void testSlider() {
    Page p(column({}, slider({"s", nullptr}, 0, 100, 50), progress({"done", nullptr}, 0, 100)),
           "window{padding:0} column{gap:10px} slider{width:100px; height:20px} slider::track{height:4px; background:#111111; border-radius:0} slider::fill{background:#222222} "
           "slider::thumb{width:10px; height:16px; border-radius:0; background:#333333} slider:hover::thumb{background:#444444} "
           "progress{width:200px; height:10px} progress::track{background:#010101; padding:2px} progress::fill{background:#020202}");
    p.ui.change("done", 25.0);
    UiAccess::paint(p.ui);
    const RectCommand* track = filled(p.ui, 0, 8, 100, 4);
    CHECK(track && track->color == (Color{17, 17, 17, 255}));
    const RectCommand* fill = filled(p.ui, 0, 8, 50, 4);
    CHECK(fill && fill->color == (Color{34, 34, 34, 255}));
    const RectCommand* thumb = filled(p.ui, 45, 2, 10, 16);
    CHECK(thumb && thumb->color == (Color{51, 51, 51, 255}));
    CHECK(filled(p.ui, 0, 30, 200, 10) && colored(p.ui, Color{1, 1, 1, 255}));
    const RectCommand* done_fill = filled(p.ui, 2, 32, 49, 6);
    CHECK(done_fill && done_fill->color == (Color{2, 2, 2, 255}));
    mouse(p.ui, EventType::MouseMove, 50, 10);
    UiAccess::paint(p.ui);
    thumb = filled(p.ui, 45, 2, 10, 16);
    CHECK(thumb && thumb->color == (Color{68, 68, 68, 255}));
    mouse(p.ui, EventType::MouseDown, 5 + 72, 10);
    mouse(p.ui, EventType::MouseUp, 5 + 72, 10);
    CHECK(near(static_cast<float>(p.ui.getNumber("s")), 80));
    CHECK(p.ui.setStyle("window{padding:0} slider{width:100px} slider::thumb{background:#808080} slider:hover::thumb{background:#909090}"));
    mouse(p.ui, EventType::MouseMove, 300, 200);
    UiAccess::paint(p.ui);
    CHECK(colored(p.ui, Color{128, 128, 128, 255}));
    mouse(p.ui, EventType::MouseMove, 50, 3);
    UiAccess::paint(p.ui);
    CHECK(!colored(p.ui, Color{128, 128, 128, 255}) && colored(p.ui, Color{144, 144, 144, 255}));
}

static void testThumbTransition() {
    Page p(column({}, slider({}, 0, 100, 0)), "window{padding:0} slider{width:100px} slider::thumb{background:#000000; transition:background 1000ms linear} slider:hover::thumb{background:#ffffff}");
    mouse(p.ui, EventType::MouseMove, 7, 3);
    UiAccess::paint(p.ui);
    p.now = 500;
    UiAccess::paint(p.ui);
    const RectCommand* thumb = filled(p.ui, 0, 0, 16, 16);
    CHECK(thumb && std::abs(thumb->color.r - 128) <= 2);
    CHECK(UiAccess::animating(p.ui));
    p.now = 1200;
    UiAccess::paint(p.ui);
    thumb = filled(p.ui, 0, 0, 16, 16);
    CHECK(thumb && thumb->color == (Color{255, 255, 255, 255}));
}

static void testCombo() {
    Page p(column({}, dropdown({}, {"Alpha", "Beta"}, 0)), "window{padding:0} dropdown{background:#050505} dropdown::arrow{width:11px; height:6px; color:#ff00ff}");
    const RectCommand* back = colored(p.ui, Color{5, 5, 5, 255});
    CHECK(back);
    float wide = back ? back->width : 0;
    CHECK(back && filled(p.ui, std::round(back->x + back->width - 12 - 11), 11, 11, 6));
    CHECK(p.ui.setStyle("window{padding:0} dropdown{background:#050505} dropdown::arrow{display:none}"));
    UiAccess::paint(p.ui);
    back = colored(p.ui, Color{5, 5, 5, 255});
    CHECK(back && near(wide - back->width, 19));
    CHECK(p.ui.setStyle("window{padding:0} dropdown{background:#050505} dropdown::arrow{width:9px; height:5px; background:#00ff00; padding:2px; border-radius:3px}"));
    UiAccess::paint(p.ui);
    const RectCommand* arrow = colored(p.ui, Color{0, 255, 0, 255});
    CHECK(arrow && near(arrow->width, 9) && near(arrow->height, 5) && near(arrow->shape.radius[0], 3));
    bool inner = false;
    for (const RectCommand& r : UiAccess::drawList(p.ui).rects())
        if (arrow && near(r.x, arrow->x + 2) && near(r.y, arrow->y + 2) && near(r.width, 5) && near(r.height, 1)) inner = true;
    CHECK(inner);
}

static void testScroll() {
    Page p(column({nullptr, "box"}, button({}, "a", nullptr), button({}, "b", nullptr), button({}, "c", nullptr)),
           "window{padding:0} column{gap:0} .box{width:168px; height:50px; overflow-y:auto} scrollbar{width:6px; margin-left:2px; background:#0a0a0a} scrollbar::thumb{background:#0b0b0b; border-radius:3px} "
           "scrollbar:hover::thumb{background:#0c0c0c} scrollbar:active::thumb{background:#0e0e0e}",
           false);
    const RectCommand* track = filled(p.ui, 162, 0, 6, 50);
    CHECK(track && track->color == (Color{10, 10, 10, 255}));
    const RectCommand* thumb = colored(p.ui, Color{11, 11, 11, 255});
    CHECK(thumb && near(thumb->x, 162) && near(thumb->width, 6) && near(thumb->shape.radius[0], 3) && near(thumb->y, 0));
    mouse(p.ui, EventType::MouseMove, 164, 10);
    UiAccess::paint(p.ui);
    CHECK(colored(p.ui, Color{12, 12, 12, 255}));
    mouse(p.ui, EventType::MouseDown, 164, 10);
    mouse(p.ui, EventType::MouseMove, 164, 40);
    UiAccess::paint(p.ui);
    thumb = colored(p.ui, Color{14, 14, 14, 255});
    CHECK(thumb && thumb->y > 0);
    mouse(p.ui, EventType::MouseUp, 164, 40);
    CHECK(p.ui.setStyle("window{padding:0} column{gap:0} scrollbar{display:none}"));
    UiAccess::paint(p.ui);
    const RectCommand* first = colored(p.ui, Color{246, 247, 249, 255});
    CHECK(first && near(first->x, 0) && near(first->width, 160) && !find(p.ui, 162, 0, 6, 50));
}

static void testTextarea() {
    Page p(column({}, textarea({}, "", "1\n2\n3\n4\n5\n6\n7\n8")), "window{padding:0} textarea{height:44px} textarea > scrollbar{width:6px} scrollbar::thumb{background:#0d0d0d}");
    const RectCommand* thumb = colored(p.ui, Color{13, 13, 13, 255});
    CHECK(thumb && near(thumb->width, 6));
    CHECK(p.ui.setStyle("window{padding:0; scrollbar-color:#c80000 #0000c8}"));
    UiAccess::paint(p.ui);
    thumb = colored(p.ui, Color{200, 0, 0, 255});
    CHECK(thumb && near(thumb->width, 5) && !colored(p.ui, Color{0, 0, 200, 255}));
}

static int pixels(const Renderer& renderer, Color c, int x0 = 0, int y0 = 0, int x1 = 400, int y1 = 300) {
    int n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            Color p = renderer.pixel(x, y);
            if (std::abs(p.r - c.r) < 40 && std::abs(p.g - c.g) < 40 && std::abs(p.b - c.b) < 40) ++n;
        }
    return n;
}

static void move(Ui& ui, float x, float y) { mouse(ui, EventType::MouseMove, x, y); }

static void click(Ui& ui, float x, float y, int clicks = 1) {
    Event e;
    e.x = x;
    e.y = y;
    e.button = MouseButton::Left;
    e.clicks = clicks;
    e.type = EventType::MouseDown;
    UiAccess::handle(ui, e);
    e.type = EventType::MouseUp;
    UiAccess::handle(ui, e);
}

static bool red(const Renderer& r, int x, int y) {
    Color c = r.pixel(x, y);
    return c.r > 200 && c.g < 80 && c.b < 80;
}

static void testMarks() {
    const std::string base = "window{padding:0} checkbox:checked::box{background:#ffffff} checkbox:checked::mark{color:#ff0000; ";
    Page p(column({}, checkbox({}, "a", true)), base + "}");
    CHECK(red(p.renderer, 15, 10) && red(p.renderer, 10, 17) && !red(p.renderer, 12, 13));
    CHECK(p.ui.setStyle(base + "mark-shape:dash}"));
    UiAccess::paint(p.ui);
    CHECK(red(p.renderer, 12, 13) && red(p.renderer, 12, 14) && !red(p.renderer, 12, 12) && !red(p.renderer, 15, 10));
    CHECK(p.ui.setStyle(base + "mark-shape:dash; stroke-width:4px}"));
    UiAccess::paint(p.ui);
    CHECK(red(p.renderer, 12, 12) && red(p.renderer, 12, 15) && !red(p.renderer, 12, 11));
    CHECK(p.ui.setStyle(base + "mark-shape:dot}"));
    UiAccess::paint(p.ui);
    CHECK(red(p.renderer, 12, 14) && red(p.renderer, 8, 14) && !red(p.renderer, 7, 10) && !red(p.renderer, 16, 17));
    CHECK(p.ui.setStyle(base + "mark-shape:none}"));
    UiAccess::paint(p.ui);
    CHECK(pixels(p.renderer, Color{255, 0, 0, 255}) == 0 && !filled(p.ui, 7, 10, 10, 8));
    CHECK(p.ui.setStyle(base + "width:14px; height:12px}"));
    UiAccess::paint(p.ui);
    CHECK(filled(p.ui, 5, 8, 14, 12));
    for (const char* bad : {"checkbox::mark{mark-shape:star}", "checkbox::mark{stroke-width:red}", "checkbox::mark{mark-shape:}"}) CHECK(!p.ui.setStyle(bad));
    CHECK(p.ui.setStyle("checkbox::mark{mark-shape:chevron-right; stroke-width:1.5px} option::mark{mark-shape:triangle}"));
}

static void testText() {
    Page p(column({}, input({}, "hint", "hello")), "window{padding:0} input{width:200px} input::caret{width:4px; background:#ff0000} input::selection{background:#00ff00; color:#0000ff}");
    click(p.ui, 20, 14);
    UiAccess::paint(p.ui);
    const RectCommand* caret = colored(p.ui, Color{255, 0, 0, 255});
    CHECK(caret && near(caret->width, 4) && near(caret->height, 18));
    CHECK(!text(p.ui, "hint"));
    CHECK(!colored(p.ui, Color{0, 255, 0, 255}));
    click(p.ui, 20, 14, 2);
    UiAccess::paint(p.ui);
    const RectCommand* pick = colored(p.ui, Color{0, 255, 0, 255});
    CHECK(pick && near(pick->x, 8) && pick->width > 20);
    bool blue = false;
    for (const TextCommand& t : UiAccess::drawList(p.ui).texts())
        if (t.text == "hello" && t.color == (Color{0, 0, 255, 255})) blue = true;
    CHECK(blue);
    CHECK(!text(p.ui, "hint"));
    CHECK(p.ui.setStyle("window{padding:0} input{width:200px} input::caret{display:none}"));
    UiAccess::paint(p.ui);
    CHECK(!colored(p.ui, Color{255, 0, 0, 255}) && colored(p.ui, Color{207, 220, 253, 255}));
    CHECK(p.ui.setStyle("window{padding:0} input{width:200px; color:#123456}"));
    click(p.ui, 20, 14);
    UiAccess::paint(p.ui);
    caret = colored(p.ui, Color{0x12, 0x34, 0x56, 255});
    CHECK(caret && near(caret->width, 1.5f));
}

static void testTitle() {
    Window window("title", 400, 300);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.add(titleBar({}));
    CHECK(ui.setStyle("titlebar::close{background:#00ff00; width:50px; color:#ff0000} titlebar::minimize{display:none} titlebar::close:hover{background:#0000ff}"));
    UiAccess::paint(ui);
    const RectCommand* close = colored(ui, Color{0, 255, 0, 255});
    CHECK(close && near(close->x, 350) && near(close->width, 50));
    CHECK(find(ui, 325, 12, 10, 10) && !find(ui, 285, 17, 10, 1));
    CHECK(red(renderer, 375, 17));
    mouse(ui, EventType::MouseMove, 375, 17);
    UiAccess::paint(ui);
    CHECK(colored(ui, Color{0, 0, 255, 255}) && !colored(ui, Color{0, 255, 0, 255}));
    CHECK(ui.setStyle(""));
    UiAccess::paint(ui);
    close = colored(ui, Color{196, 43, 28, 255});
    CHECK(close && near(close->x, 360) && near(close->width, 40));
    CHECK(renderer.pixel(376, 13).g > 200 && renderer.pixel(379, 16).g > 200 && renderer.pixel(372, 16).g < 80);
}

static void testMenuParts() {
    Window window("menu", 400, 300);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setFont(font, 16);
    ui.add(menuBar({}, menu({}, "File", item({"new", nullptr}, "New", nullptr), separator(), submenu({}, "More", item({}, "x", nullptr)))));
    ui.setShortcut("new", "Ctrl+N");
    CHECK(ui.setStyle("menu::popup{background:#010203; border-radius:0} item::shortcut{color:#ff0000} item::arrow{color:#00ff00} separator{color:#0000ff}"));
    UiAccess::paint(ui);
    click(ui, 20, 14);
    UiAccess::paint(ui);
    const RectCommand* popup = colored(ui, Color{1, 2, 3, 255});
    CHECK(popup && near(popup->x, 4) && near(popup->y, 30) && near(popup->shape.radius[0], 0));
    const TextCommand* key = text(ui, "Ctrl+N");
    CHECK(key && key->color == (Color{255, 0, 0, 255}));
    const RectCommand* line = colored(ui, Color{0, 0, 255, 255});
    CHECK(line && near(line->height, 1));
    CHECK(pixels(renderer, Color{0, 255, 0, 255}) > 4);
    CHECK(ui.setStyle("item::arrow{display:none} separator{display:none}"));
    UiAccess::paint(ui);
    CHECK(!colored(ui, Color{227, 230, 235, 255}) || !filled(ui, 17, 67, 112, 1));
    CHECK(pixels(renderer, Color{107, 114, 128, 255}, 100, 70, 140, 100) == 0);
}

static void testComboPopup() {
    Page p(column({}, dropdown({}, {"Alpha", "Beta"}, 0)), "window{padding:0} dropdown::popup{background:#010203} option:checked::mark{color:#ff0000}");
    click(p.ui, 20, 14);
    move(p.ui, 20, 80);
    UiAccess::paint(p.ui);
    const RectCommand* popup = colored(p.ui, Color{1, 2, 3, 255});
    CHECK(popup && near(popup->y, 32) && near(popup->shape.radius[0], 8));
    CHECK(colored(p.ui, Color{238, 242, 254, 255}) && colored(p.ui, kAccent));
    CHECK(pixels(p.renderer, Color{255, 0, 0, 255}) > 4);
    CHECK(p.ui.setStyle("window{padding:0} option::mark{mark-shape:none} option:checked{background:#00ff00}"));
    UiAccess::paint(p.ui);
    CHECK(pixels(p.renderer, Color{59, 108, 246, 255}, 60, 40, 80, 60) == 0 && colored(p.ui, Color{0, 255, 0, 255}));
}

int main() {
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::printf("no font, skipped\n");
        return 77;
    }
    testParser();
    testDefaults();
    testRadio();
    testUnset();
    testColors();
    testSlider();
    testThumbTransition();
    testCombo();
    testScroll();
    testTextarea();
    testMarks();
    testText();
    testTitle();
    testMenuParts();
    testComboPopup();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
