// Domain: executive-equipment-import
#pragma once
// Ed25519 の秘密鍵で署名する。検証は portus::ed25519_verify
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

struct evp_pkey_st; // OpenSSL の EVP_PKEY

namespace bibliotheca::support {

class Ed25519Key {
public:
    // PKCS#8 の PEM。読めないものと、ほかの種類の鍵は nullopt
    [[nodiscard]] static std::optional<Ed25519Key> from_pem(std::string_view pem);

    [[nodiscard]] std::string sign(std::string_view message) const; // 64 バイト

private:
    struct Free {
        void operator()(evp_pkey_st* key) const noexcept;
    };
    using Handle = std::unique_ptr<evp_pkey_st, Free>;
    explicit Ed25519Key(Handle key) : key_(std::move(key)) {}

    Handle key_;
};

} // namespace bibliotheca::support
