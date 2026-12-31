// Domain: site-bootstrap
#include "transfer/commands.h"

#include "store/database.h"
#include "support/command_options.h"
#include "support/file_text.h"
#include "support/path_text.h"
#include "transfer/work_folder.h"

#include <lapilli/sqlite.hpp>

#include <portus/crypto.hpp>
#include <portus/json.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <system_error>

namespace bibliotheca::transfer {
namespace {

using lapilli::sqlite::Database;
using lapilli::sqlite::Statement;
using portus::Json;
using support::CommandOptionView;
using support::Expected;

constexpr std::array<CommandOptionView, 1> kExportOptions{{{.name = "--output"}}};
constexpr std::array<CommandOptionView, 2> kImportOptions{
    {{.name = "--input"}, {.name = "--sha256"}}};
constexpr const char* kSnapshotFile = "snapshot.db";

// 書きかけの無い、1 つのファイルにまとまった写しを作る
std::optional<std::string> read_snapshot(const std::filesystem::path& ledger,
                                         const std::filesystem::path& snapshot) {
    lapilli::sqlite::OpenOptions options;
    options.read_only = true;
    Database database = Database::open(support::utf8_from_path(ledger), options);
    database.prepare("VACUUM INTO ?").bind_all(support::utf8_from_path(snapshot)).run();
    return support::read_file(snapshot);
}

Expected<std::string> export_data(std::span<const std::string_view> arguments,
                                  const std::filesystem::path& data_dir) {
    const auto options = support::read_options(arguments, kExportOptions);
    if (!options) return support::Unexpected(options.error());
    const std::filesystem::path output = support::path_from_utf8(options->front());
    if (!output.is_absolute()) return support::failure("Absolute --output required");
    const WorkFolder work;
    const std::optional<std::string> bytes =
        read_snapshot(data_dir / store::kDatabaseFile, work.path() / kSnapshotFile);
    if (!bytes) return support::failure("The snapshot is not readable");
    const Json bundle = Json::object(
        {{"service", "bibliotheca"}, {"version", 1}, {"sqlite", portus::base64_encode(*bytes)}});
    if (!support::create_file(output, bundle.dump()))
        return support::failure("Output file exists or cannot be written");
    return std::string();
}

bool is_lowercase_sha256(std::string_view text) {
    constexpr std::size_t kLength = 64;
    return text.size() == kLength && std::ranges::all_of(text, [](char c) {
               return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
           });
}

// 束を確かめて、中の DB のバイト列を返す
Expected<std::string> read_bundle(const std::filesystem::path& input, std::string_view sha256) {
    constexpr std::uintmax_t kLargestBundle = std::uintmax_t{128} * 1024 * 1024;
    constexpr std::string_view kMagic("SQLite format 3\0", 16);
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(input, error);
    if (error) return support::failure("Bundle is not readable");
    if (size > kLargestBundle) return support::failure("Bundle too large");
    const std::optional<std::string> text = support::read_file(input);
    if (!text) return support::failure("Bundle is not readable");
    if (portus::hex(portus::sha256(*text)) != sha256) return support::failure("Hash mismatch");
    try {
        const Json bundle = Json::parse(*text);
        if (bundle.at("service") != Json("bibliotheca") || bundle.at("version") != Json(1) ||
            !bundle.at("sqlite").is_string()) {
            return support::failure("Unsupported bundle");
        }
        std::string bytes = portus::base64_decode_lenient(bundle.at("sqlite").as_string());
        if (!bytes.starts_with(kMagic)) return support::failure("Invalid SQLite data");
        return bytes;
    } catch (const portus::JsonError&) {
        return support::failure("Unsupported bundle");
    }
}

// 壊れていないこと、要る表があることを確かめ、短い間だけの返却の QR を消す
std::optional<support::Error> prepare_snapshot(const std::filesystem::path& snapshot) {
    Database database = Database::open(support::utf8_from_path(snapshot));
    const std::string check = database.prepare("PRAGMA quick_check")
                                  .first([](const Statement& row) { return row.column_text(0); })
                                  .value_or("");
    if (check != "ok") return support::Error{.message = "Invalid database"};
    for (const char* const table : {"loan", "equipment", "item_meta_cache", "return_token"}) {
        const bool is_present =
            database.prepare("SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = ?")
                .bind_all(table)
                .first([](const Statement&) { return true; })
                .has_value();
        if (!is_present) return support::Error{.message = std::string("Missing table: ") + table};
    }
    database.exec(
        "DELETE FROM return_token; PRAGMA wal_checkpoint(TRUNCATE); "
        "PRAGMA journal_mode = DELETE;");
    return std::nullopt;
}

Expected<std::string> import_data(std::span<const std::string_view> arguments,
                                  const std::filesystem::path& data_dir) {
    const auto options = support::read_options(arguments, kImportOptions);
    if (!options) return support::Unexpected(options.error());
    const std::filesystem::path input = support::path_from_utf8(options->front());
    if (!input.is_absolute() || !is_lowercase_sha256(options->back()))
        return support::failure("Absolute --input and lowercase --sha256 required");
    const Expected<std::string> bytes = read_bundle(input, options->back());
    if (!bytes) return support::Unexpected(bytes.error());
    const WorkFolder work;
    const std::filesystem::path snapshot = work.path() / kSnapshotFile;
    if (!support::create_file(snapshot, *bytes))
        return support::failure("The snapshot cannot be written");
    try {
        if (const std::optional<support::Error> refused = prepare_snapshot(snapshot))
            return support::Unexpected(*refused);
    } catch (const lapilli::sqlite::Error& error) {
        return support::failure(std::string("Invalid database: ") + error.what());
    }
    const std::optional<std::string> prepared = support::read_file(snapshot);
    if (!prepared) return support::failure("The snapshot is not readable");
    std::filesystem::create_directories(data_dir);
    if (!support::create_file(data_dir / store::kDatabaseFile, *prepared))
        return support::failure("The destination database already exists or cannot be written");
    return std::string();
}

} // namespace

bool is_transfer_command(std::string_view name) {
    return name == "data-export" || name == "data-import";
}

Expected<std::string> run_transfer_command(std::string_view name,
                                           std::span<const std::string_view> arguments,
                                           const std::filesystem::path& data_dir) {
    return name == "data-export" ? export_data(arguments, data_dir)
                                 : import_data(arguments, data_dir);
}

} // namespace bibliotheca::transfer
