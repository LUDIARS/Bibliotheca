// Domain: native-foundation
#pragma once
// 試験だけで使う、Cernere の代わりの署名。製品のコードは検証だけを行う
#include "support/ed25519_key.h"

#include <portus/crypto.hpp>
#include <portus/json.hpp>
#include <portus/paseto.hpp>

#include <string>

namespace bibliotheca::testing {

class TokenIssuer {
public:
    TokenIssuer(); // 毎回新しい鍵を作る

    // {kind, sub, role, displayName, aud, iat, exp} に changes を重ねた token
    [[nodiscard]] std::string token(const std::string& user_id,
                                    const portus::Json& changes = portus::Json::object()) const;
    [[nodiscard]] portus::PasetoPublicKey public_key() const { return {"test-key", public_key_}; }

    static constexpr const char* kAudience = "https://bb.example.test";

private:
    explicit TokenIssuer(const portus::Ed25519PemPair& pair);

    support::Ed25519Key key_;
    std::string public_key_; // 生の 32 バイト
};

} // namespace bibliotheca::testing
