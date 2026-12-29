#include "cx/gui/font.hpp"

#include <cmath>
#include <iterator>
#include <map>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include "file.hpp"
#include "utf8.hpp"

namespace cx::gui {

namespace {

constexpr int kMaxSize = 1024;
unsigned g_next_id = 0;

bool validSize(int size) { return size > 0 && size <= kMaxSize; }

}  // namespace

struct Font::Impl {
    std::vector<unsigned char> data;
    stbtt_fontinfo info{};
    std::string error;
    bool loaded = false;
    unsigned id = 0;

    float scale(int size) const { return stbtt_ScaleForPixelHeight(&info, static_cast<float>(size)); }
};

Font::Font() : impl_(std::make_unique<Impl>()) { impl_->id = ++g_next_id; }

Font::~Font() = default;

struct detail::FontAccess {
    static bool load(Font& font, const std::string& path, int index);
};

bool Font::load(const std::string& path) { return detail::FontAccess::load(*this, path, 0); }

bool detail::FontAccess::load(Font& font, const std::string& path, int index) {
    std::unique_ptr<Font::Impl>& impl_ = font.impl_;
    impl_->loaded = false;
    impl_->error.clear();
    impl_->id = ++g_next_id;

    std::ifstream file = openFile(findFile("", path));
    if (!file) {
        impl_->error = "cannot open the font file: " + path;
        return false;
    }
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (data.empty()) {
        impl_->error = "the font file is empty: " + path;
        return false;
    }
    int offset = stbtt_GetFontOffsetForIndex(data.data(), index);
    if (offset < 0) {
        impl_->error = "not a font file: " + path;
        return false;
    }
    impl_->data = std::move(data);
    if (!stbtt_InitFont(&impl_->info, impl_->data.data(), offset)) {
        impl_->data.clear();
        impl_->error = "cannot read the font: " + path;
        return false;
    }
    impl_->loaded = true;
    return true;
}

std::vector<std::string> systemFonts() {
    std::vector<std::string> names;
    for (const FontFace& face : systemFaces()) names.push_back(face.family);
    return names;
}

std::shared_ptr<const Font> familyFont(const std::string& family) {
    static std::map<std::string, std::shared_ptr<const Font>> loaded;
    if (auto it = loaded.find(family); it != loaded.end()) return it->second;
    if (!family.empty() && family == defaultFamily()) {
        auto font = std::make_shared<Font>();
        if (detail::FontAccess::load(*font, systemFont().regular, 0)) {
            loaded[family] = font;
            return font;
        }
    }
    for (const FontFace& face : systemFaces()) {
        if (face.family != family) continue;
        auto font = std::make_shared<Font>();
        if (!detail::FontAccess::load(*font, face.path, face.index)) return nullptr;
        loaded[family] = font;
        return font;
    }
    return nullptr;
}

const std::string& defaultFamily() {
    static const std::string family = systemFont().regular.empty() ? std::string() : familyOf(systemFont().regular);
    return family;
}

bool Font::loadDefault(bool bold) {
    const SystemFont& system = systemFont();
    const std::string& path = bold ? system.bold : system.regular;
    if (!path.empty()) return load(path);
    impl_->loaded = false;
    impl_->error = bold ? "no bold system font was found" : "no system font was found";
    return false;
}

bool Font::ok() const { return impl_->loaded; }

const std::string& Font::error() const { return impl_->error; }

float Font::measure(const std::string& text, int size) const {
    if (!impl_->loaded || !validSize(size)) return 0;
    float scale = impl_->scale(size);
    float width = 0;
    for (std::size_t i = 0; i < text.size();) {
        int advance = 0;
        int bearing = 0;
        stbtt_GetCodepointHMetrics(&impl_->info, static_cast<int>(nextCodepoint(text, i)), &advance, &bearing);
        width += static_cast<float>(advance) * scale;
    }
    return width;
}

float Font::lineHeight(int size) const { return impl_->loaded && validSize(size) ? static_cast<float>(size) : 0; }

float Font::ascent(int size) const {
    if (!impl_->loaded || !validSize(size)) return 0;
    int ascent = 0;
    int descent = 0;
    int gap = 0;
    stbtt_GetFontVMetrics(&impl_->info, &ascent, &descent, &gap);
    return std::round(static_cast<float>(ascent) * impl_->scale(size));
}

unsigned Font::id() const { return impl_->id; }

bool Font::glyph(std::uint32_t codepoint, int size, Glyph& out) const {
    if (!impl_->loaded || !validSize(size)) return false;
    float scale = impl_->scale(size);
    int advance = 0;
    int bearing = 0;
    stbtt_GetCodepointHMetrics(&impl_->info, static_cast<int>(codepoint), &advance, &bearing);

    out = Glyph{};
    out.advance = static_cast<float>(advance) * scale;
    int w = 0;
    int h = 0;
    int xoff = 0;
    int yoff = 0;
    unsigned char* bitmap = stbtt_GetCodepointBitmap(&impl_->info, 0, scale, static_cast<int>(codepoint), &w, &h, &xoff, &yoff);
    if (bitmap) {
        if (w > 0 && h > 0) {
            out.width = w;
            out.height = h;
            out.xoff = xoff;
            out.yoff = yoff;
            out.alpha.assign(bitmap, bitmap + static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
        }
        stbtt_FreeBitmap(bitmap, nullptr);
    }
    return true;
}

}  // namespace cx::gui
