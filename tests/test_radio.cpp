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

static void key(Ui& ui, Key k, bool shift = false, bool repeat = false) {
    Event e;
    e.type = EventType::KeyDown;
    e.key = k;
    e.shift = shift;
    e.repeat = repeat;
    UiAccess::handle(ui, e);
}

static const RectCommand* find(Ui& ui, float x, float y, float w, float h) {
    UiAccess::paint(ui);
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (r.x == x && r.y == y && r.width == w && r.height == h) return &r;
    return nullptr;
}

static const RectCommand* ringAt(Ui& ui, float x, float y) {
    UiAccess::paint(ui);
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (r.x == x && r.y == y && r.width == 16 && r.height == 16 && r.shape.outlined()) return &r;
    return nullptr;
}

static const RectCommand* ring(Ui& ui, float y) { return ringAt(ui, 12, y); }

static const RectCommand* dot(Ui& ui, float y) { return find(ui, 17, y + 5, 6, 6); }

struct Fixture {
    Window window{"radio", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    int highs = 0;

    Fixture() {
        ui.add(column({}, radio({"quality", nullptr}, {"Low", "Medium", "High"}, 1), radio({"theme", "across"}, {"Light", "Dark"}, 0)));
        CHECK(ui.setStyle(".across{flex-direction:row}"));
        ui.onChange("quality", [this](Ui& self) {
            if (self.getIndex("quality") == 2) ++highs;
        });
        UiAccess::paint(ui);
    }
    int quality() { return ui.getIndex("quality"); }
    int theme() { return ui.getIndex("theme"); }
};

static void testDraw() {
    Fixture f;
    for (float y : {14.f, 50.f, 86.f}) {
        const RectCommand* r = ring(f.ui, y);
        CHECK(r && r->shape.border[0] == 2 && r->shape.border[3] == 2 && r->shape.radius[0] == 8 && r->shape.radius[2] == 8);
        CHECK(r && r->color == (y == 50 ? Color{59, 108, 246, 255} : Color{154, 161, 172, 255}));
    }
    CHECK(!dot(f.ui, 14));
    const RectCommand* d = dot(f.ui, 50);
    CHECK(d && d->shape.radius[0] == 3 && !d->shape.outlined() && d->color == (Color{255, 255, 255, 255}));
    CHECK(!dot(f.ui, 86));
    CHECK(ring(f.ui, 122) && dot(f.ui, 122));
}

static void testClick() {
    Fixture f;
    click(f.ui, 20, 94);
    CHECK(f.quality() == 2 && f.highs == 1);
    CHECK(UiAccess::needsRedraw(f.ui));
    CHECK(dot(f.ui, 86) && !dot(f.ui, 50));
    CHECK(!UiAccess::needsRedraw(f.ui));
    click(f.ui, 20, 22);
    CHECK(f.quality() == 0 && f.highs == 1);
    CHECK(dot(f.ui, 14) && !dot(f.ui, 86));
    const RectCommand* dark = nullptr;
    UiAccess::paint(f.ui);
    for (const RectCommand& r : UiAccess::drawList(f.ui).rects())
        if (r.y == 122 && r.x > 50 && r.width == 16 && r.shape.outlined()) dark = &r;
    CHECK(dark);
    if (dark) click(f.ui, dark->x + 8, 130);
    CHECK(f.theme() == 1 && f.quality() == 0);
    click(f.ui, 380, 280);
    CHECK(f.quality() == 0 && f.theme() == 1);
}

static void testCodeChange() {
    Fixture f;
    f.ui.change("quality", 2);
    CHECK(UiAccess::needsRedraw(f.ui));
    CHECK(dot(f.ui, 86) && !dot(f.ui, 50));
    CHECK(f.highs == 0);
    f.ui.change("quality", 7);
    CHECK(UiAccess::needsRedraw(f.ui));
    CHECK(!dot(f.ui, 14) && !dot(f.ui, 50) && !dot(f.ui, 86));
    f.ui.change("quality", std::vector<std::string>{"One", "Two"});
    f.ui.change("quality", 1);
    CHECK(dot(f.ui, 50) && !ring(f.ui, 122));
}

static void testKeys() {
    Fixture f;
    CHECK(f.ui.setStyle(".across{flex-direction:row} radio:focus::box{outline:2px solid #ff0000}"));
    key(f.ui, Key::Tab);
    const RectCommand* o = find(f.ui, 8, 10, 24, 24);
    CHECK(o && o->color == (Color{255, 0, 0, 255}) && o->shape.border[0] == 2 && o->shape.radius[0] == 12 && o->shape.radius[3] == 12);
    key(f.ui, Key::Space);
    CHECK(f.quality() == 0);
    key(f.ui, Key::Tab);
    key(f.ui, Key::Tab);
    CHECK(find(f.ui, 8, 82, 24, 24) && !find(f.ui, 8, 10, 24, 24));
    key(f.ui, Key::Space, false, true);
    CHECK(f.quality() == 0 && f.highs == 0);
    key(f.ui, Key::Space);
    CHECK(f.quality() == 2 && f.highs == 1);
    key(f.ui, Key::Space);
    CHECK(f.highs == 1);
}

static void testDisabled() {
    Fixture f;
    f.ui.setEnabled("theme", false);
    UiAccess::paint(f.ui);
    click(f.ui, 20, 130);
    CHECK(f.theme() == 0);
    const RectCommand* r = ringAt(f.ui, 12, 122);
    CHECK(r && r->color == (Color{216, 220, 227, 255}));
    CHECK(f.ui.setStyle(".across{flex-direction:row} radio:focus::box{outline:2px solid #ff0000}"));
    for (int i = 0; i < 3; ++i) key(f.ui, Key::Tab);
    CHECK(find(f.ui, 8, 82, 24, 24));
    key(f.ui, Key::Tab);
    CHECK(find(f.ui, 8, 10, 24, 24) && !find(f.ui, 8, 118, 24, 24));
}

static void testCss() {
    Fixture f;
    CHECK(f.ui.setStyle(".across{flex-direction:row} radio{color:#0000ff} radio:checked{color:#ff0000} radio:disabled{color:#00ff00} radio::box{border-color:currentcolor; background:none} "
                        "radio:checked::dot{background:currentcolor} radio:hover::box{background:#101010}"));
    const RectCommand* r = ring(f.ui, 14);
    CHECK(r && r->color == (Color{0, 0, 255, 255}));
    r = ring(f.ui, 50);
    CHECK(r && r->color == (Color{255, 0, 0, 255}));
    const RectCommand* d = dot(f.ui, 50);
    CHECK(d && d->color == (Color{255, 0, 0, 255}));
    f.ui.setEnabled("theme", false);
    r = ring(f.ui, 122);
    CHECK(r && r->color == (Color{0, 255, 0, 255}));
    mouse(f.ui, EventType::MouseMove, 20, 22);
    const RectCommand* fill = find(f.ui, 12, 14, 16, 16);
    CHECK(fill && !fill->shape.outlined() && fill->color == (Color{16, 16, 16, 255}) && fill->shape.radius[0] == 8);

    CHECK(f.ui.setStyle("radio::box{border:none}"));
    CHECK(!ring(f.ui, 14));
    CHECK(f.ui.setStyle("radio::box{border:3px solid #123456}"));
    r = ring(f.ui, 14);
    CHECK(r && r->shape.border[1] == 3 && r->color == (Color{0x12, 0x34, 0x56, 255}));
}

static void testHover() {
    Fixture f;
    mouse(f.ui, EventType::MouseMove, 20, 22);
    bool filled = false;
    UiAccess::paint(f.ui);
    for (const RectCommand& r : UiAccess::drawList(f.ui).rects())
        if (r.x == 12 && r.y == 14 && r.width == 16 && r.shape.outlined() && r.color == (Color{107, 114, 128, 255})) filled = true;
    CHECK(filled);
}

static void testGap() {
    Font font;
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) return;
    Window window("gap", 400, 300);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.add(radio({}, {"Low"}, 0));
    ui.setFont(font, 16);
    UiAccess::paint(ui);
    CHECK(UiAccess::drawList(ui).texts().size() == 1 && UiAccess::drawList(ui).texts()[0].x == 36);
    CHECK(ui.setStyle("radio{gap:6px}"));
    UiAccess::paint(ui);
    CHECK(UiAccess::drawList(ui).texts().size() == 1 && UiAccess::drawList(ui).texts()[0].x == 34);
}

int main() {
    testDraw();
    testClick();
    testCodeChange();
    testKeys();
    testDisabled();
    testCss();
    testHover();
    testGap();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
