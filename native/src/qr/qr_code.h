// Domain: screens
#pragma once
// QR コードを作る (ISO/IEC 18004)。誤り訂正は M。英数字だけなら英数字のまとまり、ほかは UTF-8
// のバイト列にする
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace bibliotheca::qr {

class QrCode {
public:
    QrCode(int size, std::vector<bool> modules) : size_(size), modules_(std::move(modules)) {}

    [[nodiscard]] int size() const { return size_; } // 1 辺のマスの数。余白は含まない
    [[nodiscard]] bool is_dark(int x, int y) const {
        return modules_[static_cast<std::size_t>(y) * static_cast<std::size_t>(size_) +
                        static_cast<std::size_t>(x)];
    }

private:
    int size_;
    std::vector<bool> modules_;
};

// いちばん小さい版で作る。長すぎて入らなければ nullopt (バイト列なら 2,331 バイトまで)
[[nodiscard]] std::optional<QrCode> encode(std::string_view text);

} // namespace bibliotheca::qr
