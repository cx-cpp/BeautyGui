#include "file.hpp"

#include <SDL3/SDL_filesystem.h>

#include "cx/gui/text_file.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iterator>
#include <utility>
#include <vector>

namespace cx::gui {

namespace {

namespace fs = std::filesystem;

fs::path toPath(const std::string& text) {
    try {
        return fs::path(std::u8string(text.begin(), text.end()));
    } catch (const std::exception&) {
        return fs::path(text);
    }
}

std::string toText(const fs::path& path) {
    std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

bool isFile(const fs::path& path) {
    std::error_code ignored;
    return fs::is_regular_file(path, ignored);
}

}  // namespace

std::string findFile(const std::string& folder, const std::string& path) {
    try {
        fs::path wanted = toPath(path);
        if (wanted.empty() || wanted.is_absolute()) return path;
        if (!folder.empty() && isFile(toPath(folder) / wanted)) return toText(toPath(folder) / wanted);
        if (isFile(wanted)) return path;
        const char* program = SDL_GetBasePath();
        if (program && isFile(toPath(program) / wanted)) return toText(toPath(program) / wanted);
    } catch (const std::exception&) {
    }
    return path;
}

std::string fullPath(const std::string& path) {
    try {
        std::error_code failed;
        fs::path full = fs::weakly_canonical(toPath(path), failed);
        if (!failed) return toText(full);
    } catch (const std::exception&) {
    }
    return path;
}

namespace {

std::string unifyLines(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '\r') {
            out += text[i];
            continue;
        }
        out += '\n';
        if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
    }
    return out;
}

bool replaceFile(const fs::path& temp, const fs::path& target) {
#ifdef _WIN32
    std::error_code ignored;
    if (fs::exists(target, ignored) && ReplaceFileW(target.c_str(), temp.c_str(), nullptr, REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr)) return true;
    return MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::error_code failed;
    fs::rename(temp, target, failed);
    return !failed;
#endif
}

}  // namespace

bool readText(const std::string& path, std::string& out) {
    try {
        std::ifstream file(toPath(path), std::ios::binary);
        if (!file) return false;
        std::string data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (file.bad()) return false;
        if (data.size() >= 3 && data.compare(0, 3, "\xEF\xBB\xBF") == 0) data.erase(0, 3);
        out = unifyLines(data);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool writeText(const std::string& path, const std::string& text, LineEnd end) {
    try {
        fs::path target = toPath(path);
        if (target.empty() || !target.has_filename()) return false;
        static std::atomic<unsigned> counter{0};
        fs::path temp = target;
        temp += ".cxtmp" + std::to_string(counter++);
        std::string lines = unifyLines(text);
        std::string data;
        if (end == LineEnd::CRLF) {
            data.reserve(lines.size() + lines.size() / 16);
            for (char c : lines) {
                if (c == '\n') data += '\r';
                data += c;
            }
        } else {
            data = std::move(lines);
        }
        {
            std::ofstream file(temp, std::ios::binary | std::ios::trunc);
            if (!file) return false;
            file.write(data.data(), static_cast<std::streamsize>(data.size()));
            file.close();
            if (!file) {
                std::error_code ignored;
                fs::remove(temp, ignored);
                return false;
            }
        }
        if (replaceFile(temp, target)) return true;
        std::error_code ignored;
        fs::remove(temp, ignored);
        return false;
    } catch (const std::exception&) {
        return false;
    }
}

bool writeText(const std::string& path, const std::string& text) {
#ifdef _WIN32
    return writeText(path, text, LineEnd::CRLF);
#else
    return writeText(path, text, LineEnd::LF);
#endif
}

std::ifstream openFile(const std::string& path) {
    try {
        return std::ifstream(toPath(path), std::ios::binary);
    } catch (const std::exception&) {
        return std::ifstream(path, std::ios::binary);
    }
}

static SystemFont findSystemFont() {
    std::vector<fs::path> folders;
    std::vector<std::pair<const char*, const char*>> names;
    auto variable = [](const char* name) {
        const char* value = std::getenv(name);
        return std::string(value ? value : "");
    };
#if defined(_WIN32)
    std::string windows = variable("WINDIR");
    folders.push_back(toPath(windows.empty() ? "C:/Windows" : windows) / "Fonts");
    names = {{"malgun.ttf", "malgunbd.ttf"}, {"segoeui.ttf", "segoeuib.ttf"}, {"arial.ttf", "arialbd.ttf"}};
#elif defined(__APPLE__)
    folders = {"/System/Library/Fonts", "/Library/Fonts"};
    names = {{"AppleSDGothicNeo.ttc", ""}, {"AppleGothic.ttf", ""}, {"Arial Unicode.ttf", ""}, {"Helvetica.ttc", ""}, {"Arial.ttf", "Arial Bold.ttf"}};
#else
    std::string home = variable("HOME");
    if (!home.empty()) folders.push_back(toPath(home) / ".local/share/fonts");
    folders.push_back("/usr/local/share/fonts");
    folders.push_back("/usr/share/fonts");
    names = {{"NotoSansKR-Regular.ttf", "NotoSansKR-Bold.ttf"},
             {"NotoSansKR-Regular.otf", "NotoSansKR-Bold.otf"},
             {"NotoSansCJKkr-Regular.otf", "NotoSansCJKkr-Bold.otf"},
             {"NotoSansCJK-Regular.ttc", "NotoSansCJK-Bold.ttc"},
             {"NanumGothic.ttf", "NanumGothicBold.ttf"},
             {"NotoSans-Regular.ttf", "NotoSans-Bold.ttf"},
             {"DejaVuSans.ttf", "DejaVuSans-Bold.ttf"},
             {"LiberationSans-Regular.ttf", "LiberationSans-Bold.ttf"}};
#endif
    std::size_t best = names.size();
    fs::path found;
    try {
        for (const fs::path& folder : folders) {
            std::error_code failed;
            fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, failed);
            for (; !failed && it != fs::recursive_directory_iterator(); it.increment(failed))
                for (std::size_t i = 0; i < best; ++i)
                    if (it->path().filename() == names[i].first && isFile(it->path())) {
                        best = i;
                        found = it->path();
                    }
        }
        if (found.empty()) return {};
        SystemFont result{toText(found), ""};
        fs::path bold = found.parent_path() / names[best].second;
        if (*names[best].second && isFile(bold)) result.bold = toText(bold);
        return result;
    } catch (const std::exception&) {
        return {};
    }
}

const SystemFont& systemFont() {
    static const SystemFont found = findSystemFont();
    return found;
}

namespace {

struct Reader {
    std::ifstream file;

    bool read(std::uint64_t at, std::size_t size, std::vector<unsigned char>& out) {
        out.assign(size, 0);
        file.clear();
        file.seekg(static_cast<std::streamoff>(at));
        file.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size));
        return static_cast<std::size_t>(file.gcount()) == size;
    }
};

std::uint32_t big(const std::vector<unsigned char>& b, std::size_t at, int bytes) {
    std::uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value = (value << 8) | b[at + static_cast<std::size_t>(i)];
    return value;
}

void appendUtf8(std::string& out, std::uint32_t c) {
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += static_cast<char>(0xE0 | (c >> 12));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (c >> 18));
        out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
}

std::string decodeName(const std::vector<unsigned char>& b, std::size_t at, std::size_t length, bool wide) {
    std::string out;
    if (!wide) {
        for (std::size_t i = 0; i < length; ++i)
            if (b[at + i] < 0x80) out += static_cast<char>(b[at + i]);
        return out;
    }
    for (std::size_t i = 0; i + 1 < length; i += 2) {
        std::uint32_t c = big(b, at + i, 2);
        if (c >= 0xD800 && c < 0xDC00 && i + 3 < length) {
            std::uint32_t low = big(b, at + i + 2, 2);
            if (low >= 0xDC00 && low < 0xE000) {
                c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                i += 2;
            }
        }
        appendUtf8(out, c);
    }
    return out;
}

bool readNames(Reader& reader, std::uint64_t at, std::string& family, std::string& style) {
    std::vector<unsigned char> head;
    if (!reader.read(at, 12, head)) return false;
    std::uint32_t tables = big(head, 4, 2);
    std::vector<unsigned char> records;
    if (tables == 0 || tables > 512 || !reader.read(at + 12, tables * 16, records)) return false;
    for (std::uint32_t t = 0; t < tables; ++t) {
        std::size_t r = t * 16;
        if (big(records, r, 4) != 0x6E616D65) continue;
        std::uint32_t offset = big(records, r + 8, 4);
        std::uint32_t length = big(records, r + 12, 4);
        std::vector<unsigned char> name;
        if (length < 6 || length > (1u << 20) || !reader.read(offset, length, name)) return false;
        std::uint32_t count = big(name, 2, 2);
        std::uint32_t strings = big(name, 4, 2);
        int family_score = 0;
        int style_score = 0;
        for (std::uint32_t i = 0; i < count && 6 + i * 12 + 12 <= length; ++i) {
            std::size_t n = 6 + i * 12;
            std::uint32_t platform = big(name, n, 2);
            std::uint32_t encoding = big(name, n + 2, 2);
            std::uint32_t language = big(name, n + 4, 2);
            std::uint32_t id = big(name, n + 6, 2);
            std::uint32_t size = big(name, n + 8, 2);
            std::uint32_t from = strings + big(name, n + 10, 2);
            if ((id != 1 && id != 2) || from + size > length) continue;
            int score = platform == 3 && (encoding == 1 || encoding == 10) ? (language == 0x409 ? 3 : 2) : platform == 1 && encoding == 0 && language == 0 ? 1 : 0;
            int& best = id == 1 ? family_score : style_score;
            if (score <= best) continue;
            std::string text = decodeName(name, from, size, platform == 3);
            if (text.empty()) continue;
            best = score;
            (id == 1 ? family : style) = text;
        }
        return !family.empty();
    }
    return false;
}

bool isRegularStyle(const std::string& style) { return style == "Regular" || style == "Normal" || style == "Book" || style == "Roman" || style.empty(); }

void scanFile(const fs::path& path, std::vector<FontFace>& faces, std::vector<bool>& regular) {
    Reader reader{openFile(toText(path))};
    if (!reader.file) return;
    std::vector<unsigned char> head;
    if (!reader.read(0, 12, head)) return;
    std::vector<std::uint64_t> offsets{0};
    if (big(head, 0, 4) == 0x74746366) {
        std::uint32_t count = std::min<std::uint32_t>(big(head, 8, 4), 64);
        std::vector<unsigned char> list;
        if (!reader.read(12, count * 4, list)) return;
        offsets.clear();
        for (std::uint32_t i = 0; i < count; ++i) offsets.push_back(big(list, i * 4, 4));
    }
    for (std::size_t i = 0; i < offsets.size(); ++i) {
        std::string family;
        std::string style;
        if (!readNames(reader, offsets[i], family, style)) continue;
        bool plain = isRegularStyle(style);
        auto same = std::find_if(faces.begin(), faces.end(), [&](const FontFace& face) { return face.family == family; });
        if (same == faces.end()) {
            faces.push_back(FontFace{family, toText(path), static_cast<int>(i)});
            regular.push_back(plain);
        } else if (plain && !regular[static_cast<std::size_t>(same - faces.begin())]) {
            *same = FontFace{family, toText(path), static_cast<int>(i)};
            regular[static_cast<std::size_t>(same - faces.begin())] = true;
        }
    }
}

std::vector<fs::path> fontFolders() {
    auto variable = [](const char* name) {
        const char* value = std::getenv(name);
        return std::string(value ? value : "");
    };
    std::vector<fs::path> folders;
#if defined(_WIN32)
    std::string windows = variable("WINDIR");
    folders.push_back(toPath(windows.empty() ? "C:/Windows" : windows) / "Fonts");
    std::string local = variable("LOCALAPPDATA");
    if (!local.empty()) folders.push_back(toPath(local) / "Microsoft/Windows/Fonts");
#elif defined(__APPLE__)
    folders = {"/System/Library/Fonts", "/Library/Fonts"};
    std::string home = variable("HOME");
    if (!home.empty()) folders.push_back(toPath(home) / "Library/Fonts");
#else
    std::string home = variable("HOME");
    if (!home.empty()) {
        folders.push_back(toPath(home) / ".local/share/fonts");
        folders.push_back(toPath(home) / ".fonts");
    }
    folders.push_back("/usr/local/share/fonts");
    folders.push_back("/usr/share/fonts");
#endif
    return folders;
}

bool isFontFile(const fs::path& path) {
    std::string ext = toText(path.extension());
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext == ".ttf" || ext == ".otf" || ext == ".ttc";
}

std::vector<FontFace> findFaces() {
    std::vector<fs::path> files;
    try {
        for (const fs::path& folder : fontFolders()) {
            std::error_code failed;
            fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, failed);
            for (; !failed && it != fs::recursive_directory_iterator(); it.increment(failed))
                if (isFontFile(it->path()) && isFile(it->path())) files.push_back(it->path());
        }
    } catch (const std::exception&) {
    }
    std::sort(files.begin(), files.end());
    std::vector<FontFace> faces;
    std::vector<bool> regular;
    for (const fs::path& file : files) scanFile(file, faces, regular);
    auto lower = [](std::string text) {
        for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return text;
    };
    std::sort(faces.begin(), faces.end(), [&](const FontFace& a, const FontFace& b) { return lower(a.family) < lower(b.family); });
    return faces;
}

#ifdef _WIN32
bool faceIn(const fs::path& path, const std::string& family, FontFace& out) {
    std::vector<FontFace> faces;
    std::vector<bool> regular;
    scanFile(path, faces, regular);
    for (std::size_t i = 0; i < faces.size(); ++i)
        if (faces[i].family == family) {
            if (regular[i]) {
                out = faces[i];
                return true;
            }
            if (out.path.empty()) out = faces[i];
        }
    return false;
}

void registryFonts(HKEY root, const fs::path& folder, const std::string& family, std::vector<fs::path>& exact, std::vector<fs::path>& loose) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Fonts", 0, KEY_READ, &key) != ERROR_SUCCESS) return;
    std::wstring name(16384, L'\0');
    std::wstring data(32768, L'\0');
    for (DWORD i = 0;; ++i) {
        DWORD name_size = static_cast<DWORD>(name.size());
        DWORD data_size = static_cast<DWORD>(data.size() * sizeof(wchar_t));
        DWORD type = 0;
        LONG result = RegEnumValueW(key, i, name.data(), &name_size, nullptr, &type, reinterpret_cast<BYTE*>(data.data()), &data_size);
        if (result == ERROR_NO_MORE_ITEMS) break;
        if (result != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) continue;
        std::string label = toText(fs::path(std::wstring(name.data(), name_size)));
        if (std::size_t tag = label.rfind(" ("); tag != std::string::npos && label.back() == ')') label.erase(tag);
        std::wstring value(data.data(), data_size / sizeof(wchar_t));
        while (!value.empty() && value.back() == L'\0') value.pop_back();
        if (value.empty()) continue;
        fs::path file(value);
        if (!file.is_absolute()) file = folder / file;
        bool same = false;
        bool close = false;
        for (std::size_t from = 0; from <= label.size();) {
            std::size_t to = label.find(" & ", from);
            std::string part = label.substr(from, to == std::string::npos ? std::string::npos : to - from);
            same = same || part == family;
            close = close || part.rfind(family + " ", 0) == 0;
            if (to == std::string::npos) break;
            from = to + 3;
        }
        if (same)
            exact.push_back(file);
        else if (close)
            loose.push_back(file);
    }
    RegCloseKey(key);
}

bool registryFace(const std::string& family, FontFace& out) {
    const char* windows = std::getenv("WINDIR");
    fs::path folder = toPath(windows && *windows ? windows : "C:/Windows") / "Fonts";
    std::vector<fs::path> exact;
    std::vector<fs::path> loose;
    registryFonts(HKEY_LOCAL_MACHINE, folder, family, exact, loose);
    registryFonts(HKEY_CURRENT_USER, folder, family, exact, loose);
    FontFace found;
    for (const fs::path& file : exact)
        if (faceIn(file, family, found)) {
            out = found;
            return true;
        }
    for (const fs::path& file : loose)
        if (faceIn(file, family, found)) {
            out = found;
            return true;
        }
    if (found.path.empty()) return false;
    out = found;
    return true;
}
#endif

}  // namespace

bool findFace(const std::string& family, FontFace& out) {
#ifdef _WIN32
    if (registryFace(family, out)) return true;
#endif
    for (const FontFace& face : systemFaces())
        if (face.family == family) {
            out = face;
            return true;
        }
    return false;
}

const std::vector<FontFace>& systemFaces() {
    static const std::vector<FontFace> faces = findFaces();
    return faces;
}

std::string familyOf(const std::string& path) {
    Reader reader{openFile(path)};
    std::vector<unsigned char> head;
    if (!reader.file || !reader.read(0, 16, head)) return "";
    std::uint64_t at = big(head, 0, 4) == 0x74746366 ? big(head, 12, 4) : 0;
    std::string family;
    std::string style;
    if (!readNames(reader, at, family, style)) return "";
    return family;
}

FileStamp stampOf(const std::string& path) {
    FileStamp stamp;
    try {
        fs::path file = toPath(path);
        std::error_code failed;
        auto time = fs::last_write_time(file, failed);
        if (failed) return FileStamp{};
        stamp.size = fs::file_size(file, failed);
        if (failed) return FileStamp{};
        stamp.time = static_cast<std::int64_t>(time.time_since_epoch().count());
        stamp.exists = true;
    } catch (const std::exception&) {
        return FileStamp{};
    }
    return stamp;
}

}  // namespace cx::gui
