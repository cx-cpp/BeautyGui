#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
#include <cx/gui/ui.hpp>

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

static std::string font_path;

struct Fixture {
    Window window{"document", 640, 480};
    Renderer renderer{window};
    Font font;
    Ui ui{window, renderer};

    Fixture() {
        CHECK(font.load(font_path));
        ui.setFont(font, 16);
    }
    void show(NodePtr node) {
        ui.add(std::move(node));
        UiAccess::paint(ui);
    }
    void mouse(EventType type, float x, float y) {
        Event e;
        e.type = type;
        e.x = x;
        e.y = y;
        e.clicks = 1;
        e.button = MouseButton::Left;
        UiAccess::handle(ui, e);
    }
    void click(float x, float y) {
        mouse(EventType::MouseDown, x, y);
        mouse(EventType::MouseUp, x, y);
        UiAccess::paint(ui);
    }
    void key(Key k, bool ctrl = false, bool shift = false) {
        Event e;
        e.type = EventType::KeyDown;
        e.key = k;
        e.ctrl = ctrl;
        e.shift = shift;
        UiAccess::handle(ui, e);
        UiAccess::paint(ui);
    }
    void type(const std::string& text) {
        Event e;
        e.type = EventType::Text;
        e.text = text;
        UiAccess::handle(ui, e);
        UiAccess::paint(ui);
    }
};

static void testDocumentAlone() {
    Document doc;
    CHECK(doc.text().empty());
    CHECK(doc.lineCount() == 1);
    CHECK(doc.line(0).empty());
    CHECK(doc.version() == 0);
    int calls = 0;
    doc.onChange([&] { ++calls; });
    doc.setText("int a;\r\nint b;\n\nend");
    CHECK(doc.text() == "int a;\nint b;\n\nend");
    CHECK(doc.version() == 1);
    CHECK(calls == 1);
    CHECK(doc.lineCount() == 4);
    CHECK(doc.line(0) == "int a;");
    CHECK(doc.line(1) == "int b;");
    CHECK(doc.line(2).empty());
    CHECK(doc.line(3) == "end");
    CHECK(doc.line(4).empty());
    CHECK(doc.line(-1).empty());
    doc.setText("int a;\nint b;\n\nend");
    CHECK(doc.version() == 1);
    CHECK(calls == 1);
    doc.setText("x\n");
    CHECK(doc.lineCount() == 2);
    CHECK(doc.line(1).empty());
    int second = 0;
    doc.onChange([&] { ++second; });
    doc.setText("y");
    CHECK(calls == 2);
    CHECK(second == 1);
}

static void testMove() {
    std::vector<Document> docs;
    docs.emplace_back();
    docs.back().setText("first");
    docs.emplace_back();
    docs.back().setText("second");
    docs.emplace_back();
    CHECK(docs[0].text() == "first");
    CHECK(docs[1].text() == "second");
    Document moved = std::move(docs[0]);
    CHECK(moved.text() == "first");
    CHECK(docs[0].text().empty());
    docs[0].setText("again");
    CHECK(docs[0].text() == "again");
    CHECK(moved.text() == "first");
}

static void testEditorTyping() {
    Fixture f;
    Document doc;
    doc.setText("ab");
    int doc_calls = 0;
    int ui_calls = 0;
    doc.onChange([&] { ++doc_calls; });
    f.show(column({}, editor({"code", nullptr}, doc)));
    f.ui.onChange("code", [&](Ui&) { ++ui_calls; });
    f.ui.setFocus("code");
    UiAccess::paint(f.ui);
    f.key(Key::End, true);
    f.type("c");
    CHECK(doc.text() == "abc");
    CHECK(doc.version() == 2);
    CHECK(doc_calls == 1);
    CHECK(ui_calls == 1);
    f.key(Key::Enter);
    f.type("d");
    CHECK(doc.text() == "abc\nd");
    CHECK(doc.lineCount() == 2);
    CHECK(doc.line(1) == "d");
    CHECK(doc.version() == 4);
    f.key(Key::Z, true);
    CHECK(doc.text() != "abc\nd");
    int before = doc.version();
    doc.setText("new text");
    CHECK(doc.version() == before + 1);
    UiAccess::paint(f.ui);
    f.type("!");
    CHECK(doc.text().back() == '!');
    f.key(Key::Z, true);
    CHECK(doc.text() == "new text");
    f.key(Key::Z, true);
    CHECK(doc.text() != "new text");
    f.key(Key::Y, true);
    CHECK(doc.text() == "new text");
}

static void testTwoEditors() {
    Fixture f;
    Document doc;
    doc.setText("hello\nworld");
    f.show(row({}, editor({"left", nullptr}, doc), editor({"right", nullptr}, doc)));
    f.ui.setFocus("right");
    UiAccess::paint(f.ui);
    f.key(Key::End, true);
    f.ui.setFocus("left");
    UiAccess::paint(f.ui);
    f.key(Key::Home, true);
    f.type("// ");
    CHECK(doc.text() == "// hello\nworld");
    f.ui.setFocus("right");
    UiAccess::paint(f.ui);
    f.type("!");
    CHECK(doc.text() == "// hello\nworld!");
    f.key(Key::Z, true);
    CHECK(doc.text() == "// hello\nworld");
    f.key(Key::Z, true);
    CHECK(doc.text() == "hello\nworld");
    f.ui.setFocus("left");
    UiAccess::paint(f.ui);
    f.key(Key::Y, true);
    CHECK(doc.text() == "// hello\nworld");
    doc.setText("a\nb");
    UiAccess::paint(f.ui);
    f.type("x");
    f.ui.setFocus("right");
    UiAccess::paint(f.ui);
    f.type("y");
    CHECK(doc.text().size() == 5);
    CHECK(doc.text().find('x') != std::string::npos);
    CHECK(doc.text().find('y') != std::string::npos);
    f.key(Key::Z, true);
    f.key(Key::Z, true);
    CHECK(doc.text() == "a\nb");
}

static void testCursorShift() {
    Fixture f;
    Document doc;
    doc.setText("one\ntwo");
    f.show(row({}, editor({"left", nullptr}, doc), editor({"right", nullptr}, doc)));
    f.ui.setFocus("right");
    UiAccess::paint(f.ui);
    f.key(Key::End, true);
    f.ui.setFocus("left");
    UiAccess::paint(f.ui);
    f.key(Key::Home, true);
    f.type("zero\n");
    f.ui.setFocus("right");
    UiAccess::paint(f.ui);
    f.type("!");
    CHECK(doc.text() == "zero\none\ntwo!");
    f.ui.setFocus("left");
    UiAccess::paint(f.ui);
    f.key(Key::Home, true);
    f.type("가");
    f.ui.setFocus("right");
    UiAccess::paint(f.ui);
    f.type("?");
    CHECK(doc.text() == "가zero\none\ntwo!?");
}

static void testDocumentOutlivesNothing() {
    Fixture f;
    auto doc = std::make_unique<Document>();
    doc->setText("kept");
    f.show(column({}, editor({"code", nullptr}, *doc)));
    doc.reset();
    f.ui.setFocus("code");
    UiAccess::paint(f.ui);
    f.type("x");
    UiAccess::paint(f.ui);
}

static void testStyle() {
    Fixture f;
    Document doc;
    CHECK(f.ui.setStyle("editor { background: #101010; } editor::caret { width: 3px; }"));
    f.show(column({}, editor({"code", "main"}, doc)));
    CHECK(f.ui.getError().empty());
}

int main() {
    const char* custom = std::getenv("CX_GUI_TEST_FONT");
    font_path = custom ? custom : "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
    Font probe;
    if (!probe.load(font_path)) return 77;
    testDocumentAlone();
    testMove();
    testEditorTyping();
    testTwoEditors();
    testCursorShift();
    testDocumentOutlivesNothing();
    testStyle();
    if (failed) std::printf("%d checks failed\n", failed);
    return failed ? 1 : 0;
}
