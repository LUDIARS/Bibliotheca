// Domain: service-runtime
#include "runtime/config.h"

#include "support/path_text.h"

#include <portus/text.hpp>
#include <portus/util.hpp>
#include <portus/web/net/web_url.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <utility>

namespace bibliotheca::runtime {
namespace {

constexpr double kDefaultPort = 17501;
constexpr double kMaxPort = 65'535;
constexpr std::string_view kOpenBdUrl = "https://api.openbd.jp/v1/get";

std::string trimmed(const support::EnvironmentLookup& environment, const char* name) {
    return std::string(portus::ecma_trim(environment(name).value_or("")));
}

// 資格を送る先なので、https か、この端末の中だけにする
support::Expected<std::string> read_authority(const std::string& text) {
    constexpr std::array<std::string_view, 3> kLoopback{"localhost", "127.0.0.1", "[::1]"};
    const auto url = portus::web::net::parse_web_url(text);
    const bool is_origin = url && url->username.empty() && url->password.empty() &&
                           url->search.empty() && url->hash.empty() && url->pathname == "/";
    const bool is_safe =
        is_origin &&
        (url->protocol == "https:" ||
         (url->protocol == "http:" && std::ranges::contains(kLoopback, url->hostname)));
    if (!is_safe)
        return support::failure("Cernere authority must be an HTTPS or loopback HTTP origin");
    return url->origin();
}

support::Expected<int> read_port(const support::EnvironmentLookup& environment) {
    const std::optional<std::string> text = environment("BIBLIOTHECA_PORT");
    const std::optional<double> port = text ? portus::js_number(*text) : kDefaultPort;
    if (!port || *port < 1 || *port > kMaxPort || std::floor(*port) != *port)
        return support::failure("BIBLIOTHECA_PORT must be a port number");
    return static_cast<int>(*port);
}

std::set<std::string> read_admin_ids(const support::EnvironmentLookup& environment) {
    std::set<std::string> ids;
    for (const std::string& part :
         portus::split(environment("BIBLIOTHECA_ADMIN_IDS").value_or(""), ',')) {
        std::string id(portus::ecma_trim(part));
        if (!id.empty()) ids.insert(std::move(id));
    }
    return ids;
}

} // namespace

support::Expected<std::string> require_env(const char* name,
                                           const support::EnvironmentLookup& environment) {
    std::string value = trimmed(environment, name);
    if (value.empty())
        return support::failure(std::string("Missing required environment variable: ") + name);
    return value;
}

std::filesystem::path read_data_dir(const support::EnvironmentLookup& environment,
                                    const std::filesystem::path& root_dir) {
    std::string data_dir = trimmed(environment, "BIBLIOTHECA_DATA");
    if (data_dir.empty()) data_dir = "data";
    return (root_dir / support::path_from_utf8(data_dir)).lexically_normal();
}

support::Expected<RuntimeConfig> read_runtime_config(const support::EnvironmentLookup& environment,
                                                     const std::filesystem::path& root_dir) {
    RuntimeConfig config;
    const std::array<std::pair<const char*, std::string*>, 4> required{
        {{"CERNERE_BASE_URL", &config.cernere_url},
         {"BIBLIOTHECA_PUBLIC_URL", &config.audience},
         {"CERNERE_PROJECT_CLIENT_ID", &config.client_id},
         {"CERNERE_PROJECT_CLIENT_SECRET", &config.client_secret}}};
    for (const auto& [name, place] : required) {
        support::Expected<std::string> value = require_env(name, environment);
        if (!value) return support::Unexpected(value.error());
        *place = std::move(value).value();
    }
    support::Expected<std::string> authority = read_authority(config.cernere_url);
    if (!authority) return support::Unexpected(authority.error());
    config.cernere_url = std::move(authority).value();
    const support::Expected<int> port = read_port(environment);
    if (!port) return support::Unexpected(port.error());
    config.port = *port;
    config.data_dir = read_data_dir(environment, root_dir);
    config.admin_ids = read_admin_ids(environment);
    config.openbd_url = trimmed(environment, "BIBLIOTHECA_OPENBD_URL");
    if (config.openbd_url.empty()) config.openbd_url = kOpenBdUrl;
    return config;
}

} // namespace bibliotheca::runtime
