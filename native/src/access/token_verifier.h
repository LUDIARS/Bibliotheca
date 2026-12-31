// Domain: service-runtime
#pragma once
// ブラウザが持って来る Cernere の token (PASETO v4.public) を、公開鍵で確かめる
#include "access/identity.h"

#include <portus/http.hpp>
#include <portus/paseto.hpp>

#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace bibliotheca::access {

// authorization: Bearer … か、cookie の cernere_token。どちらも無ければ nullopt
[[nodiscard]] std::optional<std::string> token_of(const portus::Headers& headers);

// Thread-safety: thread-safe。鍵は PasetoKeyRefresher が、別のスレッドから足す
class TokenVerifier {
public:
    TokenVerifier(std::string audience, std::set<std::string> admin_ids);

    // 署名、期限、宛先、種類 (user_for_project) がそろったものだけを通す
    [[nodiscard]] std::optional<Identity> verify(std::string_view token) const;
    [[nodiscard]] bool is_admin(const std::string& user_id) const;
    [[nodiscard]] portus::PasetoKeyRing& keys() { return keys_; }

private:
    std::string audience_;
    std::set<std::string> admin_ids_;
    portus::PasetoKeyRing keys_;
};

} // namespace bibliotheca::access
