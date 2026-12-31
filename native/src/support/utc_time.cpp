// Domain: native-foundation
#include "support/utc_time.h"

#include <portus/text.hpp>
#include <portus/util.hpp>

namespace bibliotheca::support {

UtcTime current_time() {
    return std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
}

std::string iso_text(UtcTime time) { return portus::iso_time(time.time_since_epoch().count()); }

std::optional<UtcTime> time_from_iso(std::string_view text) {
    const std::optional<std::int64_t> milliseconds = portus::parse_iso8601_ms(text);
    if (!milliseconds) return std::nullopt;
    return UtcTime(std::chrono::milliseconds(*milliseconds));
}

} // namespace bibliotheca::support
