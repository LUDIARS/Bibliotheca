// Domain: screens
#include "qr/codewords.h"

#include <algorithm>
#include <array>
#include <span>
#include <string>

namespace bibliotheca::qr {
namespace {

constexpr int kVersions = 40;
constexpr std::size_t kByteBits = 8;

// 誤り訂正 M の、かたまりの数と、1 つのかたまりの誤り訂正の符号の長さ (版 1 から)
constexpr std::array<int, kVersions> kBlocks{1,  1,  1,  2,  2,  4,  4,  4,  5,  5,  5,  8,  9,  9,
                                             10, 10, 11, 13, 14, 16, 17, 17, 18, 20, 21, 23, 25, 26,
                                             28, 29, 31, 33, 35, 37, 38, 40, 43, 45, 47, 49};
constexpr std::array<int, kVersions> kCheckLengths{
    10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26,
    26, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28};

struct Layout {
    int version = 0;
    std::size_t blocks = 0;
    std::size_t check_length = 0;
    std::size_t total = 0; // 誤り訂正を含む、全部の長さ
    [[nodiscard]] std::size_t data_length() const { return total - blocks * check_length; }
};

// 目印と版の情報を除いた、中身を置けるマスの数
int data_modules(int version) {
    int modules = (16 * version + 128) * version + 64;
    if (version >= 2) {
        const int alignments = version / 7 + 2;
        modules -= (25 * alignments - 10) * alignments - 55;
        if (version >= 7) modules -= 36;
    }
    return modules;
}

Layout layout_of(int version) {
    const auto index = static_cast<std::size_t>(version - 1);
    return {.version = version,
            .blocks = static_cast<std::size_t>(kBlocks.at(index)),
            .check_length = static_cast<std::size_t>(kCheckLengths.at(index)),
            .total = static_cast<std::size_t>(data_modules(version)) / kByteBits};
}

class BitWriter {
public:
    void append(unsigned value, std::size_t length) {
        while (length > 0) {
            --length;
            bits_.push_back(((value >> length) & 1U) != 0);
        }
    }
    [[nodiscard]] std::size_t size() const { return bits_.size(); }
    [[nodiscard]] std::vector<std::uint8_t> bytes() const {
        std::vector<std::uint8_t> bytes((bits_.size() + kByteBits - 1) / kByteBits, 0);
        for (std::size_t i = 0; i < bits_.size(); ++i) {
            if (bits_[i])
                bytes[i / kByteBits] |= static_cast<std::uint8_t>(0x80U >> (i % kByteBits));
        }
        return bytes;
    }

private:
    std::vector<bool> bits_;
};

constexpr std::string_view kAlphanumeric = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";

bool is_alphanumeric(std::string_view text) {
    return std::ranges::all_of(text, [](char c) { return kAlphanumeric.contains(c); });
}

std::size_t length_bits(int version, bool is_compact) {
    if (is_compact) return version < 10 ? 9 : version < 27 ? 11 : 13;
    return version < 10 ? 8 : 16;
}

std::size_t body_bits(std::string_view text, bool is_compact) {
    return is_compact ? text.size() / 2 * 11 + text.size() % 2 * 6 : text.size() * kByteBits;
}

BitWriter write_text(std::string_view text, int version, bool is_compact) {
    constexpr unsigned kCompactMode = 0b0010;
    constexpr unsigned kByteMode = 0b0100;
    BitWriter bits;
    bits.append(is_compact ? kCompactMode : kByteMode, 4);
    bits.append(static_cast<unsigned>(text.size()), length_bits(version, is_compact));
    if (!is_compact) {
        for (const char c : text) bits.append(static_cast<unsigned char>(c), kByteBits);
        return bits;
    }
    const auto value_of = [](char c) { return static_cast<unsigned>(kAlphanumeric.find(c)); };
    for (std::size_t i = 0; i + 1 < text.size(); i += 2)
        bits.append(value_of(text[i]) * 45 + value_of(text[i + 1]), 11);
    if (text.size() % 2 != 0) bits.append(value_of(text.back()), 6);
    return bits;
}

// 終わりの印と、余りを埋める決まった並びを足す
std::vector<std::uint8_t> pad(BitWriter bits, std::size_t data_length) {
    const std::size_t room = data_length * kByteBits - bits.size();
    bits.append(0, std::min<std::size_t>(room, 4));
    std::vector<std::uint8_t> bytes = bits.bytes();
    for (std::uint8_t filler = 0xEC; bytes.size() < data_length; filler ^= 0xEC ^ 0x11)
        bytes.push_back(filler);
    return bytes;
}

// 有限体 GF(256) の掛け算 (x^8 + x^4 + x^3 + x^2 + 1)
std::uint8_t multiply(std::uint8_t a, std::uint8_t b) {
    unsigned product = 0;
    for (int bit = 7; bit >= 0; --bit) {
        product = (product << 1U) ^ ((product >> 7U) * 0x11DU);
        product ^= ((static_cast<unsigned>(b) >> static_cast<unsigned>(bit)) & 1U) * a;
    }
    return static_cast<std::uint8_t>(product);
}

// 誤り訂正の符号を作る式の係数。最高次の 1 は省く
std::vector<std::uint8_t> generator(std::size_t degree) {
    std::vector<std::uint8_t> coefficients(degree, 0);
    coefficients.back() = 1;
    std::uint8_t root = 1;
    for (std::size_t i = 0; i < degree; ++i) {
        for (std::size_t j = 0; j < degree; ++j) {
            coefficients[j] = multiply(coefficients[j], root);
            if (j + 1 < degree) coefficients[j] ^= coefficients[j + 1];
        }
        root = multiply(root, 2);
    }
    return coefficients;
}

std::vector<std::uint8_t> check_bytes(std::span<const std::uint8_t> data,
                                      const std::vector<std::uint8_t>& coefficients) {
    std::vector<std::uint8_t> remainder(coefficients.size(), 0);
    for (const std::uint8_t byte : data) {
        const auto factor = static_cast<std::uint8_t>(byte ^ remainder.front());
        remainder.erase(remainder.begin());
        remainder.push_back(0);
        for (std::size_t i = 0; i < remainder.size(); ++i)
            remainder[i] ^= multiply(coefficients[i], factor);
    }
    return remainder;
}

// かたまりに分けて符号を足し、1 バイトずつ順に取り出して並べる
std::vector<std::uint8_t> interleave(const std::vector<std::uint8_t>& data, const Layout& layout) {
    const std::size_t short_length = data.size() / layout.blocks;
    const std::size_t short_blocks = layout.blocks - data.size() % layout.blocks;
    const std::vector<std::uint8_t> coefficients = generator(layout.check_length);
    std::vector<std::span<const std::uint8_t>> parts;
    std::vector<std::vector<std::uint8_t>> checks;
    std::size_t offset = 0;
    for (std::size_t block = 0; block < layout.blocks; ++block) {
        const std::size_t length = short_length + (block < short_blocks ? 0 : 1);
        parts.push_back(std::span(data).subspan(offset, length));
        checks.push_back(check_bytes(parts.back(), coefficients));
        offset += length;
    }
    std::vector<std::uint8_t> bytes;
    bytes.reserve(layout.total);
    for (std::size_t i = 0; i <= short_length; ++i)
        for (const std::span<const std::uint8_t> part : parts)
            if (i < part.size()) bytes.push_back(part[i]);
    for (std::size_t i = 0; i < layout.check_length; ++i)
        for (const std::vector<std::uint8_t>& check : checks) bytes.push_back(check[i]);
    return bytes;
}

} // namespace

std::optional<Codewords> make_codewords(std::string_view text) {
    const bool is_compact = !text.empty() && is_alphanumeric(text);
    for (int version = 1; version <= kVersions; ++version) {
        const Layout layout = layout_of(version);
        const std::size_t needed =
            4 + length_bits(version, is_compact) + body_bits(text, is_compact);
        if (needed > layout.data_length() * kByteBits) continue;
        const std::vector<std::uint8_t> data =
            pad(write_text(text, version, is_compact), layout.data_length());
        return Codewords{.version = version, .bytes = interleave(data, layout)};
    }
    return std::nullopt;
}

std::vector<int> alignment_positions(int version) {
    if (version == 1) return {};
    const int count = version / 7 + 2;
    const int step = (version * 8 + count * 3 + 5) / (count * 4 - 4) * 2;
    std::vector<int> positions{6};
    for (int i = count - 2; i >= 0; --i) positions.push_back(side_of(version) - 7 - i * step);
    return positions;
}

} // namespace bibliotheca::qr
