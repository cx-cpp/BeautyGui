#include <SDL3/SDL.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cx/gui/ui.hpp>
#include <limits>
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

static bool near(double a, double b) { return std::fabs(a - b) < 0.01; }

static void mouse(Ui& ui, EventType type, float x, float y) {
    Event e;
    e.type = type;
    e.x = x;
    e.y = y;
    e.button = MouseButton::Left;
    UiAccess::handle(ui, e);
}

static void key(Ui& ui, Key k, bool shift = false) {
    Event e;
    e.type = EventType::KeyDown;
    e.key = k;
    e.shift = shift;
    UiAccess::handle(ui, e);
}

static const RectCommand* box(const Ui& ui, float x, float y, float width, float height) {
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (near(r.x, x) && near(r.y, y) && near(r.width, width) && near(r.height, height)) return &r;
    return nullptr;
}

static const char* const kSheet =
    "window { padding: 20px; gap: 20px; } slider { width: 114px; height: 6px; background: #101010; accent-color: #ff0000; } slider::track { height: auto; } slider::thumb { width: 14px; height: 14px; border: none; background: #00ff00; }"
    "progress { width: 200px; height: 10px; background: #202020; accent-color: #0000ff; }";

struct Fixture {
    Window window{"slider", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    int changes = 0;

    Fixture() {
        ui.add(slider({"volume", nullptr}, 0.0, 100.0, 50.0));
        ui.add(slider({"whole", nullptr}, 0, 10, 3));
        ui.add(progress({"at", nullptr}, 0, 200));
        ui.onChange("volume", [this](Ui&) { ++changes; });
        ui.change("at", 50);
        CHECK(ui.setStyle(kSheet));
        UiAccess::paint(ui);
    }
    double volume() { return ui.getNumber("volume"); }
    double whole() { return ui.getNumber("whole"); }
};

static void testMouse() {
    Fixture f;
    const RectCommand* track = box(f.ui, 20, 20, 114, 6);
    CHECK(track && track->color == (Color{16, 16, 16, 255}));
    const RectCommand* fill = box(f.ui, 20, 20, 57, 6);
    CHECK(fill && fill->color == (Color{255, 0, 0, 255}));
    const RectCommand* handle = box(f.ui, 70, 16, 14, 14);
    CHECK(handle && handle->color == (Color{0, 255, 0, 255}));

    mouse(f.ui, EventType::MouseDown, 27 + 80, 17);
    CHECK(near(f.volume(), 80));
    CHECK(f.changes == 1);
    CHECK(UiAccess::needsRedraw(f.ui));
    mouse(f.ui, EventType::MouseMove, 27 + 30, 200);
    CHECK(near(f.volume(), 30));
    mouse(f.ui, EventType::MouseMove, -500, 17);
    CHECK(f.volume() == 0);
    mouse(f.ui, EventType::MouseMove, 900, 17);
    CHECK(f.volume() == 100);
    CHECK(f.changes == 4);
    mouse(f.ui, EventType::MouseMove, 950, 17);
    CHECK(f.changes == 4);
    mouse(f.ui, EventType::MouseUp, 950, 17);
    mouse(f.ui, EventType::MouseMove, 27, 17);
    CHECK(f.volume() == 100);
    mouse(f.ui, EventType::MouseDown, 60, 36);
    mouse(f.ui, EventType::MouseUp, 60, 36);
    CHECK(f.volume() == 100);

    mouse(f.ui, EventType::MouseDown, 27 + 46, 49);
    CHECK(f.whole() == 5);
    mouse(f.ui, EventType::MouseUp, 27 + 46, 49);
    f.ui.setEnabled("whole", false);
    UiAccess::paint(f.ui);
    mouse(f.ui, EventType::MouseDown, 27, 49);
    mouse(f.ui, EventType::MouseUp, 27, 49);
    CHECK(f.whole() == 5);
}

static void testKeys() {
    Fixture f;
    key(f.ui, Key::Tab);
    key(f.ui, Key::Right);
    CHECK(near(f.volume(), 55));
    key(f.ui, Key::Left);
    key(f.ui, Key::Down);
    CHECK(near(f.volume(), 45));
    key(f.ui, Key::End);
    key(f.ui, Key::Up);
    CHECK(f.volume() == 100);
    key(f.ui, Key::Home);
    CHECK(f.volume() == 0);
    key(f.ui, Key::Tab);
    key(f.ui, Key::Right);
    CHECK(f.whole() == 4);
    key(f.ui, Key::Tab, true);
    key(f.ui, Key::Right);
    CHECK(near(f.volume(), 5));
    SDL_Window** windows = SDL_GetWindows(nullptr);
    CHECK(windows && !SDL_TextInputActive(windows[0]));
    SDL_free(windows);
}

static void testValues() {
    Fixture f;
    CHECK(!UiAccess::needsRedraw(f.ui));
    const RectCommand* fill = box(f.ui, 20, 72, 50, 10);
    CHECK(fill && fill->color == (Color{0, 0, 255, 255}));
    f.ui.change("at", 100);
    CHECK(UiAccess::needsRedraw(f.ui));
    UiAccess::paint(f.ui);
    CHECK(box(f.ui, 20, 72, 100, 10));
    f.ui.change("at", 1000);
    UiAccess::paint(f.ui);
    CHECK(box(f.ui, 20, 72, 200, 10) && f.ui.getNumber("at") == 200);
    f.ui.change("at", 2000);
    CHECK(!UiAccess::needsRedraw(f.ui));
    f.ui.change("volume", -5.0);
    UiAccess::paint(f.ui);
    CHECK(box(f.ui, 20, 16, 14, 14));
}

static void testFlex() {
    Window window("flex", 300, 100);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.add(row({}, slider({"value", nullptr}, -10, 10, 0), progress({"bar", nullptr}, -10, 10)));
    ui.change("bar", 0);
    CHECK(ui.setStyle("window { padding: 0; align-items: stretch; } row { gap: 0; } slider, progress { flex: 1; height: 8px; border-radius: 0; background: #010203; }"));
    UiAccess::paint(ui);
    const RectCommand* first = box(ui, 0, 0, 150, 8);
    CHECK(first && !first->shape.rounded());
    CHECK(box(ui, 150, 0, 150, 8));
    CHECK(box(ui, 150, 0, 75, 8));
    mouse(ui, EventType::MouseDown, 0, 4);
    CHECK(ui.getNumber("value") == -10);
}

static void testEvery() {
    Window window("every", 200, 100);
    Renderer renderer(window);
    Ui ui(window, renderer);
    int fast = 0;
    int slow = 0;
    int added = 0;
    ui.add(progress({"fast", nullptr}, 0, 10));
    ui.every(20, [&](Ui& self) {
        if (++fast == 1)
            for (int i = 0; i < 20; ++i) self.every(10, [&added](Ui&) { ++added; });
        self.change("fast", fast);
        if (fast == 10) self.close();
    });
    ui.every(100000, [&slow](Ui&) { ++slow; });
    auto start = std::chrono::steady_clock::now();
    ui.run();
    double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    CHECK(fast == 10);
    CHECK(slow == 0);
    CHECK(added > 20);
    CHECK(took >= 195);
}

int main() {
    testMouse();
    testKeys();
    testValues();
    testFlex();
    testEvery();
    std::printf(failed ? "%d checks failed\n" : "ok\n", failed);
    return failed != 0;
}
