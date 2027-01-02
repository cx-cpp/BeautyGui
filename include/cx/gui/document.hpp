#pragma once
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace cx::gui {

namespace detail {
struct DocState;
}  // namespace detail

class Document {
public:
    Document();
    ~Document();
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;
    Document(Document&& other) noexcept;
    Document& operator=(Document&& other) noexcept;

    const std::string& text() const;
    void setText(std::string text);
    int lineCount() const;
    std::string_view line(int index) const;
    int version() const;
    void onChange(std::function<void()> function);

private:
    friend struct detail::DocState;
    std::shared_ptr<detail::DocState> state_;
};

}  // namespace cx::gui
