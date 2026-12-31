// Domain: glab-delegation
#pragma once
// Cernere (認証のサービス) に、委譲の許可 1 回分を使い切ってもらう。
//   Node 版が固定して使う Composite SDK (vendor/cernere-composite)
//   と同じ要求を送る。許可は覚えず、やり直しもしない
#include "support/expected.h"
#include "support/utc_time.h"

#include <portus/json.hpp>
#include <portus/net.hpp>

#include <mutex>
#include <string>

namespace bibliotheca::delegation {

inline constexpr const char* kProjectKey = "bibliotheca";

struct ServiceAccount {
    std::string cernere_url; // Origin (末尾の / なし)
    std::string client_id;
    std::string client_secret; // 秘匿値。ログに出さない
};

// Thread-safety: thread-safe。通信するので、10 秒ほど待つことがある
class CernereAuthority {
public:
    // cancel が立つと、待っている通信を打ち切り、以後は通信しない
    CernereAuthority(ServiceAccount account, portus::FetchCancelFlag cancel);

    // POST /api/auth/service/<action>。2xx の JSON だけを返す
    [[nodiscard]] support::Expected<portus::Json> call(const std::string& action,
                                                       const portus::Json& body);

private:
    struct Credential {
        std::string token;
        support::UtcTime expires_at;
    };
    [[nodiscard]] support::Expected<std::string> credential();
    [[nodiscard]] support::Expected<Credential> authenticate() const;

    ServiceAccount account_;
    portus::FetchCancelFlag cancel_;
    std::mutex mutex_; // 資格の取り直しを、同時に 1 つにする
    Credential credential_;
};

} // namespace bibliotheca::delegation
