# BeautyGui

[English](README.md) | 한국어

BeautyGui(`cx::gui`)는 데스크톱 프로그램을 만드는 C++20 라이브러리입니다. 창의 각 부분은 `Component`로 나타냅니다. `Component`는 위젯을 반환하는 `make` 함수와, 사용자가 위젯을 조작했을 때의 동작을 등록하는 `behave` 함수로 이루어집니다. 위젯의 모양은 CSS로 정합니다.

## 주요 기능

- 레이아웃, 텍스트, 버튼, 텍스트 입력, 숫자, 목록, 표, 트리, 탭, 대화 상자, 메뉴 위젯
- ID로 위젯을 구분하고, `Ui`에 이벤트 핸들러를 등록하며, `ui.change()`로 값을 변경
- `App`으로 한 프로그램에서 여러 창 사용
- 위젯으로 구성하는 제목 표시줄, 메뉴 바, 상태 표시줄
- 선택자, 의사 클래스, 의사 요소, 변수, `@import`, `@media (prefers-color-scheme)`를 지원하는 CSS
- `watchStyle()`로 실행 중 스타일 다시 불러오기
- 내장 SVG 아이콘 44개, SVG·PNG·JPEG 파일
- 열기·저장·폴더 선택 대화 상자, `readText()`·`writeText()`로 UTF-8 텍스트 파일 읽기와 쓰기

## 요구 사항

- C++20 컴파일러
- CMake 3.21 이상
- SDL3. 설치된 SDL3가 있으면 그것을 사용하고, 없으면 Git으로 SDL3 3.4.8을 내려받아 정적으로 링크합니다.

확인한 환경:

- Linux(Ubuntu 24.04), GCC 13.3: 빌드되고 자동 테스트를 통과합니다.
- Windows, MinGW-w64 GCC 15.2(MSYS2 UCRT64): 빌드와 실행을 직접 확인했습니다.

Linux에서 SDL3를 빌드하려면 [X11 또는 Wayland 개발 패키지](https://wiki.libsdl.org/SDL3/README-linux)가 필요합니다.

## 설치 및 빌드

[stoke](https://github.com/dvdsvds/stoke)를 사용하는 경우:

```bash
stoke add cx-cpp/BeautyGui --target cx_gui
stoke build
```

CMake를 사용하는 경우:

```cmake
include(FetchContent)
FetchContent_Declare(BeautyGui
  GIT_REPOSITORY https://github.com/cx-cpp/BeautyGui
  GIT_TAG main)
FetchContent_MakeAvailable(BeautyGui)

target_link_libraries(myapp PRIVATE cx::gui)
```

`CX_GUI_FETCH_SDL`(기본값 `ON`)은 SDL3가 설치되어 있지 않을 때 SDL3를 내려받습니다. 빌드 결과는 정적 라이브러리 `cx_gui`이며, 별칭은 `cx::gui`입니다.

## 사용 예제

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

창에 라벨과 버튼이 표시됩니다. 버튼을 누르면 라벨의 글자가 바뀝니다.

## 문서

위젯, 이벤트, 스타일, 플랫폼별 차이는 [위키](https://github.com/cx-cpp/BeautyGui/wiki)에 있습니다.

## 라이선스

[MIT](LICENSE)
