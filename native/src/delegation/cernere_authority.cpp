// Domain: glab-delegation
#include "delegation/cernere_authority.h"

#include <chrono>
#include <utility>

namespace bibliotheca::delegation {
namespace {

using portus::Json;

constexpr int kLoginTimeoutMs = 15'000;
constexpr int kAuthorityTimeoutMs = 10'000;
constexpr int kUnauthorized = 401;

// 送れなかったときは、理由を失敗として返す。リダイレクトには従わない
support::Expected<portus::FetchResponse> post(const std::string& url, const Json& body,
                                              const std::string& bearer, int timeout_ms,
                                              portus::FetchCancelFlag cancel) {
    portus::FetchRequest request;
    request.method = "POST";
    request.headers = {{"content-type", "application/json"}};
    if (!bearer.empty()) request.headers.emplace_back("authorization", "Bearer " + bearer);
    request.body = body.dump();
    request.timeout_ms = timeout_ms;
    request.cancel = std::move(cancel);
    try {
        return portus::fetch(url, request);
    } catch (const portus::FetchError& error) {
        return support::failure(std::string("Cernere is unreachable: ") + error.what());
    }
}

support::Expected<Json> read_answer(const portus::FetchResponse& response) {
    if (!response.ok()) {
        return support::failure("Cernere service authority denied or unavailable (" +
                                std::to_string(response.status) + ")");
    }
    try {
        return Json::parse(response.body);
    } catch (const portus::JsonError&) {
        return support::failure("Cernere did not answer with JSON");
    }
}

} // namespace

CernereAuthority::CernereAuthority(ServiceAccount account, portus::FetchCancelFlag cancel)
    : account_(std::move(account)), cancel_(std::move(cancel)) {}

support::Expected<Json> CernereAuthority::call(const std::string& action, const Json& body) {
    const support::Expected<std::string> token = credential();
    if (!token) return support::Unexpected(token.error());
    const support::Expected<portus::FetchResponse> response =
        post(account_.cernere_url + "/api/auth/service/" + action, body, *token,
             kAuthorityTimeoutMs, cancel_);
    if (!response) return support::Unexpected(response.error());
    if (response->status == kUnauthorized) {
        // 資格が無効になったのかもしれないので、次の要求で取り直す。この要求はやり直さない
        const std::scoped_lock lock(mutex_);
        if (credential_.token == *token) credential_ = {};
    }
    return read_answer(*response);
}

support::Expected<std::string> CernereAuthority::credential() {
    const std::scoped_lock lock(mutex_);
    if (credential_.token.empty() || credential_.expires_at <= support::current_time()) {
        support::Expected<Credential> renewed = authenticate();
        if (!renewed) return support::Unexpected(renewed.error());
        credential_ = std::move(renewed).value();
    }
    return credential_.token;
}

support::Expected<CernereAuthority::Credential> CernereAuthority::authenticate() const {
    constexpr double kMarginSeconds = 60;
    constexpr double kLongestSeconds = 366.0 * 24 * 60 * 60;
    const support::Expected<portus::FetchResponse> response =
        post(account_.cernere_url + "/api/auth/login",
             Json::object({{"grant_type", "project_credentials"},
                           {"client_id", account_.client_id},
                           {"client_secret", account_.client_secret}}),
             {}, kLoginTimeoutMs, cancel_);
    if (!response) return support::Unexpected(response.error());
    const support::Expected<Json> answer = read_answer(*response);
    if (!answer) return support::Unexpected(answer.error());
    const Json& token = answer->at("accessToken");
    const double seconds = answer->at("expiresIn").as_number(0);
    if (answer->at("tokenType") != Json("project") || token.as_string().empty() ||
        !(seconds > kMarginSeconds) || seconds > kLongestSeconds ||
        answer->at("project").at("key") != Json(kProjectKey)) {
        return support::failure("Invalid project credential response");
    }
    const auto lifetime = std::chrono::duration<double>(seconds - kMarginSeconds);
    return Credential{.token = token.as_string(),
                      .expires_at = support::current_time() +
                                    std::chrono::floor<std::chrono::milliseconds>(lifetime)};
}

} // namespace bibliotheca::delegation
