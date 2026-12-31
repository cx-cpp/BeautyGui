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

static Font font;

struct Fixture {
    Window window{"api", 700, 600};
    Renderer renderer{window};
    Ui ui{window, renderer};

    Fixture() { ui.setFont(font, 16); }
};

static void send(Ui& ui, EventType type, float x, float y, MouseButton button = MouseButton::Left, int clicks = 1) {
    cx::gui::Event e;
    e.type = type;
    e.x = x;
    e.y = y;
    e.button = button;
    e.clicks = clicks;
    UiAccess::handle(ui, e);
}

static void press(Ui& ui, Key k, bool ctrl = false, bool shift = false) {
    cx::gui::Event e;
    e.type = EventType::KeyDown;
    e.key = k;
    e.ctrl = ctrl;
    e.shift = shift;
    UiAccess::handle(ui, e);
}

static void typeText(Ui& ui, const std::string& text) {
    cx::gui::Event e;
    e.type = EventType::Text;
    e.text = text;
    UiAccess::handle(ui, e);
}

static const TextCommand* findText(Ui& ui, const std::string& s) {
    UiAccess::paint(ui);
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text == s) return &t;
    return nullptr;
}

static void clickText(Ui& ui, const std::string& s, int clicks = 1, MouseButton button = MouseButton::Left) {
    const TextCommand* t = findText(ui, s);
    CHECK(t);
    if (!t) return;
    float x = t->x + 2;
    float y = t->y + 4;
    send(ui, EventType::MouseDown, x, y, button, clicks);
    send(ui, EventType::MouseUp, x, y, button, clicks);
}

static int clicks = 0;
static int lastValue = 0;

static void countClick(Ui&) { ++clicks; }

static void countWith(Ui&, int value) {
    ++clicks;
    lastValue = value;
}

static void testButtonsAndValues() {
    Fixture f;
    f.ui.add(column(
        {"body", nullptr},
        label({"title", "big"}, "Hello"),
        button({"go", nullptr, "Run it"}, "Go", nullptr),
        button({"up", nullptr, nullptr}, "Up", nullptr),
        checkbox({"bold", nullptr}, "Bold", false),
        toggle({"dark", nullptr}, "Dark", true),
        progress({"load", nullptr}, 0, 100),
        slider({"volume", nullptr}, 0, 100, 50),
        spin({"count", nullptr}, 0, 10, 3)
    ));
    clicks = 0;
    f.ui.onClick("go", countClick);
    f.ui.onClick("up", countWith, 7);
    clickText(f.ui, "Go");
    CHECK(clicks == 1);
    clickText(f.ui, "Up");
    CHECK(clicks == 2 && lastValue == 7);
    int changes = 0;
    f.ui.onChange("bold", [&changes](Ui&) { ++changes; });
    clickText(f.ui, "Bold");
    CHECK(changes == 1 && f.ui.getChecked("bold"));
    CHECK(f.ui.getChecked("dark"));
    f.ui.change("dark", false);
    CHECK(!f.ui.getChecked("dark"));
    f.ui.change("title", "World");
    CHECK(f.ui.getText("title") == "World" && findText(f.ui, "World"));
    f.ui.change("go", std::string("Start"));
    CHECK(findText(f.ui, "Start"));
    f.ui.change("load", 40);
    CHECK(f.ui.getNumber("load") == 40);
    f.ui.change("load", 140.0);
    CHECK(f.ui.getNumber("load") == 100);
    CHECK(f.ui.getNumber("volume") == 50);
    f.ui.change("volume", 70.4);
    CHECK(f.ui.getNumber("volume") == 70);
    CHECK(f.ui.getNumber("count") == 3);
    f.ui.setEnabled("go", false);
    clickText(f.ui, "Start");
    CHECK(clicks == 2);
    f.ui.setEnabled("go", true);
    clickText(f.ui, "Start");
    CHECK(clicks == 3);
    f.ui.setVisible("up", false);
    CHECK(!findText(f.ui, "Up"));
    f.ui.setVisible("up", true);
    CHECK(findText(f.ui, "Up"));
    CHECK(f.ui.getError().empty());
    f.ui.change("missing", true);
    CHECK(f.ui.getError().find("missing") != std::string::npos);
}

static void testInputs() {
    Fixture f;
    f.ui.add(column(
        {nullptr, nullptr},
        input({"name", nullptr}, "Name", "Ann"),
        textarea({"editor", nullptr}, "Type here", "hello"),
        radio({"size", nullptr}, {"Small", "Large"}, 1),
        dropdown({"font", nullptr}, {"Sans", "Mono"}, 0)
    ));
    CHECK(f.ui.getText("name") == "Ann" && f.ui.getText("editor") == "hello");
    int submits = 0;
    int changes = 0;
    f.ui.onSubmit("name", [&submits](Ui&) { ++submits; });
    f.ui.onChange("editor", [&changes](Ui&) { ++changes; });
    clickText(f.ui, "hello");
    press(f.ui, Key::End, true);
    typeText(f.ui, "!");
    CHECK(f.ui.getText("editor") == "hello!" && changes >= 1);
    clickText(f.ui, "Ann");
    press(f.ui, Key::Enter);
    CHECK(submits == 1);
    f.ui.change("name", "Bob");
    CHECK(findText(f.ui, "Bob"));
    CHECK(f.ui.getIndex("size") == 1 && f.ui.getText("size") == "Large");
    int radio = 0;
    f.ui.onChange("size", [&radio](Ui&) { ++radio; });
    clickText(f.ui, "Small");
    CHECK(f.ui.getIndex("size") == 0 && radio == 1);
    f.ui.change("size", std::vector<std::string>{"A", "B", "C"});
    CHECK(findText(f.ui, "C"));
    clickText(f.ui, "C");
    CHECK(f.ui.getIndex("size") == 2 && radio == 2);
    CHECK(f.ui.getText("font") == "Sans");
    f.ui.change("font", 1);
    CHECK(findText(f.ui, "Mono"));
    TextArea editor = f.ui.findTextarea("editor");
    CHECK(editor);
    editor.selectAll();
    CHECK(editor.getSelection() == "hello!");
    editor.replace("one\ntwo");
    CHECK(f.ui.getText("editor") == "one\ntwo" && editor.getLineCount() == 2);
    CHECK(editor.canUndo());
    editor.undo();
    CHECK(f.ui.getText("editor") == "hello!");
    CHECK(!f.ui.findTextarea("name"));
    CHECK(f.ui.findInput("name"));
    CHECK(f.ui.getError().find("not a textarea") != std::string::npos);
}

static void testData() {
    Fixture f;
    std::vector<TreeNode> nodes{{"root", {{"child", {}, false, 2}}, true, 1}};
    f.ui.add(column(
        {nullptr, nullptr},
        list({"files", nullptr}, {"a.txt", "b.txt"}, -1),
        table({"people", nullptr}, {"Name", "Age"}, {{"Ann", "30"}, {"Bob", "40"}}, -1),
        tree({"tree", nullptr}, nodes, -1)
    ));
    int opened = -5;
    f.ui.onOpen("files", [&opened](Ui&, int index) { opened = index; });
    clickText(f.ui, "b.txt");
    CHECK(f.ui.getIndex("files") == 1 && f.ui.getText("files") == "b.txt");
    clickText(f.ui, "b.txt", 2);
    CHECK(opened == 1);
    f.ui.change("files", std::vector<std::string>{"c.txt"});
    CHECK(findText(f.ui, "c.txt"));
    clickText(f.ui, "Bob");
    CHECK(f.ui.getIndex("people") == 1);
    f.ui.change("people", std::vector<std::vector<std::string>>{{"Cy", "5"}});
    CHECK(findText(f.ui, "Cy"));
    clickText(f.ui, "child");
    CHECK(f.ui.getIndex("tree") == 2);
}

static void testTabsAndPages() {
    Fixture f;
    std::vector<NodePtr> docs;
    docs.push_back(textarea({nullptr, "doc"}, nullptr, "first"));
    docs.push_back(textarea({nullptr, "doc"}, nullptr, "second"));
    f.ui.add(column(
        {nullptr, nullptr},
        tabBar({"tabs", nullptr}, {"One", "Two"}, 0),
        pages({"documents", nullptr}, std::move(docs), 0)
    ));
    f.ui.onChange("tabs", [](Ui& ui) { ui.change("documents", ui.getIndex("tabs")); });
    CHECK(findText(f.ui, "first") && !findText(f.ui, "second"));
    clickText(f.ui, "Two");
    CHECK(f.ui.getIndex("tabs") == 1 && f.ui.getIndex("documents") == 1);
    CHECK(findText(f.ui, "second") && !findText(f.ui, "first"));
    Pages docsPages = f.ui.findPages("documents");
    CHECK(docsPages.getCount() == 2 && docsPages.getCurrent() == 1);
    TextArea current = docsPages.findTextarea(nullptr);
    current.selectAll();
    CHECK(current.getSelection() == "second");
    TabBar tabs = f.ui.findTabBar("tabs");
    tabs.add("Three");
    docsPages.add(textarea({nullptr, "doc"}, nullptr, "third"));
    f.ui.change("documents", 2);
    CHECK(tabs.getCount() == 3 && tabs.getTitle(2) == "Three" && f.ui.getIndex("tabs") == 2);
    CHECK(findText(f.ui, "third"));
    CHECK(!tabs.getDirty(1));
    tabs.setDirty(1, true);
    CHECK(tabs.getDirty(1) && !tabs.getDirty(0) && !tabs.getDirty(-1) && !tabs.getDirty(3));
    tabs.setDirty(1, false);
    CHECK(!tabs.getDirty(1) && !TabBar().getDirty(0));
    tabs.setTitle(0, "First");
    tabs.setData(0, "/tmp/a.txt");
    CHECK(tabs.getData(0) == "/tmp/a.txt" && findText(f.ui, "First"));
    int asked = -1;
    f.ui.onClose("tabs", [&asked](Ui& ui, int index) {
        asked = index;
        ui.findTabBar("tabs").remove(index);
        ui.findPages("documents").remove(index);
    });
    tabs.close(0);
    send(f.ui, EventType::MouseMove, 1, 1);
    CHECK(asked == 0);
    CHECK(tabs.getCount() == 2 && docsPages.getCount() == 2);
    CHECK(docsPages.findTextarea(0));
}

static void testMenus() {
    Fixture f;
    f.ui.add(menuBar(
        {nullptr, nullptr},
        menu(
            {nullptr, nullptr},
            "File",
            item({"save", nullptr}, "Save", nullptr),
            checkItem({"wrap", nullptr}, "Wrap", true),
            submenu({"recent", nullptr}, "Recent", item({"none", nullptr}, "None", nullptr))
        )
    ));
    f.ui.add(column({nullptr, nullptr}, textarea({"editor", nullptr}, nullptr, "text")));
    f.ui.setShortcut("save", "Ctrl+S");
    int saves = 0;
    int old = 0;
    f.ui.onClick("save", [&old](Ui&) { ++old; });
    f.ui.onClick("save", [&saves](Ui&) { ++saves; });
    press(f.ui, Key::S, true);
    CHECK(saves == 1 && old == 0);
    clickText(f.ui, "File");
    CHECK(findText(f.ui, "Ctrl+S"));
    clickText(f.ui, "Wrap");
    CHECK(!f.ui.getChecked("wrap"));
    std::vector<NodePtr> recent;
    recent.push_back(item({"recent-0", nullptr}, "a.txt", nullptr));
    recent.push_back(item({"recent-1", nullptr}, "b.txt", nullptr));
    f.ui.change("recent", std::move(recent));
    int picked = -1;
    f.ui.onClick("recent-1", [&picked](Ui&, int which) { picked = which; }, 1);
    clickText(f.ui, "File");
    clickText(f.ui, "Recent");
    clickText(f.ui, "b.txt");
    CHECK(picked == 1);
}

static void testItemList() {
    Fixture f;
    f.ui.add(menuBar(
        {nullptr, nullptr},
        menu(
            {nullptr, nullptr},
            "File",
            submenu({nullptr, nullptr}, "Recent", itemList({"recent", nullptr}, {"a.txt", "b.txt"}), separator(), item({"clear-recent", nullptr}, "Clear list", nullptr))
        )
    ));
    f.ui.add(column({nullptr, nullptr}, label({"body", nullptr}, "Body")));
    f.ui.add(contextMenu({nullptr, nullptr}, "body", itemList({"choices", nullptr}, {"one", "two"})));
    std::vector<int> picks;
    f.ui.onClick("recent", [&picks](Ui& ui, int index) {
        picks.push_back(index);
        ui.change("recent", std::vector<std::string>{"new.txt"});
    });
    f.ui.onClick("clear-recent", [](Ui& ui) { ui.change("recent", std::vector<std::string>{}); });
    int extra = -1;
    f.ui.onClick("choices", [&extra](Ui&, int index, int base) { extra = base + index; }, 10);
    int plain = 0;
    f.ui.onClick("choices", [&plain](Ui& ui) { plain += static_cast<int>(ui.getText("choices").size()); });
    f.ui.onClick("choices", [&extra](Ui&, int index, int base) { extra = base + index; }, 10);
    CHECK(f.ui.getText("recent").empty());
    clickText(f.ui, "File");
    clickText(f.ui, "Recent");
    CHECK(findText(f.ui, "a.txt") && findText(f.ui, "b.txt") && findText(f.ui, "Clear list"));
    clickText(f.ui, "b.txt");
    CHECK((picks == std::vector<int>{1}) && f.ui.getText("recent") == "b.txt" && f.ui.getIndex("recent") == -1);
    clickText(f.ui, "File");
    clickText(f.ui, "Recent");
    CHECK(findText(f.ui, "new.txt") && !findText(f.ui, "a.txt") && findText(f.ui, "Clear list"));
    f.ui.change("recent", std::vector<std::string>{"c.txt", "b.txt"});
    CHECK(f.ui.getText("recent") == "b.txt" && f.ui.getIndex("recent") == 1);
    clickText(f.ui, "Clear list");
    CHECK(f.ui.getText("recent") == "b.txt" && f.ui.getIndex("recent") == -1);
    clickText(f.ui, "File");
    clickText(f.ui, "Recent");
    CHECK(!findText(f.ui, "new.txt") && !findText(f.ui, "c.txt") && findText(f.ui, "Clear list"));
    press(f.ui, Key::Escape);
    press(f.ui, Key::Escape);
    f.ui.change("recent", std::vector<std::string>{"x.txt", "y.txt"});
    f.ui.onClick("recent", [&picks](Ui& ui, int index) { picks.push_back(index + static_cast<int>(ui.getText("recent").size())); });
    clickText(f.ui, "File");
    clickText(f.ui, "Recent");
    clickText(f.ui, "x.txt");
    CHECK(picks.back() == 5 && f.ui.getText("recent") == "x.txt");
    clickText(f.ui, "Body", 1, MouseButton::Right);
    clickText(f.ui, "two");
    CHECK(extra == 11 && f.ui.getText("choices") == "two");
    CHECK(plain == 0);
    f.ui.onClick("choices", [&plain](Ui& ui) { plain += static_cast<int>(ui.getText("choices").size()); });
    clickText(f.ui, "Body", 1, MouseButton::Right);
    clickText(f.ui, "one");
    CHECK(plain == 3 && extra == 11 && f.ui.getText("choices") == "one");
    f.ui.onClick("choices", [&plain](Ui&, int index) { plain += 100 + index; });
    clickText(f.ui, "Body", 1, MouseButton::Right);
    clickText(f.ui, "two");
    CHECK(plain == 104);
    f.ui.onClick("choices", [&plain](Ui&) { plain += 1000; });
    clickText(f.ui, "Body", 1, MouseButton::Right);
    clickText(f.ui, "two");
    CHECK(plain == 1104 && f.ui.getError().empty());
    f.ui.onSubmit("choices", [](Ui&) {});
    CHECK(f.ui.getError().find("'choices' (itemlist) has no submit event") != std::string::npos);
}

static void testMenuOpen() {
    Fixture f;
    f.ui.add(menuBar(
        {nullptr, nullptr},
        menu({"edit", nullptr}, "Edit", item({"cut", nullptr}, "Cut", nullptr), submenu({"more", nullptr}, "More", item({"deep", nullptr}, "Deep", nullptr)))
    ));
    f.ui.add(column({nullptr, nullptr}, label({"area", nullptr}, "Area")));
    f.ui.add(contextMenu({"menu", nullptr}, "area", item({"copy", nullptr}, "Copy", nullptr)));
    bool allow = false;
    int opens = 0;
    int cuts = 0;
    int more = 0;
    int context = 0;
    f.ui.onOpen("edit", [&](Ui& ui) {
        ++opens;
        ui.setEnabled("cut", allow);
    });
    f.ui.onOpen("more", [&more](Ui&, int step) { more += step; }, 5);
    f.ui.onOpen("menu", [&context](Ui&) { ++context; });
    f.ui.onClick("cut", [&cuts](Ui&) { ++cuts; });
    clickText(f.ui, "Edit");
    CHECK(opens == 1);
    clickText(f.ui, "Cut");
    CHECK(cuts == 0 && findText(f.ui, "Cut"));
    press(f.ui, Key::Escape);
    allow = true;
    clickText(f.ui, "Edit");
    CHECK(opens == 2);
    clickText(f.ui, "More");
    CHECK(more == 5);
    clickText(f.ui, "Cut");
    CHECK(cuts == 1);
    clickText(f.ui, "Area", 1, MouseButton::Right);
    CHECK(context == 1 && findText(f.ui, "Copy"));
    CHECK(f.ui.getError().empty());
}

static void testContextAndDialog() {
    Fixture f;
    f.ui.add(column({nullptr, nullptr}, label({"area", nullptr}, "Right click here")));
    f.ui.add(contextMenu({"menu", nullptr}, "area", item({"copy", nullptr}, "Copy", nullptr)));
    f.ui.add(dialog({"about", nullptr}, "About", label({}, "Version")));
    int copies = 0;
    f.ui.onClick("copy", [&copies](Ui&) { ++copies; });
    clickText(f.ui, "Right click here", 1, MouseButton::Right);
    CHECK(findText(f.ui, "Copy"));
    clickText(f.ui, "Copy");
    CHECK(copies == 1);
    f.ui.setVisible("menu", true);
    clickText(f.ui, "Copy");
    CHECK(copies == 2);
    CHECK(!findText(f.ui, "Version"));
    f.ui.setVisible("about", true);
    CHECK(findText(f.ui, "Version"));
    int closes = 0;
    f.ui.onClose("about", [&closes](Ui&) { ++closes; });
    press(f.ui, Key::Escape);
    CHECK(closes == 1 && findText(f.ui, "Version"));
    f.ui.setVisible("about", false);
    CHECK(!findText(f.ui, "Version"));
}

static void testSidebarAndCollapse() {
    Fixture f;
    f.ui.add(row(
        {nullptr, nullptr},
        sidebar({"nav", nullptr}, {{"Home", "icons.info"}, {"Settings", ""}}, 0),
        collapse({"more", nullptr}, "More", false, label({}, "Hidden text"))
    ));
    int changes = 0;
    f.ui.onChange("nav", [&changes](Ui&) { ++changes; });
    clickText(f.ui, "Settings");
    CHECK(f.ui.getIndex("nav") == 1 && changes == 1);
    press(f.ui, Key::Up);
    CHECK(f.ui.getIndex("nav") == 0 && changes == 2);
    CHECK(!findText(f.ui, "Hidden text"));
    clickText(f.ui, "More");
    CHECK(f.ui.getChecked("more") && findText(f.ui, "Hidden text"));
    f.ui.change("nav", std::vector<SidebarItem>{{"Only", ""}});
    CHECK(findText(f.ui, "Only") && !findText(f.ui, "Home"));
}

struct Counter {
    int value = 0;
};

static void testStateAndTooltip() {
    Fixture f;
    f.ui.add(column({nullptr, nullptr}, button({"plus", nullptr, nullptr}, "Plus", nullptr)));
    f.ui.onClick("plus", [](Ui& ui) { ++ui.state<Counter>().value; });
    clickText(f.ui, "Plus");
    clickText(f.ui, "Plus");
    CHECK(f.ui.state<Counter>().value == 2);
    f.ui.setTooltip("plus", "Adds one");
    f.ui.setTooltip("plus", "Adds one more");
    clickText(f.ui, "Plus");
    CHECK(f.ui.state<Counter>().value == 3);
    CHECK(f.ui.getError().empty());
}

static void testWindowClose() {
    Fixture f;
    int asked = 0;
    f.ui.onClose("window", [&asked](Ui&) { ++asked; });
    cx::gui::Event e;
    e.type = EventType::Close;
    UiAccess::handle(f.ui, e);
    CHECK(asked == 1 && !UiAccess::closed(f.ui));
    f.ui.close();
    CHECK(UiAccess::closed(f.ui));
}

static void testIcons() {
    Fixture f;
    f.ui.add(column({nullptr, nullptr}, icon("icons.close"), icon("close")));
    UiAccess::paint(f.ui);
    std::string error = f.ui.getError();
    CHECK(error.find("icon: icons.close") == std::string::npos);
    CHECK(error.find("Unknown icon: close (built-in icons are named icons.close)") != std::string::npos);
}


static void testGridAndOverflow() {
    Fixture f;
    f.ui.setStyle("#cells { grid-template-columns: repeat(2, 1fr); gap: 4px; width: 400px; } #scroller { height: 60px; overflow-y: auto; }");
    std::vector<NodePtr> rows;
    f.ui.add(column(
        {nullptr, nullptr},
        grid({"cells", nullptr}, label({}, "A1"), label({}, "B1"), label({}, "A2"), label({}, "B2")),
        column({"scroller", nullptr}, label({}, "one"), label({}, "two"), label({}, "three"), label({}, "four"), label({}, "five"))
    ));
    const TextCommand* a1 = findText(f.ui, "A1");
    const TextCommand* b1 = findText(f.ui, "B1");
    const TextCommand* a2 = findText(f.ui, "A2");
    CHECK(a1 && b1 && a2);
    if (a1 && b1 && a2) {
        float a1x = a1->x, a1y = a1->y, b1x = b1->x, b1y = b1->y, a2x = a2->x, a2y = a2->y;
        CHECK(b1y == a1y && b1x > a1x + 150);
        CHECK(a2x == a1x && a2y > a1y);
    }
    const TextCommand* one = findText(f.ui, "one");
    CHECK(one);
    if (!one) return;
    float before = one->y;
    cx::gui::Event e;
    e.type = EventType::MouseWheel;
    e.x = one->x + 2;
    e.y = one->y + 4;
    e.dy = -1;
    UiAccess::handle(f.ui, e);
    one = findText(f.ui, "one");
    CHECK(one && one->y < before);
    CHECK(f.ui.getError().empty());
}

int main() {
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::printf("no font, skipped\n");
        return 77;
    }
    testButtonsAndValues();
    testInputs();
    testData();
    testTabsAndPages();
    testMenus();
    testItemList();
    testMenuOpen();
    testContextAndDialog();
    testSidebarAndCollapse();
    testStateAndTooltip();
    testWindowClose();
    testIcons();
    testGridAndOverflow();
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
