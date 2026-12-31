// Domain: service-runtime
#include "ledger/reply.h"

#include <portus/text.hpp>

#include <utility>

namespace bibliotheca::ledger {

using portus::Json;
using portus::Reply;

Reply json_reply(const Json& data, int status) {
    return {status, data.dump(), {{"content-type", "application/json"}}};
}

Reply error_reply(int status, std::string_view code) {
    return json_reply(Json::object({{"error", code}}), status);
}

std::optional<Json> read_json_body(const portus::RequestContext& request) {
    try {
        Json body = Json::parse(portus::utf8_decode_lossy(request.body));
        const bool is_empty =
            body.is_null() || body == Json(false) || body == Json(0) || body == Json(std::string());
        return is_empty ? std::nullopt : std::optional(std::move(body));
    } catch (const portus::JsonError&) {
        return std::nullopt;
    }
}

} // namespace bibliotheca::ledger
