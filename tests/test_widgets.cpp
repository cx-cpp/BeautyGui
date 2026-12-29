#include <SDL3/SDL.h>

#include <cstdio>
#include <cx/gui/ui.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>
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

static Font font;

namespace cx::gui {
struct FrameProbe {
    using Part = Window::FramePart;
    static Part at(Ui& ui, float x, float y) { return ui.framePart(x, y); }
    static SDL_Window* native(Window& window) { return static_cast<SDL_Window*>(window.nativeHandle()); }
    static bool changed(Ui& ui) { return ui.changed(); }
};
}  // namespace cx::gui


static void send(Ui& ui, EventType type, float x = 0, float y = 0) {
    Event e;
    e.type = type;
    e.x = x;
    e.y = y;
    e.button = MouseButton::Left;
    UiAccess::handle(ui, e);
}

static void typeText(Ui& ui, const std::string& text) {
    Event e;
    e.type = EventType::Text;
    e.text = text;
    UiAccess::handle(ui, e);
}

static void press(Ui& ui, Key k, bool ctrl = false, bool shift = false) {
    Event e;
    e.type = EventType::KeyDown;
    e.key = k;
    e.ctrl = ctrl;
    e.shift = shift;
    UiAccess::handle(ui, e);
}

static const TextCommand* findText(Ui& ui, const std::string& s) {
    UiAccess::paint(ui);
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text == s) return &t;
    return nullptr;
}

static void clickText(Ui& ui, const std::string& s) {
    const TextCommand* t = findText(ui, s);
    CHECK(t);
    if (!t) return;
    float x = t->x + 2;
    float y = t->y + 4;
    send(ui, EventType::MouseDown, x, y);
    send(ui, EventType::MouseUp, x, y);
}

static std::vector<const TextCommand*> textsWith(Ui& ui, const std::string& part) {
    UiAccess::paint(ui);
    std::vector<const TextCommand*> out;
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text.find(part) != std::string::npos) out.push_back(&t);
    return out;
}

static std::string rows(int count) { return "textarea{height:" + std::to_string(static_cast<int>(std::ceil(font.lineHeight(16) * count)) + 12) + "px}"; }

static void testHandleAfterClose() {
    TextArea kept;
    CHECK(!kept);
    {
        Window window("gone", 300, 200);
        Renderer renderer(window);
        Ui ui(window, renderer);
        ui.add(textarea({"box", nullptr}, "x", "abc"));
        kept = ui.findTextarea("box");
        CHECK(kept && kept.canUndo() == false);
    }
    CHECK(!kept);
    kept.replace("ignored");
    CHECK(kept.getSelection().empty() && kept.getLineCount() == 0);
}

static void testDuplicateIds() {
    Window window("dupe", 300, 200);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.add(column({}, button({"x", nullptr, nullptr}, "A", nullptr), button({"x", nullptr, nullptr}, "B", nullptr)));
    ui.setEnabled("x", false);
    CHECK(ui.getError().find("the id 'x' is used by more than one widget") != std::string::npos);
}

static void notepad(Ui& ui) {
    ui.add(menuBar({}, menu({}, "File", item({"save", nullptr}, "Save", nullptr), item({"open", nullptr}, "Open", nullptr))));
    ui.add(column({}, textarea({"editor", nullptr}, "Type here", ""), input({"name", nullptr}, "Name", "")));
}

static void testAppOpenBuild() {
    App app;
    int built = 0;
    Ui& first = app.open("build-a", 300, 200, [&](Ui& ui) {
        ++built;
        notepad(ui);
    });
    CHECK(built == 1 && first.findTextarea("editor"));
    CHECK(&first.app() == &app);
    Ui& second = first.app().open("build-b", 300, 200, {.resizable = false}, notepad);
    CHECK(second.findTextarea("editor") && first.findTextarea("editor"));
    second.change("editor", "two");
    CHECK(first.getText("editor").empty() && second.getText("editor") == "two");
    first.every(5, [&app](Ui&) { app.quit(); });
    app.run();
    Window window("alone", 200, 100);
    Renderer renderer(window);
    Ui alone(window, renderer);
    bool threw = false;
    try {
        alone.app();
    } catch (const std::logic_error&) {
        threw = true;
    }
    CHECK(threw);
}

static void testOpenNew() {
    App app;
    int built = 0;
    std::vector<Ui*> made;
    Ui& first = app.open("again", 320, 200, {.resizable = false}, [&](Ui& ui) {
        ++built;
        made.push_back(&ui);
        ui.add(textarea({"editor", nullptr}, "Text", ""));
    });
    Ui& plain = app.open("plain", 300, 180);
    CHECK(first.openNew());
    CHECK(built == 2 && app.windows() == 3);
    Ui& second = *made.back();
    CHECK(&second != &first && second.findTextarea("editor"));
    std::string a = first.getWindowState();
    std::string b = second.getWindowState();
    int ax = 0, ay = 0, aw = 0, ah = 0, bx = 0, by = 0, bw = 0, bh = 0, m = 0;
    CHECK(std::sscanf(a.c_str(), "%d %d %d %d %d", &ax, &ay, &aw, &ah, &m) == 5);
    CHECK(std::sscanf(b.c_str(), "%d %d %d %d %d", &bx, &by, &bw, &bh, &m) == 5);
    CHECK(aw == 320 && ah == 200 && bw == 320 && bh == 200);
    CHECK(second.openNew() && built == 3 && app.windows() == 4);
    CHECK(plain.openNew() && built == 3 && app.windows() == 5);
    first.every(5, [&app](Ui&) { app.quit(); });
    app.run();
    Window window("single", 200, 100);
    Renderer renderer(window);
    Ui alone(window, renderer);
    CHECK(!alone.openNew());
}

static Component testMenubar(std::vector<std::string>& ran) {
    return Component(
        [] {
            return menuBar({}, menu({}, "File", item({"new-window", nullptr}, "New Window", nullptr), item({"close", nullptr}, "Close", nullptr)));
        },
        [&ran](Ui& ui) {
            ran.push_back("behave");
            ui.onClick("new-window", [](Ui& self) { self.openNew(); });
            ui.onClick("close", [](Ui& self) { self.close(); });
        }
    );
}

static void testComponents() {
    std::vector<std::string> ran;
    {
        App app;
        Ui& first = app.open("parts-a", 300, 200);
        app.add(testMenubar(ran));
        app.add(Component([] { return statusBar({}, label({}, "Ready")); }));
        app.add(Component([] { return label({"body", nullptr}, "Body"); }));
        CHECK(ran.size() == 1);
        CHECK(first.getText("body") == "Body");
        CHECK(first.openNew());
        CHECK(ran.size() == 2 && app.windows() == 2);
        Ui& child = app.open("parts-child", 200, 100, {.parent = &first});
        CHECK(ran.size() == 2 && child.getText("body").empty());
        first.every(5, [&app](Ui&) { app.quit(); });
        app.run();
    }
    {
        App app;
        int built = 0;
        app.add(Component([] { return menuBar({}, menu({}, "File", item({"close", nullptr}, "Close", nullptr))); }, [&built](Ui& ui) {
            ++built;
            int count = 0;
            SDL_Window** windows = SDL_GetWindows(&count);
            CHECK(count == 1 && std::string(SDL_GetWindowTitle(windows[0])) == "cx_gui_test_widgets");
            int w = 0, h = 0;
            SDL_GetWindowSize(windows[0], &w, &h);
            CHECK(w == 960 && h == 640);
            SDL_free(windows);
            ui.every(5, [](Ui& self) { self.close(); });
        }));
        CHECK(app.windows() == 0);
        app.run();
        CHECK(built == 1 && app.windows() == 0);
    }
}

static void testAppSettings() {
    {
        std::FILE* f = std::fopen("app_style_test.css", "w");
        std::fputs("button { background: #ff0000; }", f);
        std::fclose(f);
        App notepad("Notepad", 400, 300);
        CHECK(notepad.watchStyle("app_style_test.css"));
        int opened = 0;
        notepad.add(Component([] { return button({}, "Go", nullptr); }, [&](Ui& ui) {
            ++opened;
            CHECK(ui.getError().empty());
            if (opened == 1) {
                int count = 0;
                SDL_Window** windows = SDL_GetWindows(&count);
                CHECK(count == 1 && std::string(SDL_GetWindowTitle(windows[0])) == "Notepad");
                int w = 0, h = 0;
                SDL_GetWindowSize(windows[0], &w, &h);
                CHECK(w == 400 && h == 300);
                SDL_free(windows);
                ui.openNew();
                ui.every(5, [&notepad](Ui&) { notepad.quit(); });
            }
        }));
        notepad.run();
        CHECK(opened == 2);
        std::remove("app_style_test.css");
    }
    {
        App app;
        Ui& ui = app.open("styled", 200, 100);
        CHECK(!app.loadStyle("no_such_style.css"));
        CHECK(app.styleError().find("no_such_style.css") != std::string::npos);
        CHECK(ui.getError().find("no_such_style.css") != std::string::npos);
    }
}

static void testShownAfterFirstFrame() {
    Window window{"shown", 300, 200};
    SDL_Window* native = FrameProbe::native(window);
    CHECK(native && (SDL_GetWindowFlags(native) & SDL_WINDOW_HIDDEN));
    Renderer renderer{window};
    {
        Ui ui{window, renderer};
        ui.setFont(font, 16);
        ui.add(titleBar({}, label({}, "Title")));
        CHECK(SDL_GetWindowFlags(native) & SDL_WINDOW_HIDDEN);
        UiAccess::paint(ui);
        CHECK(!(SDL_GetWindowFlags(native) & SDL_WINDOW_HIDDEN));
    }
    CHECK(SDL_GetWindowFlags(native) & SDL_WINDOW_HIDDEN);
    Ui plain{window, renderer};
    plain.setFont(font, 16);
    plain.add(label({}, "Body"));
    UiAccess::paint(plain);
    CHECK(!(SDL_GetWindowFlags(native) & SDL_WINDOW_HIDDEN));
}

static void testEditCommands() {
    Window window{"edit", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(menuBar({}, menu({}, "Edit", item({"undo", nullptr}, "Undo", nullptr), item({"redo", nullptr}, "Redo", nullptr), item({"cut", nullptr}, "Cut", nullptr),
                            item({"copy", nullptr}, "Copy", nullptr), item({"paste", nullptr}, "Paste", nullptr), item({"all", nullptr}, "Select All", nullptr))));
    int changes = 0;
    ui.add(column({}, textarea({"box", nullptr}, "", "hello"), input({"line", nullptr}, "", "")));
    ui.onChange("box", [&changes](Ui&) { ++changes; });
    TextArea box = ui.findTextarea("box");
    ui.onClick("undo", [](Ui& self) { self.findTextarea("box").undo(); });
    ui.onClick("redo", [](Ui& self) { self.findTextarea("box").redo(); });
    ui.onClick("cut", [](Ui& self) { self.findTextarea("box").cut(); });
    ui.onClick("copy", [](Ui& self) { self.findTextarea("box").copy(); });
    ui.onClick("paste", [](Ui& self) { self.findTextarea("box").paste(); });
    ui.onClick("all", [](Ui& self) { self.findTextarea("box").selectAll(); });
    auto menuItem = [&](const std::string& name) {
        clickText(ui, "Edit");
        clickText(ui, name);
    };
    auto text = [&ui] { return ui.getText("box"); };
    clickText(ui, "hello");
    press(ui, Key::End);
    CHECK(changes == 0);
    menuItem("Select All");
    menuItem("Copy");
    typeText(ui, "x");
    CHECK(text() == "x" && changes == 1);
    menuItem("Undo");
    CHECK(text() == "hello" && changes == 2);
    typeText(ui, "y");
    CHECK(text() == "y");
    menuItem("Undo");
    menuItem("Redo");
    CHECK(text() == "y" && changes == 5);
    menuItem("Paste");
    CHECK(text() == "yhello" && changes == 6);
    menuItem("Undo");
    CHECK(text() == "y");
    menuItem("Select All");
    menuItem("Cut");
    CHECK(text().empty() && changes == 8);
    menuItem("Paste");
    menuItem("Paste");
    CHECK(text() == "yy");
    press(ui, Key::Z, true);
    CHECK(text() == "y");
    Input line = ui.findInput("line");
    ui.change("line", "abc");
    line.selectAll();
    line.cut();
    CHECK(ui.getText("line").empty());
    line.paste();
    line.paste();
    CHECK(ui.getText("line") == "abcabc");
    line.undo();
    CHECK(ui.getText("line") == "abc");
    line.redo();
    CHECK(ui.getText("line") == "abcabc");
    TextArea empty;
    empty.undo();
    empty.paste();
    Input none;
    none.copy();
    CHECK(box);
}

static void testEditState() {
    Window window{"edit-state", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int changes = 0;
    ui.add(column({}, textarea({"box", nullptr}, "", "hello world")));
    ui.onChange("box", [&changes](Ui&) { ++changes; });
    TextArea box = ui.findTextarea("box");
    CHECK(box.getSelection().empty() && !box.canUndo() && !box.canRedo());
    clickText(ui, "hello world");
    press(ui, Key::End);
    press(ui, Key::Left, true, true);
    CHECK(box.getSelection() == "world");
    box.replace("");
    CHECK(ui.getText("box") == "hello " && box.getSelection().empty() && box.canUndo() && changes == 1);
    box.undo();
    CHECK(ui.getText("box") == "hello world" && box.canRedo() && changes == 2);
    CHECK(box.getSelection() == "world");
    ui.change("box", "other");
    CHECK(!box.canUndo() && !box.canRedo());
    TextArea empty;
    CHECK(empty.getSelection().empty() && !empty.canUndo() && !empty.canRedo());
}

static void testFind() {
    Window window{"find", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    CHECK(ui.setStyle(rows(3)));
    int changes = 0;
    std::string text = "안녕 hello\nHello 세계\n";
    for (int i = 0; i < 30; ++i) text += "line\n";
    text += "안녕 끝 HELLO";
    ui.add(column({}, textarea({"box", nullptr}, "", text), input({"line", nullptr}, "", "abc ABC abc")));
    ui.onChange("box", [&changes](Ui&) { ++changes; });
    TextArea box = ui.findTextarea("box");
    UiAccess::paint(ui);
    auto selected = [&box] { return box.getSelection(); };
    CHECK(box.find("hello", {}) && selected() == "hello");
    CHECK(box.find("hello", {}) && selected() == "Hello");
    CHECK(box.find("hello", {}) && selected() == "HELLO");
    CHECK(findText(ui, "안녕 끝 HELLO"));
    CHECK(box.find("hello", {}) && selected() == "hello");
    CHECK(!box.find("hello", {.matchCase = true, .wrap = false}));
    CHECK(selected() == "hello");
    CHECK(box.find("Hello", {.matchCase = true}) && selected() == "Hello");
    CHECK(!box.find("Hello", {.matchCase = true, .wrap = false}) && selected() == "Hello");
    CHECK(box.find("안녕", {}) && selected() == "안녕");
    CHECK(findText(ui, "안녕 끝 HELLO"));
    CHECK(box.find("안녕", {.backward = true}) && selected() == "안녕");
    CHECK(!findText(ui, "안녕 끝 HELLO") && findText(ui, "안녕 hello"));
    CHECK(!box.find("안녕", {.backward = true, .wrap = false}));
    CHECK(box.find("안녕", {.backward = true}) && findText(ui, "안녕 끝 HELLO"));
    CHECK(!box.find("없음", {}) && !box.find("", {}) && !box.canUndo() && changes == 0);
    CHECK(!box.find(std::string("\x95"), {}));
    Input line = ui.findInput("line");
    CHECK(line.find("ABC", {.matchCase = true}) && line.find("abc", {}) && line.find("abc", {}));
    line.replace("");
    CHECK(ui.getText("line") == " ABC abc");
    TextArea empty;
    CHECK(!empty.find("a", {}));
}

static void testReplace() {
    Window window{"replace", 600, 400};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int changes = 0;
    ui.add(column({}, textarea({"box", nullptr}, "", "Cat cat CAT 고양이 cat"),
                  row({"replace-row", nullptr}, label({}, "Replace row"), button({"hidden-button", nullptr, nullptr}, "Hidden button", nullptr)), input({"line", nullptr}, "", "one"),
                  label({}, "Last")));
    ui.setVisible("replace-row", false);
    ui.onChange("box", [&changes](Ui&) { ++changes; });
    TextArea box = ui.findTextarea("box");
    auto text = [&ui] { return ui.getText("box"); };
    CHECK(box.find("cat", {}));
    box.replace("dog");
    CHECK(text() == "dog cat CAT 고양이 cat" && box.getSelection().empty() && changes == 1);
    box.undo();
    CHECK(text() == "Cat cat CAT 고양이 cat");
    CHECK(box.replaceAll("cat", "개", {.matchCase = true}) == 2);
    CHECK(text() == "Cat 개 CAT 고양이 개" && changes == 3);
    box.undo();
    CHECK(text() == "Cat cat CAT 고양이 cat" && changes == 4);
    CHECK(box.replaceAll("CAT", "x", {}) == 4 && text() == "x x x 고양이 x");
    CHECK(box.replaceAll("고양이", "", {}) == 1 && text() == "x x x  x");
    int before = changes;
    CHECK(box.replaceAll("none", "y", {}) == 0 && box.replaceAll("", "y", {}) == 0 && changes == before);
    ui.change("box", "aaaa");
    CHECK(box.replaceAll("aa", "b", {}) == 2 && text() == "bb");
    Input line = ui.findInput("line");
    line.selectAll();
    line.replace("two\nlines");
    CHECK(ui.getText("line").find('\n') == std::string::npos && ui.getText("line") != "one");
    TextArea empty;
    empty.replace("x");
    CHECK(empty.replaceAll("a", "b", {}) == 0);
    const TextCommand* last = findText(ui, "Last");
    float hidden_y = last ? last->y : 0;
    CHECK(!findText(ui, "Replace row"));
    ui.setVisible("replace-row", true);
    CHECK(FrameProbe::changed(ui));
    const TextCommand* shown = findText(ui, "Replace row");
    last = findText(ui, "Last");
    CHECK(shown && last && last->y > hidden_y + 10);
    clickText(ui, "Hidden button");
    press(ui, Key::Tab);
    ui.setVisible("replace-row", false);
    CHECK(!findText(ui, "Replace row") && !findText(ui, "Hidden button"));
    std::vector<std::string> clicked;
    ui.onClick("hidden-button", [&clicked](Ui&) { clicked.push_back("clicked"); });
    clickText(ui, "Last");
    for (int i = 0; i < 6; ++i) press(ui, Key::Tab);
    press(ui, Key::Space);
    CHECK(clicked.empty());
}

static void testGetSetText() {
    Window window{"set-text", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int changes = 0;
    ui.add(column({}, textarea({"box", nullptr}, "", "first")));
    ui.onChange("box", [&changes](Ui&) { ++changes; });
    TextArea box = ui.findTextarea("box");
    CHECK(box.getText() == "first");
    box.setText("second\nline");
    CHECK(box.getText() == "second\nline" && ui.getText("box") == "second\nline" && changes == 1 && box.canUndo());
    CHECK(findText(ui, "second") && !findText(ui, "first"));
    box.undo();
    CHECK(box.getText() == "first" && changes == 2);
    box.redo();
    CHECK(box.getText() == "second\nline");
    box.setText("second\nline");
    CHECK(changes == 3);
    box.setText("");
    CHECK(box.getText().empty() && changes == 4);
    box.setText("again");
    CHECK(box.getText() == "again" && changes == 5);
    TextArea empty;
    empty.setText("x");
    CHECK(empty.getText().empty());
}

static void testSaved() {
    Window window{"saved", 500, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    std::vector<NodePtr> docs;
    docs.push_back(textarea({"first", nullptr}, "", "x"));
    docs.push_back(textarea({"second", nullptr}, "", ""));
    ui.add(column({}, pages({"docs", nullptr}, std::move(docs), 0)));
    std::vector<int> changed;
    ui.onChange("docs", [&changed](Ui& self) { changed.push_back(self.getIndex("docs")); });
    TextArea box = ui.findTextarea("first");
    CHECK(!box.getModified());
    ui.setFocus("first");
    press(ui, Key::End);
    typeText(ui, "a");
    typeText(ui, "a");
    CHECK(box.getModified());
    box.setSaved();
    CHECK(!box.getModified());
    typeText(ui, "a");
    typeText(ui, "a");
    CHECK(box.getModified() && box.getText() == "xaaaa");
    for (int i = 0; i < 2; ++i) press(ui, Key::Backspace);
    CHECK(box.getText() == "xaa" && !box.getModified());
    press(ui, Key::Backspace);
    CHECK(box.getText() == "xa" && box.getModified());
    box.undo();
    CHECK(box.getText() == "xaaaa" && box.getModified());
    box.undo();
    CHECK(box.getText() == "x" && box.getModified());
    box.redo();
    CHECK(box.getText() == "xaaaa" && box.getModified());
    box.setText("xaa");
    CHECK(!box.getModified());
    box.undo();
    CHECK(box.getModified());
    box.redo();
    CHECK(!box.getModified());
    std::size_t before = changed.size();
    press(ui, Key::Backspace);
    box.undo();
    box.redo();
    press(ui, Key::Z, true);
    press(ui, Key::Y, true);
    press(ui, Key::Home);
    press(ui, Key::Delete);
    box.replace("q");
    CHECK(changed.size() == before + 7);
    for (std::size_t i = before; i < changed.size(); ++i) CHECK(changed[i] == 0);
    box.setText("fresh");
    CHECK(!box.getModified() && box.canUndo());
    box.setText("fresh");
    CHECK(!box.getModified());
    typeText(ui, "!");
    box.setText("fresh!");
    CHECK(!box.getModified());
    ui.change("docs", 1);
    TextArea other = ui.findTextarea("second");
    ui.setFocus("second");
    typeText(ui, "b");
    press(ui, Key::Backspace);
    CHECK(other.getText().empty() && !other.getModified() && !box.getModified());
    other.undo();
    CHECK(other.getText() == "b" && other.getModified());
    other.undo();
    CHECK(other.getText().empty() && !other.getModified());
    TextArea empty;
    empty.setSaved();
    CHECK(!empty.getModified());
}

static void testBackdrop() {
    Window window{"backdrop", 300, 200};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(column({}, label({nullptr, nullptr}, "x")));
    CHECK(ui.setStyle("window { backdrop: mica; background: transparent; }"));
    UiAccess::paint(ui);
    CHECK(ui.setStyle("window { backdrop: acrylic; background: transparent; }"));
    UiAccess::paint(ui);
    CHECK(ui.setStyle("window { backdrop: none; }"));
    CHECK(!ui.setStyle("window { backdrop: glass; }"));
    CHECK(ui.getError().find("backdrop") != std::string::npos);
}

static void testGoToLine() {
    Window window{"goto", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    CHECK(ui.setStyle(rows(3)));
    int changes = 0;
    ui.add(column({}, textarea({"box", nullptr}, "", "")));
    ui.onChange("box", [&changes](Ui&) { ++changes; });
    TextArea box = ui.findTextarea("box");
    CHECK(box.getLineCount() == 1 && box.getCursorLine() == 1);
    std::string text = "첫째 줄이 아주 길어서 화면에서 여러 번 접혀 보이는 글입니다 정말로 아주 깁니다\n둘째\n";
    for (int i = 3; i <= 40; ++i) text += "줄 " + std::to_string(i) + "\n";
    text += "마지막";
    ui.change("box", text);
    UiAccess::paint(ui);
    CHECK(box.getLineCount() == 41);
    CHECK(box.goToLine(2) && box.getCursorLine() == 2 && box.getSelection().empty());
    CHECK(box.goToLine(41) && box.getCursorLine() == 41 && findText(ui, "마지막"));
    CHECK(box.goToLine(1) && box.getCursorLine() == 1 && !findText(ui, "마지막"));
    CHECK(box.goToLine(30) && findText(ui, "줄 30"));
    box.selectAll();
    CHECK(!box.goToLine(0) && !box.goToLine(42) && !box.getSelection().empty());
    CHECK(box.goToLine(40) && box.getSelection().empty() && box.getCursorLine() == 40);
    box.replace("X");
    CHECK(ui.getText("box").find("X줄 40") != std::string::npos);
    box.undo();
    ui.change("box", "a\n");
    CHECK(box.getLineCount() == 2 && box.goToLine(2) && box.getCursorLine() == 2);
    CHECK(changes == 2 && !box.canUndo());
    TextArea empty;
    CHECK(empty.getLineCount() == 0 && empty.getCursorLine() == 0 && !empty.goToLine(1));
}

static void testWordWrap() {
    Window window{"wrap", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    std::string longLine;
    for (int i = 0; i < 30; ++i) longLine += "word" + std::to_string(i) + " ";
    longLine += "END";
    CHECK(ui.setStyle(rows(8)));
    ui.add(column({}, textarea({"box", nullptr}, "", longLine + "\nsecond")));
    TextArea box = ui.findTextarea("box");
    CHECK(textsWith(ui, "END").size() == 1 && textsWith(ui, "END")[0]->text.find("word0") == std::string::npos);
    int lines = box.getLineCount();
    box.setWordWrap(false);
    auto full = textsWith(ui, "word0");
    CHECK(full.size() == 1 && full[0]->text == longLine && box.getLineCount() == lines);
    float left = full[0]->x;
    CHECK(box.goToLine(1));
    clickText(ui, "second");
    press(ui, Key::Up);
    press(ui, Key::End);
    full = textsWith(ui, "word0");
    CHECK(full.size() == 1 && full[0]->x < left - 100);
    press(ui, Key::Home);
    full = textsWith(ui, "word0");
    CHECK(full.size() == 1 && full[0]->x == left);
    Event wheel;
    wheel.type = EventType::MouseWheel;
    wheel.x = left + 20;
    wheel.y = full[0]->y + 4;
    wheel.dy = -3;
    wheel.shift = true;
    UiAccess::handle(ui, wheel);
    full = textsWith(ui, "word0");
    CHECK(full[0]->x < left);
    box.setWordWrap(true);
    CHECK(textsWith(ui, "END").size() == 1 && textsWith(ui, "END")[0]->text.find("word0") == std::string::npos && textsWith(ui, "END")[0]->x == left);
    CHECK(ui.setStyle("textarea { white-space: nowrap; }"));
    ui.add(textarea({"fresh", nullptr}, "", longLine));
    UiAccess::paint(ui);
    CHECK(textsWith(ui, "word0").size() >= 2);
    TextArea empty;
    empty.setWordWrap(false);
}

static void testColumn() {
    Window window{"column", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    std::string longLine;
    for (int i = 0; i < 20; ++i) longLine += "word ";
    ui.add(column({}, textarea({"box", nullptr}, "", "")));
    TextArea box = ui.findTextarea("box");
    CHECK(box.getCursorColumn() == 1 && box.getCursorLine() == 1);
    ui.change("box", "abc\n가나다\n\tx\n" + longLine + "end");
    UiAccess::paint(ui);
    auto first = textsWith(ui, "end");
    CHECK(!first.empty());
    if (first.empty()) return;
    send(ui, EventType::MouseDown, first[0]->x + 2, first[0]->y + 4);
    send(ui, EventType::MouseUp, first[0]->x + 2, first[0]->y + 4);
    CHECK(box.goToLine(1) && box.getCursorColumn() == 1);
    press(ui, Key::End);
    CHECK(box.getCursorLine() == 1 && box.getCursorColumn() == 4);
    press(ui, Key::Right);
    CHECK(box.getCursorLine() == 2 && box.getCursorColumn() == 1);
    press(ui, Key::End);
    CHECK(box.getCursorLine() == 2 && box.getCursorColumn() == 4);
    press(ui, Key::Left);
    CHECK(box.getCursorColumn() == 3);
    CHECK(box.goToLine(3));
    press(ui, Key::Right);
    CHECK(box.getCursorColumn() == 2);
    press(ui, Key::End);
    CHECK(box.getCursorColumn() == 3);
    for (int wrap = 0; wrap < 2; ++wrap) {
        box.setWordWrap(wrap == 0);
        UiAccess::paint(ui);
        CHECK(box.find("end", {}));
        press(ui, Key::Right);
        CHECK(box.getCursorLine() == 4 && box.getCursorColumn() == static_cast<int>(longLine.size()) + 4);
    }
    TextArea empty;
    CHECK(empty.getCursorColumn() == 0);
}

static void ctrlWheel(Ui& ui, float x, float y, float dy, bool ctrl = true) {
    Event e;
    e.type = EventType::MouseWheel;
    e.x = x;
    e.y = y;
    e.dy = dy;
    e.ctrl = ctrl;
    UiAccess::handle(ui, e);
}

static void testCtrlWheel() {
    Window window{"ctrl-wheel", 500, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    CHECK(ui.setStyle(rows(3)));
    std::string text;
    for (int i = 0; i < 30; ++i) text += "line " + std::to_string(i) + "\n";
    ui.add(column({}, textarea({"ed", nullptr}, "", text)));
    int fired = 0;
    ui.onChange("ed", [&fired](Ui&) { ++fired; });
    ui.findTextarea("ed").goToLine(1);
    auto first = textsWith(ui, "line 0");
    CHECK(first.size() == 1 && first[0]->size == 16);
    float x = first[0]->x + 4, y = first[0]->y + 4;
    ctrlWheel(ui, x, y, 1);
    first = textsWith(ui, "line 0");
    CHECK(fired == 1 && first.size() == 1 && first[0]->size > 16);
    ctrlWheel(ui, x, y, -1);
    ctrlWheel(ui, x, y, -1);
    first = textsWith(ui, "line 0");
    CHECK(fired == 3 && first.size() == 1 && first[0]->size < 16);
    ctrlWheel(ui, x, y, -3, false);
    CHECK(fired == 3 && textsWith(ui, "line 0").empty());
}

static void testZoom() {
    Window window{"zoom", 500, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    CHECK(ui.setStyle(rows(3)));
    std::vector<NodePtr> docs;
    docs.push_back(textarea({"first", nullptr}, "", "alpha"));
    docs.push_back(textarea({"second", nullptr}, "", "beta"));
    ui.add(column({}, pages({"docs", nullptr}, std::move(docs), 0), input({"name", nullptr}, "", "plain")));
    TextArea first = ui.findTextarea("first");
    TextArea second = ui.findTextarea("second");
    int fired = 0;
    std::vector<int> pagesZoomed;
    int plainPages = 0;
    ui.onZoom("first", [&fired](Ui&) { ++fired; });
    ui.onZoom("docs", [&pagesZoomed](Ui&, int page, int extra) { pagesZoomed.push_back(page * 10 + extra); }, 1);
    CHECK(first.getZoom() == 100 && textsWith(ui, "alpha")[0]->size == 16);
    first.setZoom(200);
    CHECK(first.getZoom() == 200 && textsWith(ui, "alpha")[0]->size == 32 && textsWith(ui, "plain")[0]->size == 16);
    CHECK(fired == 0 && pagesZoomed.empty());
    first.setZoom(5);
    CHECK(first.getZoom() == 10);
    first.setZoom(900);
    CHECK(first.getZoom() == 500);
    first.setZoom(100);
    auto t = textsWith(ui, "alpha");
    CHECK(t.size() == 1 && t[0]->size == 16);
    ctrlWheel(ui, t[0]->x + 4, t[0]->y + 4, 1);
    CHECK(first.getZoom() == 110 && fired == 1 && (pagesZoomed == std::vector<int>{1}));
    ui.change("docs", 1);
    t = textsWith(ui, "beta");
    CHECK(t.size() == 1);
    ctrlWheel(ui, t[0]->x + 4, t[0]->y + 4, -1);
    CHECK(second.getZoom() == 90 && fired == 1 && (pagesZoomed == std::vector<int>{1, 11}));
    ui.onZoom("docs", [&plainPages](Ui&) { ++plainPages; });
    ctrlWheel(ui, t[0]->x + 4, t[0]->y + 4, -1);
    CHECK(second.getZoom() == 80 && plainPages == 1 && pagesZoomed.size() == 2);
    ui.onZoom("name", [](Ui&) {});
    CHECK(ui.getError().find("'name' (input) has no zoom event") != std::string::npos);
    TextArea empty;
    empty.setZoom(150);
    CHECK(empty.getZoom() == 0);
}

static void testCursor() {
    Window window{"cursor", 500, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    CHECK(ui.setStyle(rows(3)));
    std::vector<NodePtr> docs;
    docs.push_back(textarea({nullptr, nullptr}, "", "abc\ndef"));
    docs.push_back(textarea({nullptr, nullptr}, "", "second"));
    ui.add(column({}, pages({"docs", nullptr}, std::move(docs), 0), input({"name", nullptr}, "", "xy"), label({"plain", nullptr}, "text")));
    std::vector<std::string> seen;
    int named = 0;
    ui.onCursor("docs", [&seen](Ui& self, int page) {
        TextArea box = self.findPages("docs").findTextarea(page);
        seen.push_back(std::to_string(page) + ":" + std::to_string(box.getCursorLine()) + "," + std::to_string(box.getCursorColumn()));
    });
    ui.onCursor("name", [&named](Ui&) { ++named; });
    UiAccess::paint(ui);
    CHECK(seen.empty() && named == 0);
    clickText(ui, "abc");
    UiAccess::paint(ui);
    CHECK(seen.size() == 1 && seen.back().rfind("0:1,", 0) == 0);
    press(ui, Key::End);
    UiAccess::paint(ui);
    CHECK(seen.back() == "0:1,4");
    press(ui, Key::Down);
    press(ui, Key::Home);
    UiAccess::paint(ui);
    CHECK(seen.size() == 3 && seen.back() == "0:2,1");
    UiAccess::paint(ui);
    CHECK(seen.size() == 3);
    typeText(ui, "Z");
    UiAccess::paint(ui);
    CHECK(seen.back() == "0:2,2");
    ui.findPages("docs").findTextarea(1).setText("one\ntwo");
    UiAccess::paint(ui);
    CHECK(seen.back() == "1:2,4");
    ui.change("docs", 1);
    UiAccess::paint(ui);
    CHECK(seen.back() == "1:2,4");
    std::size_t before = seen.size();
    ui.change("docs", 0);
    UiAccess::paint(ui);
    CHECK(seen.size() == before + 1 && seen.back() == "0:2,2");
    UiAccess::paint(ui);
    CHECK(seen.size() == before + 1);
    ui.findPages("docs").add(textarea({nullptr, nullptr}, "", ""));
    ui.change("docs", 2);
    UiAccess::paint(ui);
    CHECK(seen.size() == before + 2 && seen.back() == "2:1,1");
    ui.findPages("docs").remove(1);
    ui.change("docs", 1);
    UiAccess::paint(ui);
    CHECK(seen.size() == before + 3 && seen.back() == "1:1,1");
    clickText(ui, "xy");
    UiAccess::paint(ui);
    CHECK(named == 1);
    int replaced = 0;
    ui.onCursor("name", [&replaced](Ui&) { ++replaced; });
    press(ui, Key::End);
    UiAccess::paint(ui);
    CHECK(named == 1 && replaced == 1);
    ui.onCursor("plain", [](Ui&) {});
    CHECK(ui.getError().find("'plain' (label) has no cursor event") != std::string::npos);
}

static void testFocusAndKey() {
    Window window{"focus-key", 500, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    std::vector<NodePtr> docs;
    docs.push_back(textarea({nullptr, nullptr}, "", "first"));
    docs.push_back(textarea({nullptr, nullptr}, "", "second"));
    ui.add(column({}, row({"find-bar", nullptr}, input({"find-text", nullptr}, "Find", ""), button({"find-close", nullptr, nullptr}, "Close", nullptr)), pages({"documents", nullptr}, std::move(docs), 1)));
    ui.setVisible("find-bar", false);
    std::vector<std::string> keys;
    ui.onKey("find-bar", [&keys](Ui& self, const std::string& key) {
        keys.push_back(key);
        if (key != "Esc") return;
        self.setVisible("find-bar", false);
        self.setFocus("documents");
    });
    UiAccess::paint(ui);
    ui.setVisible("find-bar", true);
    ui.setFocus("find-text");
    typeText(ui, "abc");
    CHECK(ui.getText("find-text") == "abc");
    press(ui, Key::Enter, false, true);
    press(ui, Key::Tab);
    press(ui, Key::A, true);
    CHECK((keys == std::vector<std::string>{"Shift+Enter", "Tab", "Ctrl+A"}));
    press(ui, Key::Escape);
    CHECK(keys.back() == "Esc" && !findText(ui, "Close"));
    typeText(ui, "X");
    CHECK(ui.findPages("documents").findTextarea(1).getText().find('X') != std::string::npos);
    CHECK(ui.findPages("documents").findTextarea(0).getText() == "first");
    std::size_t count = keys.size();
    press(ui, Key::B);
    CHECK(keys.size() == count);
    int other = 0;
    ui.onKey("find-bar", [&other](Ui&, const std::string&) { ++other; });
    ui.setVisible("find-bar", true);
    ui.setFocus("find-bar");
    press(ui, Key::F3);
    CHECK(other == 1 && keys.size() == count);
    ui.setFocus("nothing-here");
    ui.add(label({"plain", nullptr}, "plain"));
    ui.setFocus("plain");
    CHECK(ui.getError().find("'plain' (label) has nothing that takes focus") != std::string::npos);
}

static void testFonts() {
    std::vector<std::string> families = systemFonts();
    CHECK(!families.empty());
    CHECK(std::find(families.begin(), families.end(), "DejaVu Sans Mono") != families.end());
    for (std::size_t i = 1; i < families.size(); ++i) CHECK(families[i - 1] != families[i]);
    Window window{"fonts", 500, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(column({}, textarea({"box", nullptr}, "", "mono text"), input({"name", nullptr}, "Name", "field")));
    TextArea box = ui.findTextarea("box");
    CHECK(box.getFont() == "DejaVu Sans" && box.getFontSize() == 16);
    const Font* before = textsWith(ui, "mono text")[0]->font;
    box.setFont("DejaVu Sans Mono");
    CHECK(ui.getError().empty());
    auto t = textsWith(ui, "mono text");
    CHECK(t.size() == 1 && t[0]->font != before && t[0]->font && t[0]->font->ok());
    CHECK(textsWith(ui, "field")[0]->font == before);
    const Font* mono = t[0]->font;
    CHECK(box.getFont() == "DejaVu Sans Mono");
    box.setFont("No Such Font");
    CHECK(ui.getError() == "unknown font 'No Such Font'" && box.getFont() == "DejaVu Sans Mono");
    CHECK(textsWith(ui, "mono text")[0]->font == mono);
    box.setFontSize(20);
    CHECK(textsWith(ui, "mono text")[0]->size == 20 && box.getFontSize() == 20);
    box.setZoom(150);
    CHECK(textsWith(ui, "mono text")[0]->size == 30 && box.getFontSize() == 20);
    box.setZoom(100);
    CHECK(ui.setStyle("textarea { font-size: 12px; }"));
    CHECK(textsWith(ui, "mono text")[0]->size == 20);
    box.setFontSize(0);
    CHECK(textsWith(ui, "mono text")[0]->size == 12 && box.getFontSize() == 12);
    box.setFont("");
    CHECK(textsWith(ui, "mono text")[0]->font == before && box.getFont() == "DejaVu Sans");
    box.setFont(box.getFont());
    t = textsWith(ui, "mono text");
    CHECK(ui.getError().empty() && box.getFont() == "DejaVu Sans" && t[0]->font && t[0]->font->ok());
    Input name = ui.findInput("name");
    name.setFont("DejaVu Sans Mono");
    name.setFontSize(24);
    CHECK(textsWith(ui, "field")[0]->size == 24 && textsWith(ui, "field")[0]->font != before);
    TextArea empty;
    empty.setFont("DejaVu Sans Mono");
    CHECK(empty.getFont().empty() && empty.getFontSize() == 0);
}

int main() {
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::printf("no font, skipped\n");
        return 77;
    }
    testHandleAfterClose();
    testDuplicateIds();
    testAppOpenBuild();
    testOpenNew();
    testComponents();
    testAppSettings();
    testShownAfterFirstFrame();
    testEditCommands();
    testEditState();
    testFind();
    testReplace();
    testGetSetText();
    testSaved();
    testBackdrop();
    testGoToLine();
    testWordWrap();
    testColumn();
    testCtrlWheel();
    testZoom();
    testCursor();
    testFocusAndKey();
    testFonts();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
