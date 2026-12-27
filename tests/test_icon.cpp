#include <cstdio>
#include <cx/gui/ui.hpp>
#include <filesystem>
#include <fstream>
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

static void put32(std::string& s, unsigned v) {
    for (int i = 24; i >= 0; i -= 8) s += static_cast<char>(v >> i & 255);
}

static void savePng(const std::string& path, int w, int h, Color (*at)(int, int)) {
    std::string raw;
    for (int y = 0; y < h; ++y) {
        raw += '\0';
        for (int x = 0; x < w; ++x) {
            Color c = at(x, y);
            for (unsigned char v : {c.r, c.g, c.b, c.a}) raw += static_cast<char>(v);
        }
    }
    std::string z = "\x78\x01";
    unsigned a = 1, b = 0;
    for (std::size_t i = 0; i < raw.size(); i += 60000) {
        std::size_t n = std::min<std::size_t>(60000, raw.size() - i);
        z += static_cast<char>(i + n == raw.size());
        z += static_cast<char>(n & 255);
        z += static_cast<char>(n >> 8);
        z += static_cast<char>(~n & 255);
        z += static_cast<char>(~n >> 8 & 255);
        z += raw.substr(i, n);
    }
    for (char c : raw) {
        a = (a + static_cast<unsigned char>(c)) % 65521;
        b = (b + a) % 65521;
    }
    put32(z, b << 16 | a);
    std::string out = "\x89PNG\r\n\x1a\n";
    auto chunk = [&](const std::string& kind, const std::string& data) {
        put32(out, static_cast<unsigned>(data.size()));
        out += kind + data + std::string(4, '\0');
    };
    std::string head;
    put32(head, static_cast<unsigned>(w));
    put32(head, static_cast<unsigned>(h));
    head += std::string("\x08\x06\0\0\0", 5);
    chunk("IHDR", head);
    chunk("IDAT", z);
    chunk("IEND", "");
    std::ofstream(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary) << out;
}


static bool near(float a, float b) { return a > b - 0.01f && a < b + 0.01f; }

static void click(Ui& ui, float x, float y) {
    for (EventType type : {EventType::MouseDown, EventType::MouseUp}) {
        Event e;
        e.type = type;
        e.x = x;
        e.y = y;
        e.button = MouseButton::Left;
        UiAccess::handle(ui, e);
    }
}

static std::vector<RectCommand> images(Ui& ui) {
    UiAccess::paint(ui);
    std::vector<RectCommand> found;
    for (const RectCommand& r : UiAccess::drawList(ui).rects())
        if (r.image) found.push_back(r);
    return found;
}

static bool solid(const RectCommand& r, Color c) {
    const std::vector<unsigned char>& p = r.image->pixels;
    for (std::size_t i = 0; i + 3 < p.size(); i += 4)
        if (p[i + 3] == 255 && p[i] == c.r && p[i + 1] == c.g && p[i + 2] == c.b) return true;
    return false;
}

static int inked(const RectCommand& r) {
    int count = 0;
    for (std::size_t i = 3; i < r.image->pixels.size(); i += 4) count += r.image->pixels[i] > 0;
    return count;
}

static const TextCommand* text(Ui& ui, const std::string& s) {
    UiAccess::paint(ui);
    for (const TextCommand& t : UiAccess::drawList(ui).texts())
        if (t.text == s) return &t;
    return nullptr;
}

static void testBuiltin() {
    Window window{"icon", 900, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    std::vector<std::string> names{"file", "file-new", "folder", "folder-open", "save", "download", "upload", "copy", "cut", "paste", "undo", "redo", "edit", "trash", "plus", "minus", "close", "check", "search", "refresh", "settings", "filter", "sort", "arrow-up", "arrow-down", "arrow-left", "arrow-right", "chevron-up", "chevron-down", "chevron-left", "chevron-right", "info", "warning", "error", "success", "help", "menu", "more", "home", "user", "lock", "unlock", "eye", "eye-off"};
    std::vector<NodePtr> icons;
    for (const std::string& name : names) icons.push_back(icon("icons." + name));
    ui.add(row({"icons", nullptr}));
    ui.change("icons", std::move(icons));
    CHECK(ui.setStyle("window{padding:0} row{gap:2px}"));
    CHECK(ui.getError().empty());
    std::vector<RectCommand> shown = images(ui);
    CHECK(shown.size() == names.size());
    bool all = true;
    for (const RectCommand& r : shown) all = all && r.width == 16 && r.height == 16 && inked(r) > 20;
    CHECK(all);
    CHECK(shown.size() > 1 && near(shown[0].x, 0) && near(shown[1].x, 18));
    CHECK(shown.size() > 31 && solid(shown[0], Color{31, 35, 40, 255}) && solid(shown[31], Color{59, 108, 246, 255}) && solid(shown[32], Color{217, 119, 6, 255}));
    CHECK(solid(shown[33], Color{229, 72, 77, 255}) && solid(shown[34], Color{22, 163, 74, 255}) && solid(shown[35], Color{107, 114, 128, 255}));
}

static void testUnknown() {
    Window window{"icon", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(row({}, icon("icons.no-such-icon"), label({}, "after")));
    CHECK(ui.setStyle("window{padding:0} row{gap:0}"));
    CHECK(ui.getError().find("no-such-icon") != std::string::npos);
    CHECK(images(ui).empty());
    const TextCommand* t = text(ui, "after");
    CHECK(t && near(t->x, 16));
}

static void testStyle() {
    Window window{"icon", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(row({}, icon("icons.save"), row({nullptr, "big"}, icon("icons.save")), icon("icons.warning"), row({nullptr, "red"}, icon("icons.info")), row({"off", nullptr}, icon("icons.error"))));
    ui.setEnabled("off", false);
    CHECK(ui.setStyle("window{padding:0} row{gap:0} .big icon { icon-size: 32px; stroke-width: 4px; } icon.warning { color: #00ff00; } .red icon { color: #ff0000; }"));
    std::vector<RectCommand> shown = images(ui);
    CHECK(shown.size() == 5);
    if (shown.size() == 5) {
        CHECK(near(shown[1].width, 32) && near(shown[1].x, 16));
        CHECK(inked(shown[1]) > inked(shown[0]) * 4);
        CHECK(solid(shown[2], Color{0, 255, 0, 255}) && solid(shown[3], Color{255, 0, 0, 255}) && solid(shown[4], Color{182, 187, 196, 255}));
    }
    CHECK(ui.setStyle("window{padding:0; font-size: 20px} row{gap:0}"));
    shown = images(ui);
    CHECK(!shown.empty() && shown[0].width == 20);
}

static void testButton() {
    Window window{"icon", 600, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    int clicks = 0;
    ui.add(row({}, button({"save", nullptr, nullptr}, "Save", "icons.save"), button({"gear", nullptr, nullptr}, nullptr, "icons.settings"), button({nullptr, "danger", nullptr}, "Warn", "icons.warning"),
               button({}, "Plain", "icons.warning")));
    ui.onClick("save", [&clicks](Ui&) { ++clicks; });
    ui.onClick("gear", [&clicks](Ui&) { ++clicks; });
    CHECK(ui.setStyle("window{padding:0} row{gap:0} button{padding:4px 10px; border-width:0} .danger { color: #ffffff; background: #e5484d; }"));
    std::vector<RectCommand> shown = images(ui);
    const TextCommand* save = text(ui, "Save");
    CHECK(shown.size() == 4 && save);
    if (shown.size() == 4 && save) {
        CHECK(near(shown[0].x, 10) && near(save->x, 10 + 16 + 6));
        CHECK(shown[1].x > save->x + 20);
        CHECK(solid(shown[2], Color{255, 255, 255, 255}) && !solid(shown[2], Color{217, 119, 6, 255}));
        CHECK(solid(shown[3], Color{217, 119, 6, 255}));
        click(ui, shown[1].x + 8, shown[1].y + 8);
        click(ui, shown[0].x, shown[0].y + 8);
    }
    CHECK(clicks == 2);
}

static void testIconOnlyButton() {
    Window window{"icon", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(row({}, button({}, nullptr, "icons.settings"), label({}, "next")));
    CHECK(ui.setStyle("window{padding:0} row{gap:0} button{padding:4px 10px; border-width:0}"));
    std::vector<RectCommand> shown = images(ui);
    const TextCommand* next = text(ui, "next");
    CHECK(shown.size() == 1 && near(shown[0].x, 10) && next && near(next->x, 36));
}

static void testMenu() {
    Window window{"icon", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(menuBar({}, menu({}, "File", item({"save", nullptr}, "Save", "icons.save"), item({}, "Plain", nullptr))));
    ui.setShortcut("save", "Ctrl+S");
    CHECK(ui.setStyle("window{padding:0}"));
    const TextCommand* file = text(ui, "File");
    if (file) click(ui, file->x + 4, file->y + 6);
    const TextCommand* save = text(ui, "Save");
    float save_x = save ? save->x : -1;
    const TextCommand* plain = text(ui, "Plain");
    CHECK(save && plain && near(save_x, plain->x));
    std::vector<RectCommand> shown = images(ui);
    bool before = false;
    for (const RectCommand& r : shown) before = before || (r.width == 16 && r.x + 16 < save_x);
    CHECK(before);
}

static void testFiles() {
    std::filesystem::path folder = std::filesystem::temp_directory_path() / "cx_gui_icon_test";
    std::filesystem::create_directories(folder);
    std::string svg = (folder / "dot.svg").string();
    std::ofstream(svg) << "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 10 10\"><circle cx=\"5\" cy=\"5\" r=\"4\" fill=\"#123456\"/></svg>";
    std::string png = (folder / "logo.png").string();
    savePng(png, 32, 32, [](int, int) { return Color{20, 120, 220, 255}; });
    Window window{"icon", 400, 300};
    Renderer renderer{window};
    Ui ui{window, renderer};
    ui.setFont(font, 16);
    ui.add(row({}, icon(svg), icon(png), icon((folder / "missing.svg").string())));
    CHECK(ui.setStyle("window{padding:0; color: #ff0000} row{gap:0} icon{icon-size: 20px}"));
    CHECK(ui.getError().find("missing.svg") != std::string::npos);
    std::vector<RectCommand> shown = images(ui);
    CHECK(shown.size() == 2);
    if (shown.size() == 2) {
        CHECK(shown[0].width == 20 && solid(shown[0], Color{255, 0, 0, 255}));
        CHECK(shown[1].x >= 20 && shown[1].width <= 20 && !solid(shown[1], Color{255, 0, 0, 255}));
    }
    std::filesystem::remove_all(folder);
}

int main() {
    if (!font.load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::printf("SKIPPED: no test font\n");
        return 77;
    }
    testBuiltin();
    testUnknown();
    testStyle();
    testButton();
    testIconOnlyButton();
    testMenu();
    testFiles();
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed ? 1 : 0;
}
