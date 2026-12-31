// Domain: executive-equipment-import
#include "intake/equipment_items.h"

#include <portus/text.hpp>
#include <portus/util.hpp>

#include <algorithm>
#include <set>
#include <string_view>
#include <utility>

namespace bibliotheca::intake {
namespace {

using portus::Json;

// /^BB-[A-Z0-9_-]{1,80}$/
bool is_equipment_code(std::string_view text) {
    constexpr std::string_view kPrefix = "BB-";
    constexpr std::size_t kLongest = 80;
    if (!text.starts_with(kPrefix)) return false;
    text.remove_prefix(kPrefix.size());
    return !text.empty() && text.size() <= kLongest && std::ranges::all_of(text, [](char c) {
        return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

std::optional<EquipmentItem> read_item(const Json& value) {
    constexpr std::size_t kLongestName = 200;
    constexpr std::size_t kLongestSpec = 2000;
    const std::string& code = value.at("qr_code").as_string();
    const std::string& name = value.at("name").as_string();
    const Json& spec = value.at("spec");
    if (!is_equipment_code(code) || portus::ecma_trim(name).empty() ||
        portus::utf16_length(name) > kLongestName || (!spec.is_null() && !spec.is_string()) ||
        portus::utf16_length(spec.as_string()) > kLongestSpec) {
        return std::nullopt;
    }
    const std::string_view trimmed_spec = portus::ecma_trim(spec.as_string());
    return EquipmentItem{
        .qr_code = code,
        .name = std::string(portus::ecma_trim(name)),
        .spec = trimmed_spec.empty() ? std::nullopt : std::optional<std::string>(trimmed_spec)};
}

} // namespace

support::Expected<std::vector<EquipmentItem>> read_equipment_items(const Json& value) {
    constexpr std::size_t kMostItems = 500;
    if (value.items().empty() || value.items().size() > kMostItems)
        return support::failure("Expected 1..500 items");
    std::set<std::string> seen;
    std::vector<EquipmentItem> items;
    for (const Json& row : value.items()) {
        std::optional<EquipmentItem> item = read_item(row);
        if (!item || !seen.insert(item->qr_code).second)
            return support::failure("Invalid or duplicate equipment item");
        items.push_back(*std::move(item));
    }
    return items;
}

Json items_json(const std::vector<EquipmentItem>& items) {
    Json list = Json::array();
    for (const EquipmentItem& item : items) {
        list.push_back(Json::object({{"qr_code", item.qr_code},
                                     {"name", item.name},
                                     {"spec", item.spec ? Json(*item.spec) : Json()}}));
    }
    return list;
}

std::optional<std::string> discord_author(const std::string& source) {
    constexpr std::size_t kParts = 4;
    const std::vector<std::string> parts = portus::split(source, ':');
    if (parts.size() != kParts || parts.front() != "discord") return std::nullopt;
    const bool are_numbers =
        std::all_of(parts.begin() + 1, parts.end(), [](const std::string& part) {
            return !part.empty() &&
                   std::ranges::all_of(part, [](char c) { return c >= '0' && c <= '9'; });
        });
    return are_numbers ? std::optional(parts[1]) : std::nullopt;
}

} // namespace bibliotheca::intake
