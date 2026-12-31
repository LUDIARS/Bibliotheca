// Domain: service-runtime
#include "access/token_verifier.h"
#include "paseto_token.h"

#include <lapilli/test/check.hpp>

#include <string>

using namespace bibliotheca;
using portus::Json;

namespace {

portus::Headers headers(const std::string& name, const std::string& value) {
    portus::Headers list;
    list.add(name, value);
    return list;
}

} // namespace

LAPILLI_TEST("token は authorization か cookie から読む") {
    LAPILLI_CHECK(access::token_of(headers("authorization", "bEaRer  abc ")) == "abc");
    LAPILLI_CHECK(access::token_of(headers("cookie", "a=1; cernere_token=x%20y; b=2")) == "x y");
    LAPILLI_CHECK(!access::token_of(headers("cookie", "xcernere_token=1")));
    LAPILLI_CHECK(!access::token_of(headers("cookie", "cernere_token=%zz")));
    LAPILLI_CHECK(!access::token_of(headers("authorization", "Bearer ")));
    LAPILLI_CHECK(!access::token_of({}));
}

LAPILLI_TEST("Cernere が、このサービス宛に出した利用者の token だけを通す") {
    const bibliotheca::testing::TokenIssuer issuer;
    access::TokenVerifier verifier(bibliotheca::testing::TokenIssuer::kAudience, {"boss"});
    LAPILLI_CHECK(!verifier.verify(issuer.token("ann"))); // 鍵がまだ届いていない
    (void)verifier.keys().merge({issuer.public_key()});

    const auto ann = verifier.verify(issuer.token("ann"));
    LAPILLI_CHECK(ann && ann->user_id == "ann" && ann->display_name == "ann さん");
    LAPILLI_CHECK(!ann->is_admin && ann->role == "general");
    LAPILLI_CHECK(verifier.verify(issuer.token("boss"))->is_admin);
    const auto unnamed =
        verifier.verify(issuer.token("ann", Json::object({{"displayName", nullptr}})));
    LAPILLI_CHECK(unnamed && !unnamed->display_name);

    for (const Json& wrong :
         {Json::object({{"kind", "project"}}),
          Json::object({{"aud", "https://other.example.test"}}),
          Json::object({{"exp", "2020-01-01T00:00:00.000Z"}}), Json::object({{"sub", ""}})}) {
        LAPILLI_CHECK(!verifier.verify(issuer.token("ann", wrong)));
    }
    const bibliotheca::testing::TokenIssuer stranger;
    LAPILLI_CHECK(!verifier.verify(stranger.token("ann")));
}
