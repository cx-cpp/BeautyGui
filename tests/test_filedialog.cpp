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

int main() {
    Window window{"dialog", 300, 200};
    Renderer renderer{window};
    Ui ui{window, renderer};
    int calls = 0;
    std::string one = "x";
    std::vector<std::string> many = {"x"};
    ui.openFile({{"Images", "*.png; *.jpg"}, {"All", "*"}}, [&](Ui&, const std::string& path) {
        ++calls;
        one = path;
    });
    ui.openFiles([&](Ui&, const std::vector<std::string>& paths) {
        ++calls;
        many = paths;
    });
    ui.saveFile({{"Text", "txt"}}, "memo.txt", [&](Ui&, const std::string&) { ++calls; });
    ui.openFolder([&](Ui&, const std::string&) { ++calls; });
    CHECK(calls == 0);
    Event e;
    int exposes = 0;
    for (int i = 0; i < 50 && calls < 4; ++i)
        while (window.pollEvent(e)) {
            if (e.type == EventType::Expose) ++exposes;
            UiAccess::handle(ui, e);
        }
    CHECK(calls == 4 && one.empty() && many.empty() && exposes >= 4);
    CHECK(saveName("C:\\docs\\memo", "txt") == "C:\\docs\\memo.txt");
    CHECK(saveName("C:\\docs\\memo", "txt;md") == "C:\\docs\\memo.txt");
    CHECK(saveName("/home/a/memo", "*") == "/home/a/memo");
    CHECK(saveName("C:\\docs\\memo.txt", "txt") == "C:\\docs\\memo.txt");
    CHECK(saveName("C:\\docs\\memo.md", "txt") == "C:\\docs\\memo.md");
    CHECK(saveName("C:\\my.docs\\memo", "txt") == "C:\\my.docs\\memo.txt");
    CHECK(saveName("/home/a/.bashrc", "txt") == "/home/a/.bashrc.txt");
    CHECK(saveName("", "txt").empty());
    if (failed) {
        std::printf("%d FAILED\n", failed);
        return 1;
    }
    std::printf("ok\n");
    return 0;
}
