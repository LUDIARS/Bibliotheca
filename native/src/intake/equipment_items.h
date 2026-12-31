// Domain: executive-equipment-import
#pragma once
// 機材の一覧の形。署名する側と取り込む側が、同じ検査を通す
#include "support/expected.h"

#include <portus/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace bibliotheca::intake {

struct EquipmentItem {
    std::string qr_code;
    std::string name;
    std::optional<std::string> spec;
};

// 1〜500 件。qr_code は BB- で始まり、重ならない。名前と仕様は、前後の空白を除く
[[nodiscard]] support::Expected<std::vector<EquipmentItem>> read_equipment_items(
    const portus::Json& value);
[[nodiscard]] portus::Json items_json(const std::vector<EquipmentItem>& items);

// "discord:<人>:<場所>:<発言>" の <人>。形が違えば nullopt
[[nodiscard]] std::optional<std::string> discord_author(const std::string& source);

} // namespace bibliotheca::intake
