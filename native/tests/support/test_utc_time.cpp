// Domain: native-foundation
#include "support/utc_time.h"

#include <lapilli/test/check.hpp>

#include <chrono>
#include <string>

using namespace bibliotheca;

LAPILLI_TEST("時刻は toISOString と同じ形にし、読み戻せる") {
    const support::UtcTime time{std::chrono::milliseconds{1'791'968'400'007}};
    LAPILLI_CHECK_EQ(support::iso_text(time), std::string("2026-10-14T09:00:00.007Z"));
    LAPILLI_CHECK(support::time_from_iso("2026-10-14T09:00:00.007Z") == time);
    LAPILLI_CHECK(!support::time_from_iso("きのう"));
}
