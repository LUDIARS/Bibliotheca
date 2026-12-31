// Domain: site-bootstrap
#include "store/database.h"
#include "store/holdings.h"
#include "store/return_tokens.h"
#include "support/file_text.h"
#include "support/path_text.h"
#include "temp_folder.h"
#include "transfer/commands.h"

#include <lapilli/test/check.hpp>

#include <portus/crypto.hpp>
#include <portus/json.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace bibliotheca;
using portus::Json;

namespace {

std::string run(std::string_view name, const std::vector<std::string>& arguments,
                const std::filesystem::path& data_dir) {
    const std::vector<std::string_view> views(arguments.begin(), arguments.end());
    const auto done = transfer::run_transfer_command(name, views, data_dir);
    return done ? "ok" : done.error().message;
}

class Bundle {
public:
    explicit Bundle(std::filesystem::path path) : path_(std::move(path)) {}
    [[nodiscard]] std::vector<std::string> output() const {
        return {"--output", support::utf8_from_path(path_)};
    }
    [[nodiscard]] std::vector<std::string> input() const {
        const std::string text = support::read_file(path_).value();
        return {"--input", support::utf8_from_path(path_), "--sha256",
                portus::hex(portus::sha256(text))};
    }

private:
    std::filesystem::path path_;
};

} // namespace

LAPILLI_TEST("SPEC-BB-AWS-001: 台帳は残し、返却の QR は持ち込まず、上書きもしない") {
    const bibliotheca::testing::TempFolder folder;
    const std::filesystem::path source = folder.path() / "元";
    const std::filesystem::path target = folder.path() / "先";
    const Bundle bundle(folder.path() / "data.bundle");
    {
        lapilli::sqlite::Database database = store::open_database(source);
        database.exec("INSERT INTO equipment VALUES ('BB-TEST', 'カメラ', NULL, '2026', 'u')");
        (void)store::issue_return_token(database, "ann", std::nullopt, support::current_time());
        // 開いたままでも、書き終えたものは写しに入る
        LAPILLI_CHECK_EQ(run("data-export", bundle.output(), source), std::string("ok"));
    }
    LAPILLI_CHECK_EQ(run("data-export", bundle.output(), source),
                     std::string("Output file exists or cannot be written"));

    std::vector<std::string> wrong_hash = bundle.input();
    wrong_hash.back() = std::string(64, '0');
    LAPILLI_CHECK_EQ(run("data-import", wrong_hash, target), std::string("Hash mismatch"));
    LAPILLI_CHECK_EQ(run("data-import", bundle.input(), target), std::string("ok"));
    LAPILLI_CHECK_EQ(run("data-import", bundle.input(), target),
                     std::string("The destination database already exists or cannot be written"));

    lapilli::sqlite::Database restored = store::open_database(target);
    LAPILLI_CHECK(store::find_equipment(restored, "BB-TEST")->name == "カメラ");
    LAPILLI_CHECK_EQ(
        restored.prepare("SELECT count(*) FROM return_token")
            .first([](const lapilli::sqlite::Statement& row) { return row.column_int64(0); })
            .value(),
        std::int64_t{0});
}

LAPILLI_TEST("形の違う束は、何も書かずに断る") {
    const bibliotheca::testing::TempFolder folder;
    const std::filesystem::path target = folder.path() / "data";
    int number = 0;
    const auto refuse = [&](const std::string& text) {
        const std::filesystem::path path = folder.path() / std::to_string(++number);
        LAPILLI_CHECK(support::create_file(path, text));
        return run("data-import", Bundle(path).input(), target);
    };
    const auto envelope = [](const std::string& bytes) {
        return Json::object({{"service", "bibliotheca"},
                             {"version", 1},
                             {"sqlite", portus::base64_encode(bytes)}})
            .dump();
    };
    LAPILLI_CHECK_EQ(refuse("{"), std::string("Unsupported bundle"));
    LAPILLI_CHECK_EQ(refuse(R"({"service":"other","version":1,"sqlite":""})"),
                     std::string("Unsupported bundle"));
    LAPILLI_CHECK_EQ(refuse(envelope("text")), std::string("Invalid SQLite data"));
    LAPILLI_CHECK(refuse(envelope(std::string("SQLite format 3\0broken", 22)))
                      .starts_with("Invalid database"));
    {
        lapilli::sqlite::OpenOptions options;
        options.create = true;
        lapilli::sqlite::Database empty = lapilli::sqlite::Database::open(
            support::utf8_from_path(folder.path() / "empty.db"), options);
        empty.exec("CREATE TABLE loan (id INTEGER)");
    }
    LAPILLI_CHECK_EQ(refuse(envelope(support::read_file(folder.path() / "empty.db").value())),
                     std::string("Missing table: equipment"));
    LAPILLI_CHECK(!std::filesystem::exists(target));
    LAPILLI_CHECK_EQ(run("data-export", {"--output", "relative"}, target),
                     std::string("Absolute --output required"));
}
