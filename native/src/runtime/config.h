// Domain: service-runtime
#pragma once
// 起動の設定。値は Excubitor が環境変数で渡す。足りなければ、変数の名前だけを示して止まる
#include "support/environment.h"
#include "support/expected.h"

#include <filesystem>
#include <set>
#include <string>

namespace bibliotheca::runtime {

// 前後の空白を除いた値。無いか空白だけなら「Missing required environment variable: <name>」
[[nodiscard]] support::Expected<std::string> require_env(
    const char* name, const support::EnvironmentLookup& environment);

struct RuntimeConfig {
    int port = 0;
    std::filesystem::path data_dir;
    std::string cernere_url; // 末尾の / は除いてある。https か、この端末の http の Origin
    std::string audience;    // 公開の URL。Cernere の token の宛先と一致すること
    std::string client_id;
    std::string client_secret;       // 秘匿値。ログに出さない
    std::set<std::string> admin_ids; // Cernere の利用者 id
    std::string openbd_url;          // 本の書誌を聞く先
};

[[nodiscard]] support::Expected<RuntimeConfig> read_runtime_config(
    const support::EnvironmentLookup& environment, const std::filesystem::path& root_dir);

// BIBLIOTHECA_DATA。無ければ <root_dir>/data
[[nodiscard]] std::filesystem::path read_data_dir(const support::EnvironmentLookup& environment,
                                                  const std::filesystem::path& root_dir);

} // namespace bibliotheca::runtime
