// Domain: screens
#pragma once
// QR コードに置くバイト列。版 (大きさ) を選び、文字列を詰め、誤り訂正の符号を足して並べる
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace bibliotheca::qr {

struct Codewords {
    int version = 0; // 1〜40
    std::vector<std::uint8_t> bytes;
};

[[nodiscard]] std::optional<Codewords> make_codewords(std::string_view text);

// 位置合わせの模様の中心の座標。版 1 には無い
[[nodiscard]] std::vector<int> alignment_positions(int version);

[[nodiscard]] constexpr int side_of(int version) {
    constexpr int kSmallest = 17;
    return version * 4 + kSmallest;
}

} // namespace bibliotheca::qr
