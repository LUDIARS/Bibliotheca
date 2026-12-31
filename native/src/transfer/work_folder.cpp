// Domain: site-bootstrap
#include "transfer/work_folder.h"

#include <portus/crypto.hpp>

#include <string>
#include <system_error>

namespace bibliotheca::transfer {

WorkFolder::WorkFolder() {
    constexpr std::size_t kRandomBytes = 12;
    path_ = std::filesystem::temp_directory_path() /
            ("bibliotheca-" + portus::base64url_encode(portus::random_bytes(kRandomBytes)));
    if (!std::filesystem::create_directory(path_)) {
        throw std::filesystem::filesystem_error("work folder exists", path_,
                                                std::make_error_code(std::errc::file_exists));
    }
    std::filesystem::permissions(path_, std::filesystem::perms::owner_all);
}

WorkFolder::~WorkFolder() {
    std::error_code ignored; // 破棄の中なので、伝える先が無い
    std::filesystem::remove_all(path_, ignored);
}

} // namespace bibliotheca::transfer
