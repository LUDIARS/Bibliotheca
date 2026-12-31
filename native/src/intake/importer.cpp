// Domain: executive-equipment-import
#include "intake/importer.h"

#include "intake/equipment_items.h"
#include "support/utc_time.h"

#include <portus/crypto.hpp>
#include <portus/text.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <string_view>
#include <vector>

namespace bibliotheca::intake {
namespace {

using portus::Json;
using support::Expected;

struct Authorization {
    std::string source;
    std::string actor_id;
    std::string instruction_hash;
    std::vector<EquipmentItem> items;
};

bool is_whole_number(const Json& value) {
    constexpr double kMaxSafeInteger = 9'007'199'254'740'991;
    const double number = value.as_number();
    return value.is_number() && std::trunc(number) == number && std::abs(number) <= kMaxSafeInteger;
}

bool is_sha256(std::string_view text) {
    constexpr std::size_t kLength = 64;
    return text.size() == kLength && std::ranges::all_of(text, [](char c) {
               return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
           });
}

// 出してから 24 時間以内で、指示した人と出どころが合っているものだけを読む
Expected<Authorization> read_authorization(const Json& payload, std::int64_t now) {
    constexpr double kLongestSeconds = 86'400;
    const Json& issued = payload.at("issuedAt");
    const Json& expires = payload.at("expiresAt");
    const auto current = static_cast<double>(now);
    const std::string& source = payload.at("source").as_string();
    const std::string& actor_id = payload.at("actorId").as_string();
    const std::string& instruction_hash = payload.at("instructionHash").as_string();
    const bool is_current = is_whole_number(issued) && is_whole_number(expires) &&
                            issued.as_number() <= current && expires.as_number() > current &&
                            expires.as_number() - issued.as_number() <= kLongestSeconds;
    if (payload.at("service") != Json("bibliotheca") || payload.at("version") != Json(1) ||
        !is_current || !payload.at("actorId").is_string() || discord_author(source) != actor_id ||
        !is_sha256(instruction_hash)) {
        return support::failure("Invalid or expired authorization");
    }
    Expected<std::vector<EquipmentItem>> items = read_equipment_items(payload.at("items"));
    if (!items) return support::Unexpected(items.error());
    return Authorization{.source = source,
                         .actor_id = actor_id,
                         .instruction_hash = instruction_hash,
                         .items = std::move(items).value()};
}

ImportResult write_batch(lapilli::sqlite::Database& database, const Authorization& authorization,
                         const std::string& digest, std::int64_t now) {
    lapilli::sqlite::Transaction transaction(database);
    const std::size_t count = authorization.items.size();
    const bool is_replay = database.prepare("SELECT 1 FROM equipment_import_batch WHERE digest = ?")
                               .bind_all(digest)
                               .first([](const lapilli::sqlite::Statement&) { return true; })
                               .has_value();
    if (is_replay) return {.count = count, .is_replay = true};
    const std::string at = support::iso_text(support::UtcTime(std::chrono::seconds(now)));
    lapilli::sqlite::Statement insert = database.prepare(
        "INSERT INTO equipment (qr_code, name, spec, added_at, added_by_user_id) "
        "VALUES (?, ?, ?, ?, 'service:cc-equipment-import')");
    for (const EquipmentItem& item : authorization.items)
        insert.bind_all(item.qr_code, item.name, item.spec, at).run();
    database
        .prepare(
            "INSERT INTO equipment_import_batch "
            "(digest, source, actor_id, instruction_hash, imported_at) VALUES (?, ?, ?, ?, ?)")
        .bind_all(digest, authorization.source, authorization.actor_id,
                  authorization.instruction_hash, at)
        .run();
    transaction.commit();
    return {.count = count, .is_replay = false};
}

} // namespace

Expected<ImportResult> import_equipment(lapilli::sqlite::Database& database, const Json& envelope,
                                        const std::string& public_key, std::int64_t now) {
    constexpr std::size_t kLongestPayload = 2'000'000;
    const std::string& encoded = envelope.at("payload").as_string();
    const Json& signature = envelope.at("signature");
    if (!envelope.at("payload").is_string() || !signature.is_string() ||
        encoded.size() > kLongestPayload) {
        return support::failure("Signed equipment bundle required");
    }
    const std::string bytes = portus::base64_decode_lenient(encoded);
    const std::optional<std::string> key = portus::ed25519_public_from_pem(public_key);
    if (!key || !portus::ed25519_verify(*key, bytes,
                                        portus::base64_decode_lenient(signature.as_string()))) {
        return support::failure("Invalid signature");
    }
    try {
        const Expected<Authorization> authorization =
            read_authorization(Json::parse(portus::utf8_decode_lossy(bytes, false)), now);
        if (!authorization) return support::Unexpected(authorization.error());
        return write_batch(database, *authorization, portus::hex(portus::sha256(bytes)), now);
    } catch (const portus::JsonError&) {
        return support::failure("Signed payload is not JSON");
    } catch (const lapilli::sqlite::Error& error) {
        return support::failure(error.what()); // もうある機材など。何も書いていない
    }
}

} // namespace bibliotheca::intake
