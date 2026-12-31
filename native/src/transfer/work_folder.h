// Domain: site-bootstrap
#pragma once
#include <filesystem>

namespace bibliotheca::transfer {

// 台帳の写しを置く、持ち主だけが読める一時フォルダ。破棄で中身ごと消す
class WorkFolder {
public:
    WorkFolder(); // 作れなければ std::filesystem::filesystem_error
    ~WorkFolder();
    WorkFolder(const WorkFolder&) = delete;
    WorkFolder& operator=(const WorkFolder&) = delete;
    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

} // namespace bibliotheca::transfer
