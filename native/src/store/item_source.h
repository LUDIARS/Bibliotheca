// Domain: holdings
#pragma once
// 貸し出す物の種類。DB と応答では "book" / "equipment"
#include <cstdint>
#include <optional>
#include <string_view>

namespace bibliotheca::store {

enum class ItemSource : std::uint8_t { Book, Equipment };

[[nodiscard]] constexpr std::string_view source_name(ItemSource source) {
    return source == ItemSource::Book ? "book" : "equipment";
}

[[nodiscard]] constexpr std::optional<ItemSource> source_from_name(std::string_view name) {
    if (name == "book") return ItemSource::Book;
    if (name == "equipment") return ItemSource::Equipment;
    return std::nullopt;
}

} // namespace bibliotheca::store
