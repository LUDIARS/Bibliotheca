// Domain: executive-equipment-import
#include "support/ed25519_key.h"

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <limits>
#include <stdexcept>

namespace bibliotheca::support {
namespace {

struct BioFree {
    void operator()(BIO* bio) const noexcept { BIO_free_all(bio); }
};
struct ContextFree {
    void operator()(EVP_MD_CTX* context) const noexcept { EVP_MD_CTX_free(context); }
};

// 暗号化された鍵のパスワードを、端末に聞かない
int no_password(char* /*buffer*/, int /*size*/, int /*is_writing*/, void* /*user*/) { return -1; }

} // namespace

void Ed25519Key::Free::operator()(evp_pkey_st* key) const noexcept { EVP_PKEY_free(key); }

std::optional<Ed25519Key> Ed25519Key::from_pem(std::string_view pem) {
    if (pem.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)()))
        return std::nullopt;
    const std::unique_ptr<BIO, BioFree> bio(
        BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())));
    if (!bio) return std::nullopt;
    Handle key(PEM_read_bio_PrivateKey(bio.get(), nullptr, no_password, nullptr));
    ERR_clear_error();
    if (!key || EVP_PKEY_get_id(key.get()) != EVP_PKEY_ED25519) return std::nullopt;
    return Ed25519Key(std::move(key));
}

std::string Ed25519Key::sign(std::string_view message) const {
    constexpr std::size_t kSignatureBytes = 64;
    std::string signature(kSignatureBytes, '\0');
    std::size_t size = signature.size();
    const std::unique_ptr<EVP_MD_CTX, ContextFree> context(EVP_MD_CTX_new());
    // NOLINTBEGIN(cppcoreguidelines-pro-type-reinterpret-cast): OpenSSL の C API のバイト型 (§C2.5)
    const bool is_signed =
        context && EVP_DigestSignInit(context.get(), nullptr, nullptr, nullptr, key_.get()) == 1 &&
        EVP_DigestSign(context.get(), reinterpret_cast<unsigned char*>(signature.data()), &size,
                       reinterpret_cast<const unsigned char*>(message.data()), message.size()) == 1;
    // NOLINTEND(cppcoreguidelines-pro-type-reinterpret-cast)
    if (!is_signed) throw std::runtime_error("Ed25519 signing failed");
    return signature;
}

} // namespace bibliotheca::support
