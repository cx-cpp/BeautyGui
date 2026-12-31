#pragma once
#include <cstdint>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace cx::gui {

struct FileStamp {
    std::int64_t time = 0;
    std::uintmax_t size = 0;
    bool exists = false;

    bool operator==(const FileStamp&) const = default;
};

struct SystemFont {
    std::string regular;
    std::string bold;
};

std::string findFile(const std::string& folder, const std::string& path);
std::ifstream openFile(const std::string& path);
std::string fullPath(const std::string& path);
const SystemFont& systemFont();

struct FontFace {
    std::string family;
    std::string path;
    int index = 0;
};

const std::vector<FontFace>& systemFaces();
bool dragFilesOut(const std::vector<std::string>& paths);
bool findFace(const std::string& family, FontFace& out);
std::string familyOf(const std::string& path);

class Font;
std::shared_ptr<const Font> familyFont(const std::string& family);
const std::string& defaultFamily();
FileStamp stampOf(const std::string& path);

}  // namespace cx::gui
