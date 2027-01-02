cmake_minimum_required(VERSION 3.18...3.21)
project(cx_gui LANGUAGES CXX)

if(NOT DEFINED PROJECT_IS_TOP_LEVEL)
  string(COMPARE EQUAL "${CMAKE_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}" PROJECT_IS_TOP_LEVEL)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CX_GUI_FETCH_SDL "Download SDL3 when it is not installed" ON)
if(NOT TARGET SDL3::SDL3)
  find_package(SDL3 CONFIG QUIET)
endif()
if(NOT TARGET SDL3::SDL3)
  if(NOT CX_GUI_FETCH_SDL)
    message(FATAL_ERROR "SDL3 was not found. Install it or turn on CX_GUI_FETCH_SDL.")
  endif()
  message(STATUS "cx::gui: SDL3 was not found, downloading it")
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL GIT_TAG release-3.4.8 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(SDL3)
endif()

file(GLOB CX_GUI_ICON_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/*.svg)
list(SORT CX_GUI_ICON_FILES)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CX_GUI_ICON_FILES})
set(CX_GUI_ICON_TABLE "")
foreach(icon_file ${CX_GUI_ICON_FILES})
  get_filename_component(icon_name ${icon_file} NAME_WE)
  file(READ ${icon_file} icon_svg)
  string(STRIP "${icon_svg}" icon_svg)
  string(APPEND CX_GUI_ICON_TABLE "    {\"${icon_name}\", R\"svg(${icon_svg})svg\"},\n")
endforeach()
list(LENGTH CX_GUI_ICON_FILES CX_GUI_ICON_COUNT)
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/cx_gui_icons.cpp @ONLY CONTENT "#include <cstddef>

namespace cx::gui {

struct BuiltinIcon {
    const char* name;
    const char* svg;
};

extern const BuiltinIcon kBuiltinIcons[] = {
@CX_GUI_ICON_TABLE@};

extern const std::size_t kBuiltinIconCount = @CX_GUI_ICON_COUNT@;

}
")

add_library(cx_gui src/app.cpp src/window.cpp src/renderer.cpp src/draw.cpp src/font.cpp src/ui.cpp src/input.cpp src/box.cpp src/css.cpp src/color.cpp src/motion.cpp src/image.cpp src/file.cpp src/text.cpp src/part.cpp src/icon.cpp src/dragout.cpp ${CMAKE_CURRENT_BINARY_DIR}/cx_gui_icons.cpp)
add_library(cx::gui ALIAS cx_gui)
target_include_directories(cx_gui PUBLIC include)
target_include_directories(cx_gui SYSTEM PRIVATE third_party)
target_link_libraries(cx_gui PRIVATE SDL3::SDL3)
if(WIN32)
  target_link_libraries(cx_gui PRIVATE dwmapi ole32 shell32 uuid)
endif()
if(MSVC)
  target_compile_options(cx_gui PUBLIC /utf-8)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  target_compile_options(cx_gui PRIVATE -Wall -Wextra)
endif()
target_compile_features(cx_gui PUBLIC cxx_std_20)

option(CX_GUI_BUILD_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})
if(CX_GUI_BUILD_TESTS)
  enable_testing()
  set(CX_GUI_TESTS api draw event window renderer filedialog file image text css look effects slider spin toggle tree table statusbar collapse radio list dropdown dialog toast layout textarea document contextmenu splitter focus title tooltip titletabs icon wrap input parts ui app convenience menu widgets)
  foreach(name ${CX_GUI_TESTS})
    add_executable(cx_gui_test_${name} tests/test_${name}.cpp)
    target_link_libraries(cx_gui_test_${name} PRIVATE cx::gui SDL3::SDL3)
    target_compile_definitions(cx_gui_test_${name} PRIVATE CX_GUI_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME ${name} COMMAND cx_gui_test_${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_FILE_DIALOG_DRIVER=none" SKIP_RETURN_CODE 77)
  endforeach()
endif()
