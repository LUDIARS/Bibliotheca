// Domain: screens
#pragma once
// Corpus の案内 (/.well-known/corpus-service.json) の宣言から、同じ貸出の画面を描く。
//   使うのは form と list の部品だけ。ほかの種類の部品は描かない
#include <portus/json.hpp>
#include <portus/markup.hpp>

#include <functional>
#include <string_view>

namespace bibliotheca::screens {

struct PanelView {
    const portus::Json& manifest;
    bool is_admin = false;
    std::function<portus::Json(std::string_view data_id)> read; // 一覧の中身
};

[[nodiscard]] portus::markup::Html panel(const PanelView& view);

} // namespace bibliotheca::screens
