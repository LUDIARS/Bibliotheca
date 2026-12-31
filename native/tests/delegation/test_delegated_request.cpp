// Domain: glab-delegation
#include "delegation/delegated_request.h"

#include <lapilli/test/check.hpp>

#include <chrono>
#include <string>

using namespace bibliotheca;
using portus::Json;

namespace {

constexpr support::UtcTime kNow{std::chrono::milliseconds{1'791'968'400'000}};
const std::string kToken(43, 'a');

portus::Headers delegated_headers() {
    portus::Headers headers;
    headers.add("authorization", "Cernere-Delegation " + kToken);
    headers.add("x-cernere-request-id", "request-1");
    return headers;
}

delegation::DelegatedRequest own_loans() {
    const std::string path = "/api/integrations/glab/loans/mine";
    return delegation::read_delegated_request(delegation::glab_operation("GET", path).value(),
                                              "GET", path + "?all=1", delegated_headers())
        .value();
}

Json decision() {
    return Json::object(
        {{"allowed", true},
         {"requestId", "request-1"},
         {"sourceProject", "glab"},
         {"projectKey", "bibliotheca"},
         {"user",
          Json::object(
              {{"id", "ann"}, {"role", "general"}, {"displayName", "Ann"}, {"email", nullptr}})},
         {"risk", "sensitive_read"},
         {"expiresAt", "2026-10-14T09:00:20.000Z"}});
}

} // namespace

LAPILLI_TEST("SPEC-BB-GLAB-SCOPED-DELEGATION-001: 表にある操作だけを開ける") {
    const std::string base(delegation::kGlabPrefix);
    LAPILLI_CHECK_EQ(std::string(delegation::glab_operation("POST", base + "/loans")->action),
                     std::string("loans.create"));
    LAPILLI_CHECK(!delegation::glab_operation("HEAD", base + "/items/equipment"));
    LAPILLI_CHECK(!delegation::glab_operation("GET", base + "/loans/open"));
    LAPILLI_CHECK(!delegation::glab_operation("POST", base + "/items/books/bulk"));
    LAPILLI_CHECK(!delegation::glab_operation("GET", "/api/me"));
}

LAPILLI_TEST("ふつうの資格や、cookie の付いた要求は、委譲とみなさない") {
    const auto operation = delegation::glab_operation("GET", "/api/integrations/glab/me").value();
    const auto read = [&](const portus::Headers& headers) {
        return delegation::read_delegated_request(operation, "GET", "/api/integrations/glab/me",
                                                  headers)
            .has_value();
    };
    LAPILLI_CHECK(read(delegated_headers()));
    portus::Headers with_cookie = delegated_headers();
    with_cookie.add("cookie", "cernere_token=old");
    LAPILLI_CHECK(!read(with_cookie));
    portus::Headers twice = delegated_headers();
    twice.add("x-cernere-request-id", "request-2");
    LAPILLI_CHECK(!read(twice));
    portus::Headers bearer;
    bearer.add("authorization", "Bearer " + kToken);
    bearer.add("x-cernere-request-id", "request-1");
    LAPILLI_CHECK(!read(bearer));
    portus::Headers without_id;
    without_id.add("authorization", "Cernere-Delegation " + kToken);
    LAPILLI_CHECK(!read(without_id));
}

LAPILLI_TEST("Cernere に送る要約は、Node 版の Composite SDK と同じ") {
    portus::Headers headers = delegated_headers();
    headers.add("content-type", "application/json");
    headers.add("accept", "*/*");
    // node: createHash('sha256').update(JSON.stringify([['accept','*/*'],…])).digest('base64url')
    LAPILLI_CHECK_EQ(delegation::headers_digest(headers),
                     std::string("jm4g2jdJGQJST7ISvJylk2eonhHf7MYBc1P4aOB2Nqw"));
    const Json request = delegation::consume_request(own_loans(), headers, "");
    LAPILLI_CHECK_EQ(request.at("path").as_string(),
                     std::string("/api/integrations/glab/loans/mine?all=1"));
    LAPILLI_CHECK(request.at("resource") == request.at("path"));
    LAPILLI_CHECK_EQ(request.at("contentDigest").as_string(),
                     std::string("47DEQpj8HBSa-_TImW-5JCeuQeRkm5NMpJWZG3hSuFU"));
}

LAPILLI_TEST("答えが、この要求への許可のときだけ本人になる") {
    const delegation::DelegatedRequest request = own_loans();
    const auto caller = delegation::read_decision(decision(), request, kNow);
    LAPILLI_CHECK(caller && caller->user_id == "ann" && caller->display_name == "Ann");
    LAPILLI_CHECK(!caller->is_admin);

    for (const Json& wrong :
         {Json::object({{"allowed", "true"}}), Json::object({{"requestId", "request-2"}}),
          Json::object({{"sourceProject", "other"}}), Json::object({{"projectKey", "glab"}}),
          Json::object({{"risk", "read"}}), Json::object({{"accessToken", "x"}}),
          Json::object({{"expiresAt", "2026-10-14T09:00:00.000Z"}}),
          Json::object({{"expiresAt", "2026-10-14T09:00:31.000Z"}}),
          Json::object({{"user", Json::object({{"id", "ann"}})}}),
          Json::object({{"user", Json::object({{"id", " "},
                                               {"role", "general"},
                                               {"displayName", "Ann"},
                                               {"email", nullptr}})}})}) {
        Json answer = decision();
        for (const auto& [name, value] : wrong.members()) answer.set(name, value);
        LAPILLI_CHECK(!delegation::read_decision(answer, request, kNow));
    }
}
