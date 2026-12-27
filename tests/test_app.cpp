#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>
#include <cx/gui/ui.hpp>
#include <memory>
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

static SDL_WindowID windowId(const char* title) {
    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    SDL_WindowID id = 0;
    for (int i = 0; windows && i < count; ++i)
        if (std::strcmp(SDL_GetWindowTitle(windows[i]), title) == 0) id = SDL_GetWindowID(windows[i]);
    SDL_free(windows);
    return id;
}

static void pushWindow(SDL_EventType type, SDL_WindowID id) {
    SDL_Event e{};
    e.type = type;
    e.window.windowID = id;
    SDL_PushEvent(&e);
}

static void pushKey(SDL_WindowID id, SDL_Keycode key) {
    for (SDL_EventType type : {SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_UP}) {
        SDL_Event e{};
        e.type = type;
        e.key.windowID = id;
        e.key.key = key;
        e.key.down = type == SDL_EVENT_KEY_DOWN;
        SDL_PushEvent(&e);
    }
}

static void pushClick(SDL_WindowID id, float x, float y) {
    for (SDL_EventType type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
        SDL_Event e{};
        e.type = type;
        e.button.windowID = id;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.clicks = 1;
        e.button.x = x;
        e.button.y = y;
        SDL_PushEvent(&e);
    }
}

struct Mark {
    std::vector<std::string>* out = nullptr;
    std::string name;
    ~Mark() {
        if (out) out->push_back(name);
    }
};

static void mark(Ui& ui, std::vector<std::string>& out, const std::string& name) {
    Mark& m = ui.state<Mark>();
    m.out = &out;
    m.name = name;
}

static void testCloseOne() {
    App app;
    Ui& a = app.open("close-a", 200, 120);
    Ui& b = app.open("close-b", 200, 120);
    CHECK(app.windows() == 2);
    std::vector<std::string> closed;
    mark(a, closed, "a");
    mark(b, closed, "b");
    pushWindow(SDL_EVENT_WINDOW_CLOSE_REQUESTED, windowId("close-a"));
    int ticks = 0;
    std::size_t left = 0;
    b.every(10, [&](Ui& self) {
        if (++ticks < 3) return;
        left = app.windows();
        self.close();
    });
    app.run();
    CHECK(left == 1);
    CHECK((closed == std::vector<std::string>{"a", "b"}));
    CHECK(app.windows() == 0);
    CHECK(windowId("close-a") == 0);
}

static void testOpenFromCallback() {
    App app;
    Ui& main = app.open("open-main", 200, 120);
    int opened = 0;
    std::size_t seen = 0;
    std::vector<std::string> closed;
    main.every(5, [&](Ui&) {
        if (opened == 0) {
            Ui& second = app.open("open-second", 200, 120);
            second.add(label({}, "second"));
            mark(second, closed, "second");
            ++opened;
            return;
        }
        seen = app.windows();
        app.quit();
    });
    app.run();
    CHECK(opened == 1);
    CHECK(seen == 2);
    CHECK((closed == std::vector<std::string>{"second"}));
    CHECK(app.windows() == 0);
}

static void testRouting() {
    App app;
    Ui& a = app.open("route-a", 200, 120);
    Ui& b = app.open("route-b", 200, 120);
    int a_clicks = 0;
    int b_clicks = 0;
    a.add(button({"a", nullptr, nullptr}, "A", nullptr));
    b.add(button({"b", nullptr, nullptr}, "B", nullptr));
    a.onClick("a", [&a_clicks](Ui&) { ++a_clicks; });
    b.onClick("b", [&b_clicks](Ui&) { ++b_clicks; });
    pushKey(windowId("route-b"), SDLK_TAB);
    pushKey(windowId("route-b"), SDLK_SPACE);
    int ticks = 0;
    a.every(10, [&](Ui&) {
        if (++ticks == 3) app.quit();
    });
    app.run();
    CHECK(a_clicks == 0);
    CHECK(b_clicks == 1);
}

static void testQuitEvent() {
    App app;
    Ui& a = app.open("quit-a", 200, 120);
    Ui& b = app.open("quit-b", 200, 120);
    std::vector<std::string> closed;
    mark(a, closed, "a");
    mark(b, closed, "b");
    SDL_Event e{};
    e.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&e);
    app.run();
    CHECK(closed.size() == 2);
    CHECK(app.windows() == 0);
}

static void testParent() {
    App app;
    Ui& main = app.open("parent-main", 300, 200);
    int clicks = 0;
    main.setStyle("button { width: 300px; height: 200px; margin: 0; }");
    main.add(button({"main", nullptr, nullptr}, "Main", nullptr));
    main.onClick("main", [&clicks](Ui&) { ++clicks; });
    Ui& dialog = app.open("parent-dialog", 160, 100, {.parent = &main, .modal = true});
    std::vector<std::string> closed;
    mark(dialog, closed, "dialog");
    int ticks = 0;
    int during = -1;
    main.every(10, [&](Ui& self) {
        ++ticks;
        if (ticks == 1) pushClick(windowId("parent-main"), 100, 100);
        if (ticks == 4) {
            during = clicks;
            self.close();
        }
    });
    app.run();
    CHECK(during == 0);
    CHECK((closed == std::vector<std::string>{"dialog"}));
    CHECK(app.windows() == 0);
}

static void testChildToldFirst() {
    App app;
    Ui& main = app.open("order-main", 200, 120);
    Ui& child = app.open("order-child", 100, 80, {.parent = &main});
    Ui& grandchild = app.open("order-grandchild", 80, 60, {.parent = &child});
    std::vector<std::string> order;
    mark(main, order, "main");
    mark(child, order, "child");
    mark(grandchild, order, "grandchild");
    main.every(5, [](Ui& self) { self.close(); });
    app.run();
    CHECK((order == std::vector<std::string>{"grandchild", "child", "main"}));
}

static void testModalEnds() {
    App app;
    Ui& main = app.open("modal-main", 300, 200);
    int clicks = 0;
    main.setStyle("button { width: 300px; height: 200px; margin: 0; }");
    main.add(button({"main", nullptr, nullptr}, "Main", nullptr));
    main.onClick("main", [&clicks](Ui&) { ++clicks; });
    Ui& dialog = app.open("modal-dialog", 160, 100, {.parent = &main, .modal = true});
    int ticks = 0;
    main.every(10, [&](Ui&) {
        ++ticks;
        if (ticks == 1) dialog.close();
        if (ticks == 3) pushClick(windowId("modal-main"), 100, 100);
        if (ticks == 6) app.quit();
    });
    app.run();
    CHECK(clicks == 1);
}

static void testUiRunUsesApp() {
    App app;
    Ui& a = app.open("run-a", 200, 120);
    Ui& b = app.open("run-b", 200, 120);
    int b_ticks = 0;
    b.every(5, [&](Ui&) { ++b_ticks; });
    int a_ticks = 0;
    a.every(10, [&](Ui&) {
        if (++a_ticks == 4) app.quit();
    });
    a.run();
    CHECK(b_ticks > 0);
    CHECK(app.windows() == 0);
}

static void testCloseInsideClose() {
    App app;
    Ui& a = app.open("chain-a", 200, 120);
    Ui& b = app.open("chain-b", 200, 120);
    std::vector<std::string> closed;
    mark(b, closed, "b");
    a.onClose("window", [&b](Ui& self) {
        b.close();
        self.close();
    });
    pushWindow(SDL_EVENT_WINDOW_CLOSE_REQUESTED, windowId("chain-a"));
    app.run();
    CHECK((closed == std::vector<std::string>{"b"}));
    CHECK(app.windows() == 0);
}

static void testStateFreedOnClose() {
    App app;
    Ui& main = app.open("state-main", 200, 120);
    Ui& doc = app.open("state-doc", 200, 120);
    doc.add(column({}, textarea({}, "", "hello"), input({}, "", "hello"), label({}, "hello"), list({}, {"a", "b"}, 0)));
    std::vector<std::string> closed;
    mark(doc, closed, "doc");
    int ticks = 0;
    std::size_t before = 1;
    main.every(10, [&](Ui&) {
        ++ticks;
        if (ticks == 2) {
            before = closed.size();
            doc.close();
        }
        if (ticks == 4) app.quit();
    });
    app.run();
    CHECK(before == 0 && (closed == std::vector<std::string>{"doc"}));
    CHECK(ticks == 4);
}

static void testSingleWindowClose() {
    Window window("single", 200, 120);
    Renderer renderer(window);
    Ui ui(window, renderer);
    bool told = false;
    ui.onClose("window", [&told](Ui& self) {
        told = true;
        self.close();
    });
    pushWindow(SDL_EVENT_WINDOW_CLOSE_REQUESTED, windowId("single"));
    ui.run();
    CHECK(told);
    CHECK(detail::UiAccess::closed(ui));
}

static void testBadDriver() {
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "no_such_driver", SDL_HINT_OVERRIDE);
    {
        App app;
        Ui& ui = app.open("bad", 100, 100);
        bool told = false;
        ui.onClose("window", [&told](Ui&) { told = true; });
        CHECK(!app.error().empty());
        CHECK(app.windows() == 0);
        app.run();
        CHECK(!told);
    }
    SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
}

int main() {
    testCloseOne();
    testOpenFromCallback();
    testRouting();
    testQuitEvent();
    testParent();
    testChildToldFirst();
    testModalEnds();
    testUiRunUsesApp();
    testCloseInsideClose();
    testStateFreedOnClose();
    testSingleWindowClose();
    testBadDriver();
    if (failed == 0) std::printf("all app tests passed\n");
    return failed == 0 ? 0 : 1;
}
