// Domain: executive-equipment-import
#include "intake/commands.h"
#include "intake/equipment_items.h"
#include "intake/importer.h"
#include "intake/signer.h"
#include "store/database.h"
#include "store/holdings.h"
#include "support/file_text.h"
#include "support/path_text.h"
#include "temp_folder.h"

#include <lapilli/test/check.hpp>

#include <portus/crypto.hpp>
#include <portus/event_loop.hpp>
#include <portus/http.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace bibliotheca;
using portus::Json;

namespace {

const std::string kCamera =
    R"([{"qr_code":"BB-CAMERA","name":" Camera ","spec":" ","使わない":1}])";

Json history(const Json& changes = Json::object()) {
    Json message = Json::object(
        {{"id", 42},
         {"author_type", "user"},
         {"content", "カメラを足して"},
         {"metadata",
          Json::object({{"inject_source", "discord:123:456:789"}, {"inject_is_cc", false}})}});
    for (const auto& [name, value] : changes.members()) message.set(name, value);
    return Json::object({{"messages", Json::array({message})}});
}

Json roster(const std::string& role) {
    return Json::object(
        {{"members", Json::array({Json::object({{"platform_user_id", "123"}, {"role", role}})})}});
}

intake::ReadEvidence evidence(const Json& messages, const std::string& role = "executive") {
    return [messages, role](const std::string& path) -> support::Expected<Json> {
        if (path == "/v1/sessions/example%20session/messages?after=41&limit=1") return messages;
        if (path == "/v1/staff?platform=discord") return roster(role);
        return support::failure("unexpected path " + path);
    };
}

struct Keys {
    portus::Ed25519PemPair pem = portus::ed25519_generate_pem();
    support::Ed25519Key signing = support::Ed25519Key::from_pem(pem.private_key).value();
};

support::Expected<Json> sign(const Keys& keys, const intake::ReadEvidence& read,
                             const std::string& items = kCamera) {
    return intake::sign_equipment_import(
        {.items = Json::parse(items), .session = "example session", .message_id = 42, .now = 1000},
        keys.signing, read);
}

} // namespace

LAPILLI_TEST("機材の一覧は、形の違うものと重なりを断る") {
    const auto items = intake::read_equipment_items(Json::parse(kCamera));
    LAPILLI_CHECK_EQ(intake::items_json(items.value()).dump(),
                     std::string(R"([{"qr_code":"BB-CAMERA","name":"Camera","spec":null}])"));
    for (const char* const wrong :
         {"[]", "{}", R"([{"qr_code":"bb-1","name":"x"}])", R"([{"qr_code":"BB-","name":"x"}])",
          R"([{"qr_code":"BB-1","name":" "}])", R"([{"qr_code":"BB-1","name":"x","spec":5}])",
          R"([{"qr_code":"BB-1","name":"x"},{"qr_code":"BB-1","name":"y"}])"}) {
        LAPILLI_CHECK(!intake::read_equipment_items(Json::parse(wrong)));
    }
    const std::string name(201, 'x');
    LAPILLI_CHECK(!intake::read_equipment_items(
        Json::array({Json::object({{"qr_code", "BB-1"}, {"name", name}})})));
}

LAPILLI_TEST("SPEC-BB-EXECUTIVE-IMPORT-001: 執行役員が書いた指示にだけ署名する") {
    const Keys keys;
    LAPILLI_CHECK(sign(keys, evidence(history())).has_value());
    LAPILLI_CHECK_EQ(sign(keys, evidence(history(), "manager")).error().message,
                     std::string("Instruction author is not an executive"));
    const auto metadata = [](const Json& source, const Json& is_cc) {
        return Json::object(
            {{"metadata", Json::object({{"inject_source", source}, {"inject_is_cc", is_cc}})}});
    };
    for (const Json& changes :
         {Json::object({{"author_type", "system"}}), Json::object({{"content", " "}}),
          Json::object({{"id", 41}}), metadata("discord:456/789", false),
          metadata("discord:123:456:789", true), metadata("discord:123:456:789", nullptr)}) {
        LAPILLI_CHECK_EQ(sign(keys, evidence(history(changes))).error().message,
                         std::string("Verified human Discord instruction required"));
    }
}

LAPILLI_TEST("署名、期限、二重の取り込み、重なる機材から台帳を守る") {
    const bibliotheca::testing::TempFolder folder;
    lapilli::sqlite::Database database = store::open_database(folder.path());
    const Keys keys;
    const Json bundle = sign(keys, evidence(history())).value();
    const auto import_at = [&](const Json& envelope, std::int64_t now) {
        return intake::import_equipment(database, envelope, keys.pem.public_key, now);
    };
    LAPILLI_CHECK(!import_at(bundle, 999));
    LAPILLI_CHECK(!import_at(bundle, 87'400));
    const auto first = import_at(bundle, 1001);
    LAPILLI_CHECK(first && first->count == 1 && !first->is_replay);
    LAPILLI_CHECK(import_at(bundle, 1002)->is_replay);

    Json forged = bundle;
    forged.set("signature", "AA==");
    LAPILLI_CHECK_EQ(import_at(forged, 1002).error().message, std::string("Invalid signature"));
    LAPILLI_CHECK(!intake::import_equipment(database, bundle, Keys().pem.public_key, 1002));
    LAPILLI_CHECK(!import_at(Json::object(), 1002));

    const Json conflicting =
        sign(keys, evidence(history()),
             R"([{"qr_code":"BB-NEW","name":"x"},{"qr_code":"BB-CAMERA","name":"y"}])")
            .value();
    LAPILLI_CHECK(!import_at(conflicting, 1002));
    const std::vector<store::Equipment> all = store::list_equipment(database);
    LAPILLI_CHECK_EQ(all.size(), std::size_t{1});
    LAPILLI_CHECK_EQ(all.front().name, std::string("Camera"));
    LAPILLI_CHECK_EQ(all.front().added_at, std::string("1970-01-01T00:16:41.000Z"));
}

LAPILLI_TEST("Concordia は、この端末のものだけを読む") {
    for (const char* const url : {"https://127.0.0.1", "http://cc.example.test",
                                  "http://u@localhost", "http://localhost/v1", "x"}) {
        LAPILLI_CHECK(!intake::local_concordia(url));
    }
    LAPILLI_CHECK(intake::local_concordia("http://[::1]:11111").has_value());
}

LAPILLI_TEST("コマンドは、鍵を環境変数から読み、一覧から台帳まで通す") {
    const bibliotheca::testing::TempFolder folder;
    portus::LoopThread loop;
    portus::HttpServerOptions concordia;
    concordia.routes.emplace_back("GET", "/v1/sessions/{id}/messages",
                                  [](portus::RequestContext&) { return portus::json(history()); });
    concordia.routes.emplace_back("GET", "/v1/staff", [](portus::RequestContext&) {
        return portus::json(roster("executive"));
    });
    portus::HttpServer server(loop.loop(), concordia);
    int port = 0;
    loop.loop().dispatch_sync([&] { port = server.listen(0); });

    const Keys keys;
    std::map<std::string, std::string> values{
        {"CONCORDIA_URL", "http://127.0.0.1:" + std::to_string(port)},
        {"BIBLIOTHECA_IMPORT_SIGNING_KEY", keys.pem.private_key},
        {"BIBLIOTHECA_IMPORT_PUBLIC_KEY", keys.pem.public_key},
        {"BIBLIOTHECA_DATA", support::utf8_from_path(folder.path() / "data")}};
    const auto run = [&values](std::string_view name, std::vector<std::string> arguments) {
        const std::vector<std::string_view> views(arguments.begin(), arguments.end());
        return intake::run_intake_command(name, views,
                                          [&values](const char* key) -> std::optional<std::string> {
                                              const auto found = values.find(key);
                                              if (found == values.end()) return std::nullopt;
                                              return found->second;
                                          });
    };
    const std::string list = support::utf8_from_path(folder.path() / "list.json");
    const std::string signed_list = support::utf8_from_path(folder.path() / "signed.json");
    LAPILLI_CHECK(support::create_file(folder.path() / "list.json", kCamera));
    const std::vector<std::string> signing{"--input",   list, "--output",  signed_list,
                                           "--session", "s",  "--message", "42"};
    LAPILLI_CHECK(run("equipment-sign", signing).has_value());
    LAPILLI_CHECK(!run("equipment-sign", signing)); // 前の結果を書き換えない

    LAPILLI_CHECK(!run("equipment-import", {"--input", signed_list})); // 台帳がまだ無い
    (void)store::open_database(folder.path() / "data");
    LAPILLI_CHECK_EQ(run("equipment-import", {"--input", signed_list}).value(),
                     std::string("{\"count\":1,\"replay\":false}\n"));
    LAPILLI_CHECK_EQ(run("equipment-import", {"--input", signed_list}).value(),
                     std::string("{\"count\":1,\"replay\":true}\n"));
    values.erase("BIBLIOTHECA_IMPORT_PUBLIC_KEY");
    LAPILLI_CHECK_EQ(
        run("equipment-import", {"--input", signed_list}).error().message,
        std::string("Missing required environment variable: BIBLIOTHECA_IMPORT_PUBLIC_KEY"));
    server.close();
}
