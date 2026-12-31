// Domain: native-foundation
#include "paseto_token.h"

#include "support/utc_time.h"

#include <portus/crypto.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <string_view>

namespace bibliotheca::testing {
namespace {

// 前から順に、長さと中身を繋いだもの (PASETO の PAE)
std::string pre_authentication_encoding(const std::array<std::string_view, 4>& pieces) {
    std::string out;
    const auto append_length = [&out](std::uint64_t length) {
        constexpr int kBytes = 8;
        for (int i = 0; i < kBytes; ++i) {
            out += static_cast<char>(length & 0xFFU);
            length >>= 8U;
        }
    };
    append_length(pieces.size());
    for (const std::string_view piece : pieces) {
        append_length(piece.size());
        out += piece;
    }
    return out;
}

} // namespace

TokenIssuer::TokenIssuer() : TokenIssuer(portus::ed25519_generate_pem()) {}

TokenIssuer::TokenIssuer(const portus::Ed25519PemPair& pair)
    : key_(support::Ed25519Key::from_pem(pair.private_key).value()),
      public_key_(portus::ed25519_public_from_pem(pair.public_key).value()) {}

std::string TokenIssuer::token(const std::string& user_id, const portus::Json& changes) const {
    const support::UtcTime now = support::current_time();
    portus::Json payload =
        portus::Json::object({{"kind", "user_for_project"},
                              {"sub", user_id},
                              {"role", "general"},
                              {"displayName", user_id + " さん"},
                              {"projectKey", "bibliotheca"},
                              {"aud", kAudience},
                              {"iat", support::iso_text(now)},
                              {"exp", support::iso_text(now + std::chrono::minutes(5))}});
    for (const auto& [name, value] : changes.members()) payload.set(name, value);
    const std::string message = payload.dump();
    const std::string signature =
        key_.sign(pre_authentication_encoding({"v4.public.", message, "", ""}));
    return "v4.public." + portus::base64url_encode(message + signature);
}

} // namespace bibliotheca::testing
