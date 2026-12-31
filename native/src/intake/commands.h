// Domain: executive-equipment-import
#pragma once
// 機材の取り込みのコマンド。鍵は環境変数で受け取り、引数には書かせない
//   equipment-sign   --input <一覧.json> --output <署名済み.json> --session <Cc の session>
//   --message <番号>
//                    環境変数: CONCORDIA_URL、BIBLIOTHECA_IMPORT_SIGNING_KEY (PEM)
//   equipment-import --input <署名済み.json>
//                    環境変数: BIBLIOTHECA_DATA (絶対パス)、BIBLIOTHECA_IMPORT_PUBLIC_KEY (PEM)
#include "support/environment.h"
#include "support/expected.h"

#include <span>
#include <string>
#include <string_view>

namespace bibliotheca::intake {

[[nodiscard]] bool is_intake_command(std::string_view name);

// 成功なら、標準出力に出す文。name は is_intake_command が true を返すもの
[[nodiscard]] support::Expected<std::string> run_intake_command(
    std::string_view name, std::span<const std::string_view> arguments,
    const support::EnvironmentLookup& environment);

} // namespace bibliotheca::intake
