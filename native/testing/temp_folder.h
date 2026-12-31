// Domain: native-foundation
#pragma once
#include <filesystem>

namespace bibliotheca::testing {

// 重ならない名前の一時フォルダ。破棄で中身ごと消す
class TempFolder {
public:
    TempFolder();
    ~TempFolder();
    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;
    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

} // namespace bibliotheca::testing
