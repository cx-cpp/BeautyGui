# BeautyGui

English | [한국어](README.ko.md)

BeautyGui (`cx::gui`) is a C++20 library for desktop applications. A program describes each part of a window as a `Component`: a `make` function that returns the widgets, and a `behave` function that registers what happens when the user acts on them. Widgets are styled with CSS.

## Features

- Widgets for layout, text, buttons, text input, numbers, lists, tables, trees, tabs, dialogs and menus
- Widgets identified by IDs, with event handlers registered on `Ui` and values changed with `ui.change()`
- Several windows in one program with `App`
- Title bar, menu bar and status bar made of widgets
- CSS with selectors, pseudo-classes, pseudo-elements, variables, `@import` and `@media (prefers-color-scheme)`
- Style reloading while the program runs with `watchStyle()`
- 44 built-in SVG icons, and SVG, PNG and JPEG files
- Open, save and folder dialogs, and UTF-8 text files with `readText()` and `writeText()`

## Requirements

- C++20 compiler
- CMake 3.21 or newer
- SDL3. An installed SDL3 is used if found. Otherwise SDL3 3.4.8 is downloaded with Git and linked statically.

Tested platforms:

- Linux (Ubuntu 24.04) with GCC 13.3: builds, and the automated tests pass.
- Windows with MinGW-w64 GCC 15.2 (MSYS2 UCRT64): builds and runs, checked manually.

On Linux, building SDL3 requires the [X11 or Wayland development packages](https://wiki.libsdl.org/SDL3/README-linux).

## Installation and build

With [stoke](https://github.com/dvdsvds/stoke):

```bash
stoke add cx-cpp/BeautyGui --target cx_gui
stoke build
```

With CMake:

```cmake
include(FetchContent)
FetchContent_Declare(BeautyGui
  GIT_REPOSITORY https://github.com/cx-cpp/BeautyGui
  GIT_TAG main)
FetchContent_MakeAvailable(BeautyGui)

target_link_libraries(myapp PRIVATE cx::gui)
```

`CX_GUI_FETCH_SDL` (default `ON`) downloads SDL3 when it is not installed. The build produces the static library `cx_gui` with the alias `cx::gui`.

## Usage

`main.cpp`:

```cpp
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
```

`style.css`:

```css
.card {
    gap: 12px;
    padding: 16px;
}

button.primary {
    background: #3b6cf6;
    color: white;
    border-radius: 6px;
}
```

The window shows a label and a button. Clicking the button changes the label text.

## Documentation

The [wiki](https://github.com/cx-cpp/BeautyGui/wiki) describes the widgets, events, styling and platform notes.

## License

[MIT](LICENSE)
