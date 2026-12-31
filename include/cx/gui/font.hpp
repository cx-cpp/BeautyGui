#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace cx::gui {

namespace detail {
struct FontAccess;
}  // namespace detail

class Font {
public:
    Font();
    ~Font();
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

    bool load(const std::string& path);
    bool loadDefault(bool bold = false);
    bool ok() const;
    const std::string& error() const;

    float measure(const std::string& text, int size) const;
    float lineHeight(int size) const;

private:
    friend class Renderer;
    friend struct detail::FontAccess;

    struct Glyph {
        int width = 0;
        int height = 0;
        int xoff = 0;
        int yoff = 0;
        float advance = 0;
        std::vector<std::uint8_t> alpha;
    };

    struct Impl;

    bool glyph(std::uint32_t codepoint, int size, Glyph& out) const;
    const Impl* faceFor(std::uint32_t codepoint) const;
    float ascent(int size) const;
    unsigned id() const;

    std::unique_ptr<Impl> impl_;
};

std::vector<std::string> systemFonts();

}  // namespace cx::gui
