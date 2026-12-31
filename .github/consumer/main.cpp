#include <cx/gui/ui.hpp>

using namespace cx::gui;

NodePtr greeting() {
    return column(
        {nullptr, "card"},
        label({"message", nullptr}, "Press the button."),
        button({"greet", "primary", nullptr}, "Greet", nullptr)
    );
}

void greet(Ui& ui) {
    ui.change("message", "Hello, BeautyGui.");
}

void behave(Ui& ui) {
    ui.onClick("greet", greet);
}

int main() {
    App app("Hello", 360, 200);
    app.loadStyle("style.css");
    app.add(Component(greeting, behave));
    app.run();
}
