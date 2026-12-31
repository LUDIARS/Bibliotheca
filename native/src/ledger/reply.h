// Domain: service-runtime
#pragma once
// Node 版 (Hono) と同じ見出しの応答と、本文の読み方
#include <portus/http.hpp>
#include <portus/json.hpp>

#include <optional>
#include <string_view>

namespace bibliotheca::ledger {

[[nodiscard]] portus::Reply json_reply(const portus::Json& data, int status = 200);
[[nodiscard]] portus::Reply error_reply(int status, std::string_view code); // {"error":…}

// 本文の JSON。content-type は見ない。読めないものと、false・0・""・null は nullopt
[[nodiscard]] std::optional<portus::Json> read_json_body(const portus::RequestContext& request);

} // namespace bibliotheca::ledger
