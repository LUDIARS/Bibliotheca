// Domain: screens
#pragma once
// 画面の外枠。中身は、Cernere の token を持ったブラウザが /screen/* から取る
#include "access/identity.h"

#include <portus/markup.hpp>

#include <string>

namespace bibliotheca::screens {

// login_url は Cernere のログインの入口。戻り先はブラウザ側で足す
[[nodiscard]] portus::markup::Html page(const std::string& login_url);
// 宣言 (Corpus の案内) だけから描く画面の外枠
[[nodiscard]] portus::markup::Html panel_page();
// QR ラベルの印刷の外枠
[[nodiscard]] portus::markup::Html labels_page();

// ログインしている人の、タブと 4 つの画面。管理は管理者にだけ出す
[[nodiscard]] portus::markup::Html shell(const access::Identity& caller);

} // namespace bibliotheca::screens
