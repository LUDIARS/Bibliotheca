// Domain: service-runtime
#include "runtime/config.h"

#include <lapilli/test/check.hpp>

#include <map>
#include <string>

using namespace bibliotheca;

namespace {

using Values = std::map<std::string, std::string>;

Values complete() {
    return {{"CERNERE_BASE_URL", "https://auth.example.test/"},
            {"BIBLIOTHECA_PUBLIC_URL", " https://bb.example.test "},
            {"CERNERE_PROJECT_CLIENT_ID", "id"},
            {"CERNERE_PROJECT_CLIENT_SECRET", "secret"}};
}

support::Expected<runtime::RuntimeConfig> read(const Values& values) {
    return runtime::read_runtime_config(
        [&values](const char* name) -> std::optional<std::string> {
            const auto found = values.find(name);
            return found == values.end() ? std::nullopt : std::optional(found->second);
        },
        "/srv/bibliotheca");
}

std::string failure_of(Values values, const std::string& name, const std::string& value) {
    values[name] = value;
    const auto config = read(values);
    return config ? "" : config.error().message;
}

} // namespace

LAPILLI_TEST("要る値がそろえば、残りは既定で動く") {
    const auto config = read(complete());
    LAPILLI_CHECK(config.has_value());
    LAPILLI_CHECK_EQ(config->port, 17501);
    LAPILLI_CHECK_EQ(config->cernere_url, std::string("https://auth.example.test"));
    LAPILLI_CHECK_EQ(config->audience, std::string("https://bb.example.test"));
    LAPILLI_CHECK(config->data_dir == std::filesystem::path("/srv/bibliotheca/data"));
    LAPILLI_CHECK(config->admin_ids.empty());
}

LAPILLI_TEST("足りない値は、名前だけを示して断る") {
    for (const auto& [name, value] : complete()) {
        LAPILLI_CHECK_EQ(failure_of(complete(), name, "  "),
                         "Missing required environment variable: " + name);
    }
}

LAPILLI_TEST("Cernere の行き先は、https かこの端末だけ") {
    const std::string refused = "Cernere authority must be an HTTPS or loopback HTTP origin";
    for (const char* const url : {"http://auth.example.test", "https://u:p@auth.example.test",
                                  "https://auth.example.test/path", "auth.example.test"}) {
        LAPILLI_CHECK_EQ(failure_of(complete(), "CERNERE_BASE_URL", url), refused);
    }
    LAPILLI_CHECK_EQ(failure_of(complete(), "CERNERE_BASE_URL", "http://127.0.0.1:8080"),
                     std::string());
}

LAPILLI_TEST("管理者の一覧は、空の欄を捨てる") {
    Values values = complete();
    values["BIBLIOTHECA_ADMIN_IDS"] = " ann, ,ben,";
    LAPILLI_CHECK(read(values)->admin_ids == std::set<std::string>({"ann", "ben"}));
}

LAPILLI_TEST("ポートは 1〜65535 の整数だけ") {
    for (const char* const port : {"0", "70000", "x", "1.5"})
        LAPILLI_CHECK(!failure_of(complete(), "BIBLIOTHECA_PORT", port).empty());
}
