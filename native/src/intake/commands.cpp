// Domain: executive-equipment-import
#include "intake/commands.h"

#include "intake/importer.h"
#include "intake/signer.h"
#include "runtime/config.h"
#include "store/database.h"
#include "support/command_options.h"
#include "support/file_text.h"
#include "support/path_text.h"
#include "support/utc_time.h"

#include <portus/text.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <system_error>
#include <utility>
#include <vector>

namespace bibliotheca::intake {
namespace {

using portus::Json;
using support::CommandOptionView;
using support::Expected;

constexpr std::array<CommandOptionView, 4> kSignOptions{
    {{.name = "--input"}, {.name = "--output"}, {.name = "--session"}, {.name = "--message"}}};
constexpr std::array<CommandOptionView, 1> kImportOptions{{{.name = "--input"}}};

std::int64_t now_in_seconds() {
    return std::chrono::floor<std::chrono::seconds>(support::current_time())
        .time_since_epoch()
        .count();
}

Expected<Json> read_json_file(const std::string& name, std::uintmax_t largest) {
    const std::filesystem::path path = support::path_from_utf8(name);
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (error) return support::failure("Input file is not readable");
    if (size > largest) return support::failure("Input too large");
    const std::optional<std::string> text = support::read_file(path);
    if (!text) return support::failure("Input file is not readable");
    try {
        return Json::parse(portus::utf8_decode_lossy(*text, false));
    } catch (const portus::JsonError&) {
        return support::failure("Input file is not JSON");
    }
}

Expected<std::string> sign(std::span<const std::string_view> arguments,
                           const support::EnvironmentLookup& environment) {
    constexpr std::uintmax_t kLargestInput = 1'000'000;
    const auto options = support::read_options(arguments, kSignOptions);
    if (!options) return support::Unexpected(options.error());
    Expected<Json> items = read_json_file((*options)[0], kLargestInput);
    if (!items) return support::Unexpected(items.error());
    const Expected<std::string> concordia = runtime::require_env("CONCORDIA_URL", environment);
    if (!concordia) return support::Unexpected(concordia.error());
    const Expected<std::string> pem =
        runtime::require_env("BIBLIOTHECA_IMPORT_SIGNING_KEY", environment);
    if (!pem) return support::Unexpected(pem.error());
    const Expected<ReadEvidence> read = local_concordia(*concordia);
    if (!read) return support::Unexpected(read.error());
    const std::optional<support::Ed25519Key> key = support::Ed25519Key::from_pem(*pem);
    if (!key) return support::failure("Ed25519 signing key required");
    const Expected<Json> bundle = sign_equipment_import(
        {.items = std::move(items).value(),
         .session = (*options)[2],
         .message_id =
             portus::js_number((*options)[3]).value_or(std::numeric_limits<double>::quiet_NaN()),
         .now = now_in_seconds()},
        *key, *read);
    if (!bundle) return support::Unexpected(bundle.error());
    if (!support::create_file(support::path_from_utf8((*options)[1]), bundle->dump()))
        return support::failure("Output file exists or cannot be written");
    return std::string();
}

Expected<std::string> import(std::span<const std::string_view> arguments,
                             const support::EnvironmentLookup& environment) {
    constexpr std::uintmax_t kLargestInput = 3'000'000;
    const auto options = support::read_options(arguments, kImportOptions);
    if (!options) return support::Unexpected(options.error());
    const Expected<std::string> data = runtime::require_env("BIBLIOTHECA_DATA", environment);
    if (!data) return support::Unexpected(data.error());
    const std::filesystem::path data_dir = support::path_from_utf8(*data);
    if (!data_dir.is_absolute())
        return support::failure("Absolute primary service data directory required");
    const Expected<std::string> public_key =
        runtime::require_env("BIBLIOTHECA_IMPORT_PUBLIC_KEY", environment);
    if (!public_key) return support::Unexpected(public_key.error());
    const Expected<Json> envelope = read_json_file(options->front(), kLargestInput);
    if (!envelope) return support::Unexpected(envelope.error());
    // 台帳が無ければ作らずに断る (置き場所の間違いに気づけるように)
    if (!std::filesystem::exists(data_dir / store::kDatabaseFile))
        return support::failure("The ledger database does not exist");
    lapilli::sqlite::Database database = store::open_database(data_dir);
    const Expected<ImportResult> result =
        import_equipment(database, *envelope, *public_key, now_in_seconds());
    if (!result) return support::Unexpected(result.error());
    return Json::object({{"count", result->count}, {"replay", result->is_replay}}).dump() + "\n";
}

} // namespace

bool is_intake_command(std::string_view name) {
    return name == "equipment-sign" || name == "equipment-import";
}

Expected<std::string> run_intake_command(std::string_view name,
                                         std::span<const std::string_view> arguments,
                                         const support::EnvironmentLookup& environment) {
    return name == "equipment-sign" ? sign(arguments, environment) : import(arguments, environment);
}

} // namespace bibliotheca::intake
