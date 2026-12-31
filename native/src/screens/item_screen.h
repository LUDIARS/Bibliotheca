// Domain: screens
#pragma once
// 本と機材の部品: 照会の結果、機材の一覧、QR ラベル
#include "store/holdings.h"

#include <portus/json.hpp>
#include <portus/markup.hpp>

#include <string_view>
#include <vector>

namespace bibliotheca::screens {

// book は OpenBD の書誌 (master::BookMeta の JSON)
[[nodiscard]] portus::markup::Html book_found(const portus::Json& book);
[[nodiscard]] portus::markup::Html equipment_found(const store::Equipment& equipment);

[[nodiscard]] portus::markup::Html equipment_list(const std::vector<store::Equipment>& items);

// QR コードの SVG。長すぎて作れなければ、その旨の文
[[nodiscard]] portus::markup::Html qr_image(std::string_view text);
// A4 に並べて印刷する、QR と名前のラベル
[[nodiscard]] portus::markup::Html labels(const std::vector<store::Equipment>& items);

// books/bulk の答え ({ok, total, results}) を読みやすくしたもの
[[nodiscard]] portus::markup::Html bulk_result(const portus::Json& answer);

} // namespace bibliotheca::screens
