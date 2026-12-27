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

static const Color kAccent{59, 108, 246, 255};

static const RectCommand* find(Ui& ui, float x, float y, float w, float h) {
    UiAccess::paint(ui);
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (!r.is_shadow && std::abs(r.x - x) < 0.5f && std::abs(r.y - y) < 0.5f && std::abs(r.width - w) < 0.5f && std::abs(r.height - h) < 0.5f) return &r;
    return nullptr;
}

static const TextCommand* text(Ui& ui, const std::string& s) {
    UiAccess::paint(ui);
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text == s) return &t;
    return nullptr;
}



static Font font;

struct Fixture {
    Window window{"dialog", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    int removed = 0;
    int closes = 0;
    int behind = 0;

    Fixture() {
        ui.setFont(font, 16);
        ui.add(column({}, button({"open", nullptr, nullptr}, "Open", nullptr), button({"behind", nullptr, nullptr}, "Behind", nullptr),
                      dialog({"ask", nullptr}, "Delete 2 files",
                             column({}, input({"name", nullptr}, "Name", "x"),
                                    row({}, button({"cancel", nullptr, nullptr}, "Cancel", nullptr), button({"delete", nullptr, nullptr}, "Delete", nullptr), button({"more", nullptr, nullptr}, "More", nullptr)),
                                    dialog({"sure", nullptr}, "Sure?", button({"yes", nullptr, nullptr}, "Yes", nullptr))))));
        ui.onClick("open", [](Ui& self) { self.setVisible("ask", true); });
        ui.onClick("behind", [this](Ui&) { ++behind; });
        ui.onClick("cancel", [](Ui& self) { self.setVisible("ask", false); });
        ui.onClick("delete", [this](Ui& self) {
            ++removed;
            self.setVisible("ask", false);
        });
        ui.onClick("more", [](Ui& self) { self.setVisible("sure", true); });
        ui.onClick("yes", [](Ui& self) { self.setVisible("sure", false); });
        ui.onClose("ask", [this](Ui& self) {
            ++closes;
            self.setVisible("ask", false);
        });
        ui.onClose("sure", [](Ui& self) { self.setVisible("sure", false); });
        CHECK(ui.setStyle("window{padding:0} column{gap:0}"));
        UiAccess::paint(ui);
    }
    bool ask() { return text(ui, ui.getText("ask")) != nullptr; }
    bool more() { return text(ui, "Sure?") != nullptr; }
};

static bool ringAround(Ui& ui, float x, float y) {
    UiAccess::paint(ui);
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (std::abs(r.x - x) < 0.5f && std::abs(r.y - y) < 0.5f && r.shape.border[0] == 2 && r.color == kAccent) return true;
    return false;
}

static const RectCommand* box(Ui& ui) {
    UiAccess::paint(ui);
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (!r.is_shadow && r.color == (Color{255, 255, 255, 255}) && r.shape.radius[0] == 8) return &r;
    return nullptr;
}

static bool caret(Ui& ui) {
    UiAccess::paint(ui);
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (r.width == 1.5f && r.color == (Color{31, 35, 40, 255})) return true;
    return false;
}

static void testOpen() {
    Fixture f;
    CHECK(!box(f.ui) && !text(f.ui, "Delete 2 files"));
    click(f.ui, 20, 14);
    CHECK(f.ask());
    const RectCommand* back = find(f.ui, 0, 0, 400, 300);
    CHECK(back && back->color == (Color{0, 0, 0, 89}));
    const RectCommand* b = box(f.ui);
    CHECK(b && std::abs(b->x - std::round((400 - b->width) / 2)) < 0.5f && std::abs(b->y - std::round((300 - b->height) / 2)) < 0.5f);
    const TextCommand* title = text(f.ui, "Delete 2 files");
    CHECK(title && b && title->x == b->x + 20);
    CHECK(caret(f.ui) && !ringAround(f.ui, -4, -4));
    click(f.ui, 20, 40);
    click(f.ui, 5, 5);
    CHECK(f.behind == 0 && f.ask() && caret(f.ui));
    f.ui.change("ask", "Delete 5 files");
    CHECK(UiAccess::needsRedraw(f.ui) && text(f.ui, "Delete 5 files"));
    const TextCommand* cancel = text(f.ui, "Cancel");
    CHECK(cancel);
    if (cancel) click(f.ui, cancel->x + 5, cancel->y + 5);
    CHECK(!box(f.ui) && !f.ask() && f.closes == 0);
    click(f.ui, 20, 40);
    CHECK(f.behind == 1);
}

static void testKeys() {
    Fixture f;
    key(f.ui, Key::Tab);
    key(f.ui, Key::Space);
    CHECK(f.ask() && caret(f.ui));
    const RectCommand* b = box(f.ui);
    float bx = b ? b->x : 0;
    float by = b ? b->y : 0;
    float cx = b ? b->x + b->width - 20 - 24 : 0;
    key(f.ui, Key::Tab);
    key(f.ui, Key::Tab);
    key(f.ui, Key::Tab);
    key(f.ui, Key::Tab);
    CHECK(ringAround(f.ui, cx - 3, by + 20 - 3));
    key(f.ui, Key::Tab);
    CHECK(caret(f.ui));
    key(f.ui, Key::Tab, true);
    CHECK(ringAround(f.ui, cx - 3, by + 20 - 3));
    key(f.ui, Key::Tab, true);
    key(f.ui, Key::Enter);
    CHECK(f.more() && f.ask());
    (void)bx;
    key(f.ui, Key::Escape);
    CHECK(!f.more() && f.ask() && f.closes == 0);
    CHECK(text(f.ui, "More") && !text(f.ui, "Sure?"));
    key(f.ui, Key::Enter);
    CHECK(f.more());
    key(f.ui, Key::Escape);
    key(f.ui, Key::Escape);
    CHECK(!f.ask() && f.closes == 1 && ringAround(f.ui, -4, -4));
    key(f.ui, Key::Tab);
    key(f.ui, Key::Space);
    CHECK(f.behind == 1);
}

static void testClose() {
    Fixture f;
    click(f.ui, 20, 14);
    const RectCommand* b = box(f.ui);
    CHECK(b);
    if (!b) return;
    float x = b->x + b->width - 20 - 12;
    float y = b->y + 20 + 12;
    mouse(f.ui, EventType::MouseMove, x, y);
    const RectCommand* hover = find(f.ui, x - 12, y - 12, 24, 24);
    CHECK(hover && hover->color == (Color{241, 243, 245, 255}));
    click(f.ui, x, y);
    CHECK(!box(f.ui) && !f.ask() && f.closes == 1);
    click(f.ui, 20, 14);
    const TextCommand* del = text(f.ui, "Delete");
    CHECK(del);
    if (del) click(f.ui, del->x + 5, del->y + 5);
    UiAccess::paint(f.ui);
    CHECK(!f.ask() && f.removed == 1 && f.closes == 1);
}

static void testNested() {
    Fixture f;
    click(f.ui, 20, 14);
    const TextCommand* more = text(f.ui, "More");
    CHECK(more);
    if (!more) return;
    click(f.ui, more->x + 5, more->y + 5);
    CHECK(f.more());
    int backs = 0;
    for (const RectCommand& r : UiAccess::drawList(f.ui).rects()) backs += r.color == (Color{0, 0, 0, 89}) && r.width == 400 ? 1 : 0;
    CHECK(backs == 2);
    const TextCommand* cancel = text(f.ui, "Cancel");
    if (cancel) click(f.ui, cancel->x + 5, cancel->y + 5);
    CHECK(f.ask() && f.more());
    const TextCommand* yes = text(f.ui, "Yes");
    CHECK(yes);
    if (yes) click(f.ui, yes->x + 5, yes->y + 5);
    CHECK(f.ask() && !f.more() && f.closes == 0);
    f.ui.setVisible("sure", true);
    UiAccess::paint(f.ui);
    f.ui.setVisible("ask", false);
    UiAccess::paint(f.ui);
    CHECK(!text(f.ui, "Sure?") && !text(f.ui, "Cancel") && f.closes == 0);
    f.ui.setVisible("ask", true);
    UiAccess::paint(f.ui);
    CHECK(text(f.ui, "Sure?"));
}

static void testStyle() {
    Fixture f;
    CHECK(f.ui.setStyle("window{padding:0} column{gap:0} dialog{width:300px; height:200px; padding:10px; border-radius:0; background:#101010} dialog::backdrop{background:#ff0000} "
                        "dialog::title{color:#00ff00; margin:0} dialog::close{display:none} dialog::body{background:#0000ff; padding:6px}"));
    f.ui.setVisible("ask", true);
    UiAccess::paint(f.ui);
    const RectCommand* b = find(f.ui, 50, 50, 300, 200);
    CHECK(b && b->color == (Color{16, 16, 16, 255}));
    CHECK(find(f.ui, 0, 0, 400, 300) && find(f.ui, 0, 0, 400, 300)->color == (Color{255, 0, 0, 255}));
    const TextCommand* title = text(f.ui, "Delete 2 files");
    CHECK(title && title->x == 60 && title->color == (Color{0, 255, 0, 255}));
    const RectCommand* body = nullptr;
    for (const RectCommand& r : UiAccess::drawList(f.ui).rects())
        if (r.color == (Color{0, 0, 255, 255})) body = &r;
    CHECK(body && body->x == 60 && body->width == 280 && std::abs(body->y + body->height - 240) < 0.5f);
    const TextCommand* name = text(f.ui, "x");
    CHECK(name && body && std::abs(name->x - (body->x + 6 + 8)) < 0.5f);
    for (int i = 0; i < 4; ++i) key(f.ui, Key::Tab);
    CHECK(caret(f.ui));
    CHECK(f.ui.setStyle("window{padding:0} column{gap:0} dialog::close{mark-shape:dash; width:30px; height:30px; padding:4px}"));
    UiAccess::paint(f.ui);
    bool icon = false;
    for (const RectCommand& r : UiAccess::drawList(f.ui).rects()) icon = icon || (r.width == 22 && r.height == 22);
    CHECK(icon);
}

static void testCode() {
    Fixture f;
    f.ui.setVisible("ask", true);
    CHECK(UiAccess::needsRedraw(f.ui));
    UiAccess::paint(f.ui);
    CHECK(box(f.ui) && caret(f.ui));
    f.ui.setVisible("ask", false);
    CHECK(UiAccess::needsRedraw(f.ui));
    UiAccess::paint(f.ui);
    CHECK(!box(f.ui) && f.closes == 0 && !caret(f.ui));
    Window window("start", 400, 300);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setFont(font, 16);
    ui.add(column({}, label({}, "page"), dialog({"only", nullptr}, nullptr, button({"button", nullptr, nullptr}, "Only", nullptr))));
    ui.setVisible("only", true);
    ui.onClick("button", [](Ui& self) { self.setVisible("only", false); });
    UiAccess::paint(ui);
    CHECK(text(ui, "Only") && !text(ui, "Delete"));
    key(ui, Key::Space);
    CHECK(!text(ui, "Only"));
}

static void testPopups() {
    Window window("popups", 400, 300);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setFont(font, 16);
    ui.add(column({}, dropdown({"outer", nullptr}, {"alpha", "beta"}, 0), dialog({"pick", nullptr}, "Pick", dropdown({"inner", nullptr}, {"xray", "yankee"}, 0))));
    auto open = [&ui] { return text(ui, "Pick") != nullptr; };
    CHECK(ui.setStyle("window{padding:0} column{gap:0}"));
    UiAccess::paint(ui);
    click(ui, 20, 14);
    CHECK(text(ui, "beta"));
    ui.setVisible("pick", true);
    UiAccess::paint(ui);
    CHECK(!text(ui, "beta") && text(ui, "xray"));
    key(ui, Key::Down);
    CHECK(text(ui, "yankee"));
    key(ui, Key::Escape);
    CHECK(open() && !text(ui, "yankee"));
    key(ui, Key::Down);
    key(ui, Key::Down);
    key(ui, Key::Enter);
    UiAccess::paint(ui);
    CHECK(ui.getIndex("inner") == 1 && open() && text(ui, "yankee"));
    key(ui, Key::Escape);
    UiAccess::paint(ui);
    CHECK(!open() && ui.getIndex("outer") == 0);
}

int main() {
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::printf("no font, skipped\n");
        return 77;
    }
    testOpen();
    testKeys();
    testClose();
    testNested();
    testStyle();
    testCode();
    testPopups();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
