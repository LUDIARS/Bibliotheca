// Domain: executive-equipment-import
#include "intake/signer.h"

#include "intake/equipment_items.h"

#include <portus/crypto.hpp>
#include <portus/net.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>
#include <portus/web/net/web_url.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <utility>

namespace bibliotheca::intake {
namespace {

using portus::Json;
using support::Expected;

struct Instruction {
    std::string source;
    std::string actor_id;
    std::string text;
};

// 人が Discord から書いた発言だけを、指示として読む。AI とシステムの発言は断る
Expected<Instruction> read_instruction(const Json& history, double message_id) {
    for (const Json& message : history.at("messages").items()) {
        if (message.at("id") != Json(message_id)) continue;
        const Json& metadata = message.at("metadata");
        const std::string& source = metadata.at("inject_source").as_string();
        const std::string& text = message.at("content").as_string();
        const std::optional<std::string> author = discord_author(source);
        if (message.at("author_type") != Json("user") ||
            metadata.at("inject_is_cc") != Json(false) || !author ||
            portus::ecma_trim(text).empty()) {
            break;
        }
        return Instruction{.source = source, .actor_id = *author, .text = text};
    }
    return support::failure("Verified human Discord instruction required");
}

bool is_executive(const Json& roster, const std::string& actor_id) {
    return std::ranges::any_of(roster.at("members").items(), [&actor_id](const Json& member) {
        return member.at("platform_user_id") == Json(actor_id) &&
               member.at("role") == Json("executive");
    });
}

} // namespace

Expected<ReadEvidence> local_concordia(const std::string& url) {
    constexpr std::array<std::string_view, 3> kLocal{"127.0.0.1", "localhost", "[::1]"};
    const auto parsed = portus::web::net::parse_web_url(url);
    if (!parsed || !std::ranges::contains(kLocal, parsed->hostname) ||
        parsed->protocol != "http:" || !parsed->username.empty() || !parsed->password.empty() ||
        parsed->pathname != "/") {
        return support::failure("Cc must be the trusted local catalog endpoint");
    }
    return ReadEvidence([origin = parsed->origin()](const std::string& path) -> Expected<Json> {
        constexpr int kTimeoutMs = 10'000;
        portus::FetchRequest request;
        request.timeout_ms = kTimeoutMs;
        try {
            const portus::FetchResponse response = portus::fetch(origin + path, request);
            if (response.ok()) return Json::parse(response.body);
        } catch (const portus::FetchError& error) {
            return support::failure(std::string("Cc evidence unavailable: ") + error.what());
        } catch (const portus::JsonError&) {
            return support::failure("Cc evidence is not JSON");
        }
        return support::failure("Cc evidence unavailable");
    });
}

Expected<Json> sign_equipment_import(const SigningRequest& request, const support::Ed25519Key& key,
                                     const ReadEvidence& read) {
    constexpr double kMaxSafeInteger = 9'007'199'254'740'991;
    constexpr std::int64_t kLifetimeSeconds = 86'400;
    const bool is_reference = std::trunc(request.message_id) == request.message_id &&
                              request.message_id >= 1 && request.message_id <= kMaxSafeInteger;
    if (!is_reference || request.session.empty())
        return support::failure("Cc source reference required");
    const Expected<Json> history =
        read("/v1/sessions/" + portus::percent_encode_component(request.session) +
             "/messages?after=" + Json(request.message_id - 1).dump() + "&limit=1");
    if (!history) return support::Unexpected(history.error());
    const Expected<Instruction> instruction = read_instruction(*history, request.message_id);
    if (!instruction) return support::Unexpected(instruction.error());
    const Expected<Json> roster = read("/v1/staff?platform=discord");
    if (!roster) return support::Unexpected(roster.error());
    if (!is_executive(*roster, instruction->actor_id))
        return support::failure("Instruction author is not an executive");
    const Expected<std::vector<EquipmentItem>> items = read_equipment_items(request.items);
    if (!items) return support::Unexpected(items.error());

    const std::string payload =
        Json::object({{"service", "bibliotheca"},
                      {"version", 1},
                      {"issuedAt", request.now},
                      {"expiresAt", request.now + kLifetimeSeconds},
                      {"source", instruction->source},
                      {"actorId", instruction->actor_id},
                      {"instructionHash", portus::hex(portus::sha256(instruction->text))},
                      {"items", items_json(*items)}})
            .dump();
    return Json::object({{"payload", portus::base64_encode(payload)},
                         {"signature", portus::base64_encode(key.sign(payload))}});
}

} // namespace bibliotheca::intake
