// Domain: site-bootstrap
#pragma once
// Excubitor の data-export と data-import。Bibliotheca を止めてから動かす (SPEC-BB-AWS-001)
//   data-export --output <絶対パス>
//   data-import --input <絶対パス> --sha256 <64 桁の小文字の 16 進>
#include "support/expected.h"

#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace bibliotheca::transfer {

[[nodiscard]] bool is_transfer_command(std::string_view name);

// 成功なら空の文。取り込みは、もう台帳があれば断り、返却の QR は持ち込まない
//   name は is_transfer_command が true を返すもの
[[nodiscard]] support::Expected<std::string> run_transfer_command(
    std::string_view name, std::span<const std::string_view> arguments,
    const std::filesystem::path& data_dir);

} // namespace bibliotheca::transfer
