#include <SDL3/SDL.h>

#include <cstdio>
#include <cx/gui/ui.hpp>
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

static NodePtr menuPart() {
    return menuBar({}, 
        menu({}, "File",
             item({"save", nullptr}, "Save", nullptr).shortcut("Ctrl+S"),
             item({"open", nullptr}, "Open", nullptr)),
        menu({}, "View", check("Word wrap", true).id("word-wrap")));
}

static NodePtr bodyPart() {
    return column({}, 
        textarea("Type here").id("editor"),
        input("Name").id("name"),
        combo({"size", "Large"}, 1),
        list({"pick", "b", "c"}),
        slider(0, 100, 50).id("volume"),
        spin(0.0, 1.0, 0.5, 0.1).id("ratio"),
        checkbox("Bold").id("bold"),
        toggle("Dark", true).id("dark"),
        button({"go", nullptr}, "Go", nullptr),
        button({nullptr, "#styled"}, "Styled", nullptr));
}

static void testOwnedValues() {
    Window window("owned", 500, 600);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setFont(font, 16);
    auto edit = textarea("Type here");
    auto wrap = check("Wrap", true);
    auto size = combo({"Small", "Large"}, 1);
    auto volume = slider(0, 100, 50);
    auto ratio = spin(0.0, 1.0, 0.25, 0.05);
    auto bold = checkbox("Bold");
    CHECK(edit && wrap && size && volume && ratio && bold);
    edit.setText("hello");
    CHECK(edit.text() == "hello");
    CHECK(wrap.checked() && !bold.checked());
    CHECK(size.index() == 1);
    CHECK(volume.value() == 50);
    volume.setValue(70.4);
    CHECK(volume.value() == 70);
    CHECK(ratio.value() == 0.25);
    ui.add(menuBar({}, menu({}, "View", wrap)));
    ui.add(column({}, edit, size, volume, ratio, bold));
    CHECK(findText(ui, "hello") && findText(ui, "Large"));
    clickText(ui, "Bold");
    CHECK(bold.checked());
    bold.setChecked(false);
    CHECK(!bold.checked());
    clickText(ui, "hello");
    press(ui, Key::End, true);
    typeText(ui, "!");
    CHECK(edit.text() == "hello!");
    size.setIndex(0);
    CHECK(findText(ui, "Small"));
    clickText(ui, "View");
    clickText(ui, "Wrap");
    CHECK(!wrap.checked());
    NodePtr again = edit;
    CHECK(!again);
}

static void testHandleAfterClose() {
    TextArea kept;
    CHECK(!kept && kept.text().empty());
    {
        Window window("gone", 300, 200);
        Renderer renderer(window);
        Ui ui(window, renderer);
        kept = textarea("x");
        kept.setText("abc");
        ui.add(kept);
        CHECK(kept && kept.text() == "abc");
    }
    CHECK(!kept && kept.text().empty());
    kept.setText("ignored");
    auto never = input("never added");
    never.setText("z");
    CHECK(never.text() == "z");
}

static void testFindAndOn() {
    Window window("ids", 600, 700);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setFont(font, 16);
    ui.add(menuPart());
    ui.add(bodyPart());
    CHECK(ui.setStyle("#editor { color: #ff0000; }"));
    auto editor = ui.find<TextArea>("editor");
    CHECK(editor);
    editor.setText("from find");
    const TextCommand* t = findText(ui, "from find");
    CHECK(t && t->color == (Color{255, 0, 0, 255}));
    CHECK(ui.find<Combo>("size").index() == 1);
    CHECK(ui.find<List>("pick").index() == -1);
    CHECK(ui.find<Slider>("volume").value() == 50);
    CHECK(ui.find<Spin>("ratio").value() == 0.5);
    CHECK(ui.find<Check>("word-wrap").checked());
    CHECK(ui.find<Check>("dark").checked() && !ui.find<Check>("bold").checked());
    CHECK(ui.find<Input>("name"));
    CHECK(ui.find("go"));
    CHECK(ui.find("styled"));
    CHECK(ui.getError().empty());
    CHECK(!ui.find<Combo>("editor"));
    CHECK(ui.getError().find("'editor' is a textarea, not a combo") != std::string::npos);
    CHECK(!ui.find<TextArea>("missing"));
    CHECK(ui.getError().find("no widget has the id 'missing'") != std::string::npos);

    std::vector<std::string> ran;
    ui.on("save", [&] { ran.push_back("save"); });
    ui.on("go", [&] { ran.push_back("go"); });
    ui.on("bold", [&] { ran.push_back("bold"); });
    ui.on("name", "submit", [&] { ran.push_back("submit"); });
    ui.on("go", "hover", [&] { ran.push_back("never"); });
    CHECK(ui.getError().find("unknown event 'hover'") != std::string::npos);
    UiAccess::paint(ui);
    press(ui, Key::S, true);
    clickText(ui, "Go");
    clickText(ui, "Bold");
    clickText(ui, "Name");
    typeText(ui, "x");
    press(ui, Key::Enter);
    CHECK((ran == std::vector<std::string>{"save", "go", "bold", "submit"}));
    CHECK(ui.find<Input>("name").text() == "x");
}

static void testDuplicateIds() {
    Window window("dupe", 300, 200);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.add(column({}, button({"x", nullptr}, "A", nullptr), button({"x", nullptr}, "B", nullptr)));
    CHECK(ui.getError().find("the id 'x' is used by 2 widgets") != std::string::npos);
    CHECK(!ui.find("x"));
}

static void testBoundStillWorks() {
    Window window("bound", 300, 200);
    Renderer renderer(window);
    Ui ui(window, renderer);
    std::string text = "start";
    bool flag = false;
    int index = 0;
    std::vector<std::string> names{"a", "b"};
    ui.add(column({}, textarea("t", text).id("t"), checkbox("c", flag).id("c"), combo(index, names).id("k")));
    ui.find<TextArea>("t").setText("changed");
    ui.find<Check>("c").setChecked(true);
    ui.find<Combo>("k").setIndex(1);
    CHECK(text == "changed" && flag && index == 1);
}

static void notepad(Ui& ui) {
    ui.add(menuPart());
    ui.add(bodyPart());
}

static void testAppOpenBuild() {
    App app;
    int built = 0;
    Ui& first = app.open("build-a", 300, 200, [&](Ui& ui) {
        ++built;
        notepad(ui);
    });
    CHECK(built == 1 && first.find<TextArea>("editor"));
    CHECK(&first.app() == &app);
    Ui& second = first.app().open("build-b", 300, 200, {.resizable = false}, notepad);
    CHECK(second.find<TextArea>("editor") && first.find<TextArea>("editor"));
    second.find<TextArea>("editor").setText("two");
    CHECK(first.find<TextArea>("editor").text().empty());
    first.every(5, [&] { app.quit(); });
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

static void testItemsOn() {
    Window window("items", 400, 300);
    Renderer renderer(window);
    Ui ui(window, renderer);
    ui.setFont(font, 16);
    std::vector<std::string> recent{"a.txt", "R&D.txt"};
    std::vector<std::string> picked;
    ui.add(menuBar({}, menu({}, "File", menu({}, "Recent", items(recent).id("recent")), item({"quit", nullptr}, "Quit", nullptr))));
    ui.on("recent", [&](const std::string& path) { picked.push_back(path); });
    ui.on("recent", [&](const std::string& path) { picked.push_back("again " + path); });
    ui.on("quit", [&](const std::string&) { picked.push_back("never"); });
    CHECK(ui.getError().find("'quit' does not pass text") != std::string::npos);
    UiAccess::paint(ui);
    clickText(ui, "File");
    clickText(ui, "Recent");
    CHECK(findText(ui, "R&D.txt"));
    clickText(ui, "R&D.txt");
    CHECK((picked == std::vector<std::string>{"R&D.txt", "again R&D.txt"}));
    recent.push_back("c.txt");
    clickText(ui, "File");
    clickText(ui, "Recent");
    clickText(ui, "c.txt");
    CHECK(picked.size() == 4 && picked[2] == "c.txt");
}

static void testOpenNew() {
    App app;
    int built = 0;
    std::vector<Ui*> made;
    Ui& first = app.open("again", 320, 200, {.resizable = false}, [&](Ui& ui) {
        ++built;
        made.push_back(&ui);
        ui.add(textarea("Text").id("editor"));
    });
    Ui& plain = app.open("plain", 300, 180);
    CHECK(first.openNew());
    CHECK(built == 2 && app.windows() == 3);
    Ui& second = *made.back();
    CHECK(&second != &first && second.find<TextArea>("editor"));
    std::string a = first.getWindowState();
    std::string b = second.getWindowState();
    int ax = 0, ay = 0, aw = 0, ah = 0, bx = 0, by = 0, bw = 0, bh = 0, m = 0;
    CHECK(std::sscanf(a.c_str(), "%d %d %d %d %d", &ax, &ay, &aw, &ah, &m) == 5);
    CHECK(std::sscanf(b.c_str(), "%d %d %d %d %d", &bx, &by, &bw, &bh, &m) == 5);
    CHECK(aw == 320 && ah == 200 && bw == 320 && bh == 200);
    CHECK(second.openNew() && built == 3 && app.windows() == 4);
    CHECK(plain.openNew() && built == 3 && app.windows() == 5);
    first.every(5, [&] { app.quit(); });
    app.run();
    Window window("single", 200, 100);
    Renderer renderer(window);
    Ui alone(window, renderer);
    CHECK(!alone.openNew());
}

static Component testMenubar(std::vector<std::string>& ran) {
    return Component(
        [] {
            return menuBar({}, 
                menu({}, "File",
                     item({"new-window", nullptr}, "New Window", nullptr),
                     item({"close", nullptr}, "Close", nullptr))
            );
        },
        [&ran](Ui& ui) {
            ran.push_back("behave");
            ui.on("new-window", [&ui] { ui.openNew(); });
            ui.on("close", [&ui] { ui.close(); });
        }
    );
}

static void testComponents() {
    std::vector<std::string> ran;
    {
        App app;
        Ui& first = app.open("parts-a", 300, 200);
        app.add(testMenubar(ran));
        app.add(Component([] { return statusBar({}, "Ready"); }));
        app.add(Component([] { return label({"body", nullptr}, "Body"); }));
        CHECK(ran.size() == 1);
        CHECK(first.find("new-window") && first.find("body"));
        CHECK(first.openNew());
        CHECK(ran.size() == 2 && app.windows() == 2);
        Ui& child = app.open("parts-child", 200, 100, {.parent = &first});
        CHECK(ran.size() == 2 && !child.find("new-window"));
        first.every(5, [&] { app.quit(); });
        app.run();
    }
    {
        App app;
        int built = 0;
        app.add(Component(
            [] { return menuBar({}, menu({}, "File", item({"close", nullptr}, "Close", nullptr))); },
            [&built](Ui& ui) {
                ++built;
                int count = 0;
                SDL_Window** windows = SDL_GetWindows(&count);
                CHECK(count == 1 && std::string(SDL_GetWindowTitle(windows[0])) == "cx_gui_test_widgets");
                int w = 0, h = 0;
                SDL_GetWindowSize(windows[0], &w, &h);
                CHECK(w == 960 && h == 640);
                SDL_free(windows);
                ui.every(5, [&ui] { ui.close(); });
            }
        ));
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
                ui.every(5, [&notepad] { notepad.quit(); });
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
        CHECK(app.getError().find("no_such_style.css") != std::string::npos);
        CHECK(ui.getError() == app.getError());
    }
}

static Component titlePart() {
    return Component(
        [] {
            return titleBar({}, 
                icon("file"),
                tabbar({"tabs", nullptr}),
                button(icon("plus")).id("new-tab")
            );
        },
        [](Ui& ui) {
            auto tabs = ui.find<TabBar>("tabs");
            ui.on("new-tab", [tabs] { tabs.add("Untitled"); });
        }
    );
}

static void middleClickText(Ui& ui, const std::string& s, int nth = 0) {
    UiAccess::paint(ui);
    const TextCommand* t = nullptr;
    for (const TextCommand& c : UiAccess::drawList(ui).texts())
        if (c.text == s && nth-- == 0) {
            t = &c;
            break;
        }
    CHECK(t);
    if (!t) return;
    Event e;
    e.x = t->x + 2;
    e.y = t->y + 4;
    e.button = MouseButton::Middle;
    e.type = EventType::MouseDown;
    UiAccess::handle(ui, e);
    e.type = EventType::MouseUp;
    UiAccess::handle(ui, e);
}

static void testOwnedTabBar() {
    App app;
    std::vector<Ui*> opened;
    app.add(titlePart());
    app.add(Component(nullptr, [&opened](Ui& ui) { opened.push_back(&ui); }));
    Ui& first = app.open("tabs-a", 600, 300);
    CHECK(first.openNew() && opened.size() == 2);
    Ui& second = *opened.back();
    first.setFont(font, 16);
    second.setFont(font, 16);
    auto a = first.find<TabBar>("tabs");
    auto b = second.find<TabBar>("tabs");
    CHECK(a && b && a.size() == 1 && b.size() == 1 && a.index() == 0);
    int changes = 0;
    std::vector<int> closed;
    first.on("tabs", [&] { ++changes; });
    first.on("tabs", "close", [&](int i) { closed.push_back(i); });
    a.add("notes.txt");
    a.add("todo.txt");
    CHECK(a.size() == 3 && a.index() == 2 && b.size() == 1 && changes == 0);
    CHECK(findText(first, "notes.txt") && findText(first, "todo.txt") && !findText(second, "notes.txt"));
    clickText(first, "notes.txt");
    CHECK(a.index() == 1 && changes == 1);
    const TextCommand* notes = findText(first, "notes.txt");
    CHECK(notes && FrameProbe::at(first, notes->x + 2, notes->y + 4) == FrameProbe::Part::Content);
    CHECK(FrameProbe::at(first, 450, 10) == FrameProbe::Part::Title);
    a.setData(0, "C:/a.txt");
    a.setData(2, "C:/todo.txt");
    CHECK(a.data(0) == "C:/a.txt" && a.data(1).empty() && a.data(2) == "C:/todo.txt" && b.data(0).empty());
    a.setText(1, "renamed.txt");
    a.setDirty(1, true);
    CHECK(a.dirty(1) && !a.dirty(0) && !a.dirty(7) && !a.dirty(-1));
    CHECK(a.text(1) == "renamed.txt" && findText(first, "renamed.txt") && !findText(first, "notes.txt"));
    int at_close = -1;
    first.on("tabs", "close", [&](int) { at_close = changes; });
    middleClickText(first, "renamed.txt");
    CHECK(a.size() == 2 && a.text(0) == "Untitled" && a.text(1) == "todo.txt");
    CHECK(a.data(0) == "C:/a.txt" && a.data(1) == "C:/todo.txt");
    CHECK(!a.dirty(0) && !a.dirty(1));
    CHECK(closed.size() == 1 && closed[0] == 1 && a.index() == 1 && changes == 2 && at_close == 1);
    clickText(first, "Untitled");
    CHECK(a.index() == 0 && changes == 3);
    a.remove(0);
    CHECK(a.size() == 1 && a.index() == 0 && a.text(0) == "todo.txt" && closed.size() == 1);
    CHECK(a.data(0) == "C:/todo.txt");
    a.setData(4, "none");
    CHECK(a.data(4).empty() && a.data(-1).empty());
    a.remove(0);
    a.add("x");
    CHECK(a.size() == 1 && a.index() == 0 && findText(first, "x") && !findText(first, "todo.txt"));
    a.remove(0);
    CHECK(a.size() == 0 && a.index() == -1);
    a.setIndex(3);
    a.setText(5, "none");
    CHECK(a.index() == -1 && a.text(5).empty());
    std::vector<std::string> names{"p", "q"};
    int page = 0;
    first.add(tabbar(page, names, [](std::string& n) { return tab(n); }).id("bound"));
    CHECK(!first.find<TabBar>("bound") && first.getError().find("'bound' is a tabs, not a tabbar") != std::string::npos);
    first.on("new-tab", "close", [](int) {});
    first.on("tabs", "click", [](int) {});
    CHECK(first.getError().find("'new-tab' has no tabs to close") != std::string::npos);
    CHECK(first.getError().find("only close for tab rows and change and zoom for pages do") != std::string::npos);
    clickText(second, "Untitled");
    CHECK(b.size() == 1);
    first.every(5, [&] { app.quit(); });
    app.run();
}

static void testLinkedPages() {
    App app;
    std::vector<Ui*> opened;
    app.add(Component(
        [] {
            return titleBar({}, 
                tabbar({"Untitled"}).pages("documents").id("tabs"),
                button({"new-tab", nullptr}, "New", nullptr)
            );
        },
        [](Ui& ui) {
            auto tabs = ui.find<TabBar>("tabs");
            ui.on("new-tab", [tabs] { tabs.add("Untitled"); });
        }
    ));
    app.add(Component(
        [] { return pages([] { return textarea(""); }).id("documents"); },
        [&opened](Ui& ui) {
            ui.find<Pages>("documents").current<TextArea>().setText("hello");
            opened.push_back(&ui);
        }
    ));
    Ui& first = app.open("pages-a", 600, 400);
    CHECK(first.openNew() && opened.size() == 2);
    Ui& second = *opened.back();
    first.setFont(font, 16);
    second.setFont(font, 16);
    auto tabs = first.find<TabBar>("tabs");
    auto documents = first.find<Pages>("documents");
    CHECK(documents && documents.size() == 1 && documents.current<TextArea>().text() == "hello");
    auto one = documents.at<TextArea>(0);
    one.setText("first");
    tabs.add("b.txt");
    auto two = documents.current<TextArea>();
    CHECK(documents.size() == 2 && two && two.text().empty());
    two.setText("second");
    CHECK(findText(first, "second") && !findText(first, "first"));
    clickText(first, "Untitled");
    CHECK(documents.current<TextArea>().text() == "first" && findText(first, "first") && !findText(first, "second"));
    const TextCommand* body = findText(first, "first");
    send(first, EventType::MouseDown, body->x + 40, body->y + 4);
    send(first, EventType::MouseUp, body->x + 40, body->y + 4);
    press(first, Key::End);
    typeText(first, "!");
    CHECK(one.text() == "first!");
    clickText(first, "b.txt");
    CHECK(findText(first, "second"));
    clickText(first, "Untitled");
    clickText(first, "first!");
    press(first, Key::Z, true);
    CHECK(one.text() == "first");
    CHECK(second.find<Pages>("documents").size() == 1 && second.find<Pages>("documents").current<TextArea>().text() == "hello");
    middleClickText(first, "Untitled");
    CHECK(documents.size() == 1 && !one && documents.current<TextArea>().text() == "second" && findText(first, "second"));
    tabs.remove(0);
    CHECK(documents.size() == 0 && !documents.current<TextArea>() && two);
    UiAccess::paint(first);
    CHECK(!two);
    tabs.add("c.txt");
    CHECK(documents.size() == 1 && documents.current<TextArea>().text().empty());
    CHECK(!documents.at<Input>(0) && first.getError().find("page 0 of 'documents' is a textarea, not a input") != std::string::npos);
    first.add(tabbar({"x"}).pages("missing").id("lonely"));
    first.add(tabbar({"y"}).pages("tabs").id("wrong"));
    CHECK(first.getError().find("no widget has the id 'missing'") != std::string::npos);
    CHECK(first.getError().find("'tabs' is a tabs, not a pages") != std::string::npos);
    first.every(5, [&] { app.quit(); });
    app.run();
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
    {
        Ui closing{window, renderer};
        closing.setFont(font, 16);
        closing.add(titleBar({}, label({}, "Title")));
        UiAccess::paint(closing);
        closing.close();
    }
    CHECK(!(SDL_GetWindowFlags(native) & SDL_WINDOW_HIDDEN));
}

static void testPageChange() {
    App app;
    app.add(Component([] {
        return titleBar({}, 
            tabbar({"one", "two"}).pages("documents").id("tabs")
        );
    }));
    app.add(Component([] { return pages([] { return textarea(""); }).id("documents"); }));
    Ui& ui = app.open("change", 600, 400);
    ui.setFont(font, 16);
    auto tabs = ui.find<TabBar>("tabs");
    auto documents = ui.find<Pages>("documents");
    std::vector<int> changed;
    ui.on("documents", "change", [&changed, tabs](int index) {
        changed.push_back(index);
        tabs.setDirty(index, true);
    });
    documents.at<TextArea>(0).setText("first");
    documents.at<TextArea>(1).setText("second");
    UiAccess::paint(ui);
    CHECK(changed.empty());
    clickText(ui, "two");
    clickText(ui, "second");
    typeText(ui, "x");
    CHECK(changed.size() == 1 && changed[0] == 1);
    tabs.add("three");
    clickText(ui, "one");
    clickText(ui, "first");
    typeText(ui, "y");
    CHECK(changed.size() == 2 && changed[1] == 0);
    middleClickText(ui, "one");
    CHECK(tabs.size() == 2 && tabs.text(0) == "two");
    const TextCommand* body = findText(ui, "xsecond");
    CHECK(body);
    if (body) {
        send(ui, EventType::MouseDown, body->x + 2, body->y + 4);
        send(ui, EventType::MouseUp, body->x + 2, body->y + 4);
    }
    typeText(ui, "z");
    CHECK(changed.size() == 3 && changed[2] == 0);
    int bound_page = 0;
    std::string a = "a", b = "b";
    ui.add(pages(bound_page, textarea("", a), textarea("", b)).id("bound"));
    std::vector<int> bound_changed;
    ui.on("bound", "change", [&](int index) { bound_changed.push_back(index); });
    clickText(ui, "a");
    typeText(ui, "q");
    CHECK(bound_changed.size() == 1 && bound_changed[0] == 0);
    ui.on("tabs", "change", [](int) {});
    CHECK(ui.getError().find("'tabs' is not a pages") != std::string::npos);
    ui.every(5, [&] { app.quit(); });
    app.run();
}

static void testTabCloseRequest() {
    App app;
    app.add(Component([] {
        return titleBar({}, 
            tabbar({"tabs", "two", "three"})
        );
    }));
    Ui& ui = app.open("close-request", 600, 300);
    ui.setFont(font, 16);
    auto tabs = ui.find<TabBar>("tabs");
    tabs.setData(1, "C:/two.txt");
    tabs.setDirty(1, true);
    std::vector<int> asked;
    std::vector<int> closed;
    bool allow = false;
    tabs.onCloseRequest([&](int index) {
        asked.push_back(index);
        return allow;
    });
    ui.on("tabs", "close", [&](int index) { closed.push_back(index); });
    middleClickText(ui, "two");
    CHECK(asked.size() == 1 && asked[0] == 1 && closed.empty());
    CHECK(tabs.size() == 3 && tabs.text(1) == "two" && tabs.data(1) == "C:/two.txt" && tabs.dirty(1) && findText(ui, "two"));
    tabs.remove(1);
    CHECK(asked.size() == 1 && tabs.size() == 2 && tabs.text(1) == "three" && !findText(ui, "two"));
    allow = true;
    middleClickText(ui, "three");
    CHECK(asked.size() == 2 && asked[1] == 1 && closed.size() == 1 && closed[0] == 1 && tabs.size() == 1 && tabs.text(0) == "one");
    tabs.add("four");
    tabs.add("five");
    tabs.setDirty(1, true);
    allow = false;
    ui.add(button({"close-four", nullptr}, "Close four", nullptr));
    ui.on("close-four", [tabs] { tabs.close(1); });
    clickText(ui, "Close four");
    CHECK(asked.size() == 3 && asked[2] == 1 && tabs.size() == 3 && tabs.text(1) == "four" && tabs.dirty(1) && closed.size() == 1);
    allow = true;
    clickText(ui, "Close four");
    CHECK(asked.size() == 4 && tabs.size() == 2 && tabs.text(1) == "five" && closed.size() == 2 && closed[1] == 1 && tabs.index() == 1);
    tabs.close(9);
    tabs.close(-1);
    CHECK(asked.size() == 4 && tabs.size() == 2);
    int ticks = 0;
    bool timer_closed = false;
    ui.every(1, [&] {
        if (ticks++ == 0) {
            tabs.close(0);
            return;
        }
        timer_closed = tabs.size() == 1 && tabs.text(0) == "five";
        app.quit();
    });
    app.run();
    CHECK(timer_closed && asked.size() == 5);
}

static void testEditCommands() {
    Window window{"edit", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(menuBar({}, 
        menu(
            "Edit",
            item({"undo", nullptr}, "Undo", nullptr),
            item({"redo", nullptr}, "Redo", nullptr),
            item({"cut", nullptr}, "Cut", nullptr),
            item({"copy", nullptr}, "Copy", nullptr),
            item({"paste", nullptr}, "Paste", nullptr),
            item({"all", nullptr}, "Select All", nullptr)
        )
    ));
    int changes = 0;
    auto box = textarea("").onChange([&] { ++changes; });
    auto line = input("");
    ui.add(column({}, box, line));
    ui.on("undo", [box] { box.undo(); });
    ui.on("redo", [box] { box.redo(); });
    ui.on("cut", [box] { box.cut(); });
    ui.on("copy", [box] { box.copy(); });
    ui.on("paste", [box] { box.paste(); });
    ui.on("all", [box] { box.selectAll(); });
    auto menuItem = [&](const std::string& name) {
        clickText(ui, "Edit");
        clickText(ui, name);
    };
    box.setText("hello");
    clickText(ui, "hello");
    press(ui, Key::End);
    CHECK(changes == 0);
    menuItem("Select All");
    menuItem("Copy");
    typeText(ui, "x");
    CHECK(box.text() == "x" && changes == 1);
    menuItem("Undo");
    CHECK(box.text() == "hello" && changes == 2);
    typeText(ui, "y");
    CHECK(box.text() == "y");
    menuItem("Undo");
    menuItem("Redo");
    CHECK(box.text() == "y" && changes == 5);
    menuItem("Paste");
    CHECK(box.text() == "yhello" && changes == 6);
    menuItem("Undo");
    CHECK(box.text() == "y");
    menuItem("Select All");
    menuItem("Cut");
    CHECK(box.text().empty() && changes == 8);
    menuItem("Paste");
    menuItem("Paste");
    CHECK(box.text() == "yy");
    press(ui, Key::Z, true);
    CHECK(box.text() == "y");
    line.setText("abc");
    line.selectAll();
    line.cut();
    CHECK(line.text().empty());
    line.paste();
    line.paste();
    CHECK(line.text() == "abcabc");
    line.undo();
    CHECK(line.text() == "abc");
    line.redo();
    CHECK(line.text() == "abcabc");
    TextArea empty;
    empty.undo();
    empty.paste();
    Input none;
    none.copy();
}

static void testEditState() {
    Window window{"edit-state", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(menuBar({}, 
        menu(
            "Edit",
            item({"erase", nullptr}, "Erase", nullptr).shortcut("F5"),
            item({"back", nullptr}, "Back", nullptr).shortcut("F6").enabled(false)
        )
    ));
    int changes = 0;
    auto box = textarea("").onChange([&] { ++changes; });
    ui.add(column({}, box));
    int erased = 0, backs = 0;
    ui.on("erase", [&, box] {
        ++erased;
        box.erase();
    });
    ui.on("back", [&, box] {
        ++backs;
        box.undo();
    });
    ui.find<Widget>("erase").enabled([box] { return box.hasSelection(); });
    ui.find<Widget>("back").enabled([box] { return box.canUndo(); });
    box.setText("hello world");
    CHECK(!box.hasSelection() && !box.canUndo() && !box.canRedo());
    clickText(ui, "hello world");
    press(ui, Key::End);
    press(ui, Key::F5);
    press(ui, Key::F6);
    CHECK(erased == 0 && backs == 0);
    press(ui, Key::Left, true, true);
    CHECK(box.hasSelection());
    press(ui, Key::F5);
    CHECK(erased == 1 && box.text() == "hello " && !box.hasSelection() && box.canUndo() && changes == 1);
    press(ui, Key::F5);
    CHECK(erased == 1);
    press(ui, Key::F6);
    CHECK(backs == 1 && box.text() == "hello world" && box.canRedo() && changes == 2);
    CHECK(box.hasSelection());
    const TextCommand* t = findText(ui, "hello world");
    send(ui, EventType::MouseDown, t->x + 3, t->y + 4);
    send(ui, EventType::MouseUp, t->x + 3, t->y + 4);
    CHECK(!box.hasSelection());
    press(ui, Key::F5);
    CHECK(erased == 1);
    clickText(ui, "Edit");
    clickText(ui, "Erase");
    CHECK(erased == 1);
    box.erase();
    CHECK(box.text() == "hello world" && changes == 2);
    box.setText("other");
    CHECK(!box.canUndo() && !box.canRedo());
    auto line = input("");
    ui.add(line);
    line.setText("abc");
    line.selectAll();
    CHECK(line.hasSelection());
    line.erase();
    CHECK(line.text().empty() && line.canUndo() && !line.hasSelection());
    TextArea empty;
    empty.erase();
    CHECK(!empty.hasSelection() && !empty.canUndo() && !empty.canRedo());
    Widget nothing;
    nothing.enabled([] { return true; });
}

static void testFind() {
    Window window{"find", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int changes = 0;
    auto box = textarea("", 3).onChange([&] { ++changes; });
    ui.add(column({}, box));
    std::string text = "안녕 hello\nHello 세계\n";
    for (int i = 0; i < 30; ++i) text += "line\n";
    text += "안녕 끝 HELLO";
    box.setText(text);
    UiAccess::paint(ui);
    auto selected = [&] {
        box.copy();
        return readClipboard();
    };
    CHECK(box.find("hello") && selected() == "hello");
    CHECK(box.find("hello") && selected() == "Hello");
    CHECK(box.find("hello") && selected() == "HELLO");
    CHECK(findText(ui, "안녕 끝 HELLO"));
    CHECK(box.find("hello") && selected() == "hello");
    CHECK(!box.find("hello", {.matchCase = true, .wrap = false}));
    CHECK(selected() == "hello");
    CHECK(box.find("Hello", {.matchCase = true}) && selected() == "Hello");
    CHECK(!box.find("Hello", {.matchCase = true, .wrap = false}) && selected() == "Hello");
    CHECK(box.find("안녕") && selected() == "안녕");
    CHECK(findText(ui, "안녕 끝 HELLO"));
    CHECK(box.find("안녕", {.backward = true}) && selected() == "안녕");
    CHECK(!findText(ui, "안녕 끝 HELLO") && findText(ui, "안녕 hello"));
    CHECK(!box.find("안녕", {.backward = true, .wrap = false}));
    CHECK(box.find("안녕", {.backward = true}) && findText(ui, "안녕 끝 HELLO"));
    CHECK(box.find("녕", {.wrap = false}) == false || selected() == "녕");
    CHECK(!box.find("없음") && !box.find("") && !box.canUndo() && changes == 0);
    CHECK(!box.find(std::string("\x95")));
    auto line = input("");
    ui.add(line);
    line.setText("abc ABC abc");
    CHECK(line.find("ABC", {.matchCase = true}) && line.find("abc") && line.find("abc"));
    line.erase();
    CHECK(line.text() == " ABC abc");
    TextArea empty;
    CHECK(!empty.find("a"));
}

static void testModified() {
    Window window{"modified", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int changes = 0;
    auto box = textarea("").onChange([&] { ++changes; });
    std::string bound = "start";
    ui.add(column({}, box, textarea("", bound).id("bound")));
    CHECK(!box.modified());
    box.setText("hello");
    CHECK(!box.modified());
    clickText(ui, "hello");
    press(ui, Key::End);
    typeText(ui, "x");
    CHECK(box.modified());
    press(ui, Key::Backspace);
    CHECK(box.text() == "hello" && !box.modified());
    typeText(ui, "y");
    CHECK(box.modified());
    box.undo();
    CHECK(box.text() == "hello" && !box.modified());
    box.redo();
    CHECK(box.modified());
    int before = changes;
    box.setModified(false);
    CHECK(!box.modified() && changes == before);
    box.undo();
    CHECK(box.modified());
    box.redo();
    CHECK(!box.modified());
    box.setModified(true);
    CHECK(box.modified());
    box.setText("other");
    CHECK(!box.modified() && changes == before + 2);
    auto other = ui.find<TextArea>("bound");
    CHECK(!other.modified());
    bound = "changed";
    CHECK(!other.modified());
    other.selectAll();
    other.erase();
    CHECK(other.modified());
    auto line = input("");
    ui.add(line);
    line.setText("abc");
    line.selectAll();
    line.cut();
    CHECK(line.modified());
    line.paste();
    CHECK(!line.modified());
    TextArea empty;
    empty.setModified(true);
    CHECK(!empty.modified());
}

static void testOwnedDialog() {
    App app;
    std::vector<Ui*> opened;
    int closes = 0;
    app.add(Component(
        [&closes] {
            return column({}, 
                button({"show", nullptr}, "Show", nullptr),
                dialog("Find", label({}, "Find what"), [&closes] { ++closes; }).id("find-dialog")
            );
        },
        [&opened](Ui& ui) {
            auto box = ui.find<Dialog>("find-dialog");
            ui.on("show", [box] { box.open(); });
            opened.push_back(&ui);
        }
    ));
    Ui& first = app.open("dialog-a", 600, 400);
    CHECK(first.openNew() && opened.size() == 2);
    Ui& second = *opened.back();
    first.setFont(font, 16);
    second.setFont(font, 16);
    auto a = first.find<Dialog>("find-dialog");
    auto b = second.find<Dialog>("find-dialog");
    CHECK(a && b && !a.isOpen() && !findText(first, "Find what"));
    clickText(first, "Show");
    CHECK(a.isOpen() && !b.isOpen() && findText(first, "Find what") && !findText(second, "Find what"));
    press(first, Key::Escape);
    CHECK(!a.isOpen() && !findText(first, "Find what") && closes == 1);
    a.open();
    CHECK(findText(first, "Find what"));
    a.close();
    CHECK(!a.isOpen() && !findText(first, "Find what"));
    b.open();
    CHECK(b.isOpen() && findText(second, "Find what") && !a.isOpen());
    bool flag = false;
    first.add(dialog(flag, "Bound", label({}, "Bound body")).id("bound-dialog"));
    auto bound = first.find<Dialog>("bound-dialog");
    bound.open();
    CHECK(flag && findText(first, "Bound body"));
    CHECK(!first.find<Dialog>("show") && !first.find<Check>("find-dialog"));
    Dialog none;
    none.open();
    CHECK(!none.isOpen());
    first.every(5, [&] { app.quit(); });
    app.run();
}

static bool hasRect(Ui& ui, Color c) {
    UiAccess::paint(ui);
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (!r.is_shadow && r.color == c) return true;
    return false;
}

static void testBlurSelection() {
    Window window{"blur", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    auto box = textarea("");
    auto line = input("");
    ui.add(column({}, box, line));
    const Color gray{229, 231, 235, 255};
    const Color blue{207, 220, 253, 255};
    box.setText("hello world");
    line.setText("other");
    CHECK(!hasRect(ui, gray) && !hasRect(ui, blue));
    CHECK(box.find("world"));
    CHECK(hasRect(ui, gray) && !hasRect(ui, blue));
    clickText(ui, "hello world");
    press(ui, Key::A, true);
    CHECK(hasRect(ui, blue) && !hasRect(ui, gray));
    clickText(ui, "other");
    CHECK(hasRect(ui, gray) && !hasRect(ui, blue));
    press(ui, Key::A, true);
    CHECK(hasRect(ui, gray) && hasRect(ui, blue));
    CHECK(ui.setStyle("textarea::selection { background: #00ff00; } textarea:focus::selection { background: #ff0000; }"));
    CHECK(hasRect(ui, Color{0, 255, 0, 255}) && !hasRect(ui, Color{255, 0, 0, 255}));
    clickText(ui, "hello world");
    press(ui, Key::A, true);
    CHECK(hasRect(ui, Color{255, 0, 0, 255}) && !hasRect(ui, Color{0, 255, 0, 255}) && hasRect(ui, gray));
}

static void testFloating() {
    Window window{"floating", 600, 400};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    CHECK(ui.setStyle("window { padding: 0; } column { gap: 0; } textarea { flex: 1; width: 100%; }"));
    std::string doc = "hello";
    int closes = 0;
    ui.add(column({}, 
        textarea("", doc).id("doc"),
        floating(
            row({}, 
                input("Find").id("find-text"),
                button({"down", nullptr}, "Down", nullptr)
            )
        ).at("doc", "top right").id("bar"),
        floating(input("Name").id("modal-text")).modal().id("modal")
    ));
    auto bar = ui.find<Floating>("bar");
    auto modal = ui.find<Floating>("modal");
    auto find_text = ui.find<Input>("find-text");
    CHECK(bar && modal && !bar.isOpen() && !findText(ui, "Down") && !ui.find<Dialog>("bar"));
    ui.on("down", [&] { ++closes; });
    clickText(ui, "hello");
    press(ui, Key::End);
    bar.open();
    const TextCommand* down = findText(ui, "Down");
    CHECK(bar.isOpen() && down && down->x > 450);
    float before_x = down ? down->x : 0;
    typeText(ui, "abc");
    CHECK(find_text.text() == "abc" && doc == "hello");
    clickText(ui, "hello");
    typeText(ui, "x");
    CHECK(doc.find('x') != std::string::npos && bar.isOpen());
    clickText(ui, "Down");
    CHECK(closes == 1 && bar.isOpen());
    clickText(ui, "abc");
    press(ui, Key::Escape);
    CHECK(!bar.isOpen() && !findText(ui, "Down"));
    typeText(ui, "y");
    CHECK(doc.find('y') != std::string::npos && find_text.text() == "abc");
    bar.open();
    findText(ui, "Down");
    SDL_SetWindowSize(FrameProbe::native(window), 800, 400);
    Event resize;
    resize.type = EventType::Resize;
    UiAccess::handle(ui, resize);
    down = findText(ui, "Down");
    CHECK(down && down->x > before_x + 150);
    bar.close();
    std::string doc_before = doc;
    modal.open();
    CHECK(modal.isOpen() && findText(ui, "Name"));
    clickText(ui, doc_before);
    typeText(ui, "m");
    CHECK(doc == doc_before && ui.find<Input>("modal-text").text() == "m");
    press(ui, Key::Escape);
    CHECK(!modal.isOpen());
    typeText(ui, "z");
    CHECK(doc != doc_before);
    ui.add(floating(label({}, "Lost")).at("nope", "top left").id("lost"));
    ui.find<Floating>("lost").open();
    const TextCommand* lost = findText(ui, "Lost");
    CHECK(lost && lost->x < 40 && lost->y < 40);
    CHECK(ui.getError().find("no widget has the id 'nope'") != std::string::npos);
    Floating none;
    none.open();
    CHECK(!none.isOpen());
}

static void testReplace() {
    Window window{"replace", 600, 400};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int changes = 0;
    bool show_row = false;
    auto box = textarea("").onChange([&] { ++changes; });
    auto line = input("");
    ui.add(column({}, 
        box,
        row({}, 
            label({}, "Replace row"),
            button({"hidden-button", nullptr}, "Hidden button", nullptr)
        ).visible([&show_row] { return show_row; }).id("replace-row"),
        line,
        label({}, "Last")
    ));
    box.setText("Cat cat CAT 고양이 cat");
    CHECK(box.find("cat"));
    box.replace("dog");
    CHECK(box.text() == "dog cat CAT 고양이 cat" && !box.hasSelection() && changes == 1);
    box.undo();
    CHECK(box.text() == "Cat cat CAT 고양이 cat");
    CHECK(box.replaceAll("cat", "개", {.matchCase = true}) == 2);
    CHECK(box.text() == "Cat 개 CAT 고양이 개" && changes == 3);
    box.undo();
    CHECK(box.text() == "Cat cat CAT 고양이 cat" && changes == 4);
    CHECK(box.replaceAll("CAT", "x") == 4 && box.text() == "x x x 고양이 x");
    CHECK(box.replaceAll("고양이", "") == 1 && box.text() == "x x x  x");
    int before = changes;
    CHECK(box.replaceAll("none", "y") == 0 && box.replaceAll("", "y") == 0 && changes == before);
    box.setText("aaaa");
    CHECK(box.replaceAll("aa", "b") == 2 && box.text() == "bb");
    box.setText("ab");
    press(ui, Key::End);
    box.replace("");
    CHECK(box.text() == "ab");
    line.setText("one");
    line.selectAll();
    line.replace("two\nlines");
    CHECK(line.text().find('\n') == std::string::npos && line.text() != "one");
    TextArea empty;
    empty.replace("x");
    CHECK(empty.replaceAll("a", "b") == 0);
    const TextCommand* last = findText(ui, "Last");
    float hidden_y = last ? last->y : 0;
    CHECK(!findText(ui, "Replace row"));
    show_row = true;
    CHECK(FrameProbe::changed(ui));
    const TextCommand* shown = findText(ui, "Replace row");
    last = findText(ui, "Last");
    CHECK(shown && last && last->y > hidden_y + 10);
    clickText(ui, "Hidden button");
    press(ui, Key::Tab);
    show_row = false;
    CHECK(!findText(ui, "Replace row") && !findText(ui, "Hidden button"));
    std::vector<std::string> focus_order;
    ui.on("hidden-button", [&] { focus_order.push_back("clicked"); });
    clickText(ui, "Last");
    for (int i = 0; i < 6; ++i) press(ui, Key::Tab);
    press(ui, Key::Space);
    CHECK(focus_order.empty());
    auto row_widget = ui.find<Widget>("replace-row");
    row_widget.visible([] { return true; });
    CHECK(findText(ui, "Replace row"));
}

static void testSelectedText() {
    Window window{"selected", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int changes = 0;
    auto box = textarea("").onChange([&] { ++changes; });
    auto line = input("");
    ui.add(column({}, box, line));
    box.setText("안녕 hello");
    CHECK(box.selectedText().empty());
    CHECK(box.find("안녕") && box.selectedText() == "안녕");
    box.selectAll();
    CHECK(box.selectedText() == "안녕 hello" && changes == 0);
    clickText(ui, "안녕 hello");
    press(ui, Key::End);
    press(ui, Key::Left, true, true);
    CHECK(box.selectedText() == "hello");
    box.setText("other");
    CHECK(box.selectedText().empty());
    line.setText("abc");
    line.selectAll();
    CHECK(line.selectedText() == "abc");
    TextArea empty;
    CHECK(empty.selectedText().empty());
}

static void testGoToLine() {
    Window window{"goto", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int changes = 0;
    auto box = textarea("", 3).onChange([&] { ++changes; });
    ui.add(column({}, box));
    CHECK(box.lineCount() == 1 && box.line() == 1);
    std::string text = "첫째 줄이 아주 길어서 화면에서 여러 번 접혀 보이는 글입니다 정말로 아주 깁니다\n둘째\n";
    for (int i = 3; i <= 40; ++i) text += "줄 " + std::to_string(i) + "\n";
    text += "마지막";
    box.setText(text);
    UiAccess::paint(ui);
    CHECK(box.lineCount() == 41);
    CHECK(box.goToLine(2) && box.line() == 2 && !box.hasSelection());
    typeText(ui, "");
    CHECK(box.goToLine(41) && box.line() == 41 && findText(ui, "마지막"));
    CHECK(box.goToLine(1) && box.line() == 1 && !findText(ui, "마지막"));
    CHECK(box.goToLine(30) && findText(ui, "줄 30"));
    box.selectAll();
    CHECK(!box.goToLine(0) && !box.goToLine(42) && box.hasSelection());
    CHECK(box.goToLine(40) && !box.hasSelection() && box.line() == 40);
    box.replace("X");
    CHECK(box.selectedText().empty() && box.text().find("X줄 40") != std::string::npos);
    box.undo();
    box.setText("a\n");
    CHECK(box.lineCount() == 2 && box.goToLine(2) && box.line() == 2);
    CHECK(changes == 2 && !box.canUndo());
    TextArea empty;
    CHECK(empty.lineCount() == 0 && empty.line() == 0 && !empty.goToLine(1));
}

static std::vector<const TextCommand*> textsWith(Ui& ui, const std::string& part) {
    UiAccess::paint(ui);
    std::vector<const TextCommand*> out;
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text.find(part) != std::string::npos) out.push_back(&t);
    return out;
}

static void testWordWrap() {
    Window window{"wrap", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    auto box = textarea("", 4);
    ui.add(column({}, box));
    std::string longLine;
    for (int i = 0; i < 30; ++i) longLine += "word" + std::to_string(i) + " ";
    longLine += "END";
    box.setText(longLine + "\nsecond");
    CHECK(box.wraps());
    CHECK(textsWith(ui, "END").size() == 1 && textsWith(ui, "END")[0]->text.find("word0") == std::string::npos);
    int lines = box.lineCount();
    box.setWrap(false);
    CHECK(!box.wraps());
    auto full = textsWith(ui, "word0");
    CHECK(full.size() == 1 && full[0]->text == longLine && box.lineCount() == lines);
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
    float scrolled = full[0]->x;
    CHECK(scrolled < left);
    send(ui, EventType::MouseDown, left + 2, full[0]->y + 4);
    send(ui, EventType::MouseUp, left + 2, full[0]->y + 4);
    typeText(ui, "#");
    CHECK(box.text().find('#') > 4 && box.text().find('#') != std::string::npos);
    box.undo();
    float before_wheel = textsWith(ui, "word0")[0]->x;
    wheel.shift = false;
    UiAccess::handle(ui, wheel);
    CHECK(textsWith(ui, "word0")[0]->x == before_wheel);
    box.goToLine(2);
    CHECK(box.find("END") && textsWith(ui, "END").size() == 1);
    full = textsWith(ui, "END");
    CHECK(full[0]->x < left);
    box.setWrap(true);
    CHECK(box.wraps() && textsWith(ui, "END").size() == 1 && textsWith(ui, "END")[0]->text.find("word0") == std::string::npos && textsWith(ui, "END")[0]->x == left);
    CHECK(ui.setStyle("textarea { white-space: nowrap; }"));
    TextArea fresh = textarea("", 3);
    ui.add(fresh);
    fresh.setText(longLine);
    UiAccess::paint(ui);
    CHECK(!fresh.wraps() && box.wraps());
    fresh.setWrap(true);
    UiAccess::paint(ui);
    CHECK(fresh.wraps());
    TextArea empty;
    empty.setWrap(false);
    CHECK(!empty.wraps());
}

static void testColumn() {
    Window window{"column", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    auto box = textarea("", 4);
    ui.add(column({}, box));
    CHECK(box.column() == 1 && box.line() == 1);
    std::string longLine;
    for (int i = 0; i < 20; ++i) longLine += "word ";
    box.setText("abc\n가나다\n\tx\n" + longLine + "end");
    UiAccess::paint(ui);
    auto first = textsWith(ui, "end");
    CHECK(!first.empty());
    if (first.empty()) return;
    send(ui, EventType::MouseDown, first[0]->x + 2, first[0]->y + 4);
    send(ui, EventType::MouseUp, first[0]->x + 2, first[0]->y + 4);
    CHECK(box.goToLine(1) && box.column() == 1);
    press(ui, Key::End);
    CHECK(box.line() == 1 && box.column() == 4);
    press(ui, Key::Right);
    CHECK(box.line() == 2 && box.column() == 1);
    press(ui, Key::End);
    CHECK(box.line() == 2 && box.column() == 4);
    press(ui, Key::Left);
    CHECK(box.column() == 3);
    CHECK(box.goToLine(3));
    press(ui, Key::Right);
    CHECK(box.column() == 2);
    press(ui, Key::End);
    CHECK(box.column() == 3);
    for (int wrap = 0; wrap < 2; ++wrap) {
        box.setWrap(wrap == 0);
        UiAccess::paint(ui);
        CHECK(box.find("end"));
        press(ui, Key::Right);
        CHECK(box.line() == 4 && box.column() == static_cast<int>(longLine.size()) + 4);
    }
    TextArea empty;
    CHECK(empty.column() == 0);
}

static void testZoom() {
    Window window{"zoom", 500, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    auto box = textarea("", 4);
    auto name = input("Name");
    ui.add(column({}, box, name));
    std::string longLine;
    for (int i = 0; i < 12; ++i) longLine += "word ";
    box.setText("alpha\n" + longLine + "end");
    name.setText("plain");
    CHECK(box.zoom() == 100);
    auto first = textsWith(ui, "alpha");
    CHECK(first.size() == 1 && first[0]->size == 16);
    std::size_t wide16 = textsWith(ui, "word")[0]->text.size();
    CHECK(box.find("pha"));
    std::string selected = box.selectedText();
    box.setZoom(200);
    CHECK(box.zoom() == 200);
    UiAccess::paint(ui);
    first = textsWith(ui, "alpha");
    CHECK(first.size() == 1 && first[0]->size == 32);
    CHECK(textsWith(ui, "plain").size() == 1 && textsWith(ui, "plain")[0]->size == 16);
    CHECK(!textsWith(ui, "word").empty() && textsWith(ui, "word")[0]->text.size() < wide16);
    CHECK(box.selectedText() == selected && box.line() == 1 && box.column() == 6);
    CHECK(box.goToLine(2) && box.line() == 2);
    CHECK(ui.setStyle("textarea { font-size: 20px; }"));
    box.goToLine(1);
    UiAccess::paint(ui);
    first = textsWith(ui, "alpha");
    CHECK(!first.empty() && first[0]->size == 40);
    box.setZoom(5);
    CHECK(box.zoom() == 10);
    box.setZoom(900);
    CHECK(box.zoom() == 500);
    box.setZoom(100);
    UiAccess::paint(ui);
    first = textsWith(ui, "alpha");
    CHECK(!first.empty() && first[0]->size == 20);
    box.setWrap(false);
    box.setZoom(300);
    UiAccess::paint(ui);
    CHECK(textsWith(ui, "word").size() == 1);
    TextArea empty;
    empty.setZoom(150);
    CHECK(empty.zoom() == 0);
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
    {
        Window window{"ctrl-wheel", 500, 300};
        Renderer renderer{window};
        Ui ui{window, renderer};
        ui.setFont(font, 16);
        auto box = textarea("", 3).id("ed");
        ui.add(column({}, box));
        std::string text;
        for (int i = 0; i < 30; ++i) text += "line " + std::to_string(i) + "\n";
        box.setText(text);
        box.goToLine(1);
        int fired = 0;
        ui.on("ed", "zoom", [&] { ++fired; });
        auto first = textsWith(ui, "line 0");
        CHECK(first.size() == 1);
        float x = first[0]->x + 4, y = first[0]->y + 4;
        ctrlWheel(ui, x, y, 1);
        CHECK(box.zoom() == 110 && fired == 1);
        ctrlWheel(ui, x, y, -1);
        ctrlWheel(ui, x, y, -1);
        CHECK(box.zoom() == 90 && fired == 3);
        CHECK(textsWith(ui, "line 0").size() == 1);
        box.setZoom(150);
        CHECK(fired == 3);
        box.setZoom(500);
        ctrlWheel(ui, x, y, 1);
        CHECK(box.zoom() == 500 && fired == 3);
        box.setZoom(10);
        ctrlWheel(ui, x, y, -1);
        CHECK(box.zoom() == 10 && fired == 3);
        box.setZoom(100);
        UiAccess::paint(ui);
        first = textsWith(ui, "line 0");
        x = first[0]->x + 4;
        y = first[0]->y + 4;
        ctrlWheel(ui, x, y, -3, false);
        CHECK(box.zoom() == 100 && fired == 3 && textsWith(ui, "line 0").empty());
        ui.on("ed", "zoom", std::function<void(int)>([](int) {}));
        CHECK(ui.getError().find("'ed' is not a pages, so zoom") != std::string::npos);
    }
    {
        App app("Notepad", 600, 400);
        app.add(Component([] { return titleBar({}, tabbar({"One", "Two"}).pages("docs").id("tabs")); }));
        app.add(Component([] { return pages([] { return textarea(""); }).id("docs"); }, [](Ui& ui) {
            ui.on("docs", "zoom", [&ui](int page) {
                Pages docs = ui.find<Pages>("docs");
                for (int i = 0; i < docs.size(); ++i) docs.at<TextArea>(i).setZoom(docs.at<TextArea>(page).zoom());
            });
        }));
        Ui& ui = app.open("ctrl-wheel-pages", 600, 400);
        ui.setFont(font, 16);
        CHECK(ui.setStyle("pages, textarea { flex: 1; }"));
        int seen = -1;
        ui.on("docs", "zoom", [&seen](int page) { seen = page; });
        int step = 0;
        ui.every(20, [&] {
            ++step;
            if (step == 2) {
                ui.find<TabBar>("tabs").setIndex(1);
                ui.find<Pages>("docs").current<TextArea>().setText("second page");
            }
            if (step == 4) {
                auto t = textsWith(ui, "second page");
                CHECK(t.size() == 1);
                if (!t.empty()) ctrlWheel(ui, t[0]->x + 4, t[0]->y + 4, 1);
            }
            if (step == 6) {
                Pages docs = ui.find<Pages>("docs");
                CHECK(seen == 1 && docs.at<TextArea>(1).zoom() == 110 && docs.at<TextArea>(0).zoom() == 110);
                ui.find<TabBar>("tabs").add("Three");
            }
            if (step == 8) {
                Pages docs = ui.find<Pages>("docs");
                auto t = textsWith(ui, "second page");
                CHECK(docs.size() == 3 && t.empty());
                ui.find<Pages>("docs").current<TextArea>().setText("third");
            }
            if (step == 10) {
                auto t = textsWith(ui, "third");
                CHECK(t.size() == 1);
                if (!t.empty()) ctrlWheel(ui, t[0]->x + 4, t[0]->y + 4, -1);
            }
            if (step == 12) {
                CHECK(seen == 2 && ui.find<Pages>("docs").at<TextArea>(2).zoom() == 90 && ui.find<Pages>("docs").at<TextArea>(0).zoom() == 90);
                app.quit();
            }
        });
        app.run();
    }
}

static void testFonts() {
    std::vector<std::string> families = systemFonts();
    CHECK(!families.empty());
    CHECK(std::find(families.begin(), families.end(), "DejaVu Sans Mono") != families.end());
    CHECK(std::find(families.begin(), families.end(), "DejaVu Sans") != families.end());
    for (std::size_t i = 1; i < families.size(); ++i) CHECK(families[i - 1] != families[i]);
    Window window{"fonts", 500, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    auto box = textarea("", 4);
    auto name = input("Name");
    ui.add(column({}, box, name));
    box.setText("mono text");
    name.setText("field");
    CHECK(box.fontSize() == 16 && name.fontSize() == 16);
    CHECK(box.font() == "DejaVu Sans");
    const Font* before = textsWith(ui, "mono text")[0]->font;
    box.setFont("DejaVu Sans Mono");
    CHECK(box.font() == "DejaVu Sans Mono" && ui.getError().empty());
    UiAccess::paint(ui);
    auto t = textsWith(ui, "mono text");
    CHECK(t.size() == 1 && t[0]->font != before && t[0]->font && t[0]->font->ok());
    CHECK(textsWith(ui, "field")[0]->font == before);
    box.setFont("No Such Font");
    CHECK(box.font() == "DejaVu Sans Mono" && ui.getError() == "unknown font 'No Such Font'\n");
    UiAccess::paint(ui);
    CHECK(textsWith(ui, "mono text")[0]->font == t[0]->font);
    box.setFont("DejaVu Sans Mono");
    CHECK(ui.getError().empty());
    box.setFontSize(20);
    UiAccess::paint(ui);
    CHECK(box.fontSize() == 20 && textsWith(ui, "mono text")[0]->size == 20);
    box.setZoom(150);
    UiAccess::paint(ui);
    CHECK(box.fontSize() == 20 && textsWith(ui, "mono text")[0]->size == 30);
    CHECK(ui.setStyle("textarea { font-size: 12px; }"));
    UiAccess::paint(ui);
    CHECK(textsWith(ui, "mono text")[0]->size == 30);
    box.setFontSize(0);
    UiAccess::paint(ui);
    CHECK(box.fontSize() == 12 && textsWith(ui, "mono text")[0]->size == 18);
    box.setFont("");
    UiAccess::paint(ui);
    CHECK(box.font() == "DejaVu Sans" && textsWith(ui, "mono text")[0]->font == before);
    name.setFont("DejaVu Sans Mono");
    name.setFontSize(24);
    UiAccess::paint(ui);
    CHECK(name.font() == "DejaVu Sans Mono" && textsWith(ui, "field")[0]->size == 24 && textsWith(ui, "field")[0]->font != before);
    TextArea empty;
    empty.setFont("DejaVu Sans Mono");
    CHECK(empty.font().empty() && empty.fontSize() == 0);
}

int main() {
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::printf("no font, skipped\n");
        return 77;
    }
    testOwnedValues();
    testHandleAfterClose();
    testFindAndOn();
    testDuplicateIds();
    testBoundStillWorks();
    testAppOpenBuild();
    testItemsOn();
    testOpenNew();
    testComponents();
    testAppSettings();
    testOwnedTabBar();
    testLinkedPages();
    testShownAfterFirstFrame();
    testPageChange();
    testTabCloseRequest();
    testEditCommands();
    testEditState();
    testFind();
    testModified();
    testOwnedDialog();
    testBlurSelection();
    testFloating();
    testReplace();
    testSelectedText();
    testGoToLine();
    testWordWrap();
    testColumn();
    testZoom();
    testCtrlWheel();
    testFonts();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
