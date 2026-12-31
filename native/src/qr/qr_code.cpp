// Domain: screens
#include "qr/qr_code.h"

#include "qr/codewords.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>

namespace bibliotheca::qr {
namespace {

constexpr int kMasks = 8;

// マスを置いていく盤。目印のマスには、中身を置かず、反転もしない
class Board {
public:
    explicit Board(int version)
        : version_(version), size_(side_of(version)), dark_(area(), false), fixed_(area(), false) {
        draw_patterns();
    }

    void place(const std::vector<std::uint8_t>& bytes);
    void apply_mask(int mask);
    void draw_format(int mask);
    [[nodiscard]] int penalty() const;
    [[nodiscard]] QrCode finish() const { return {size_, dark_}; }

private:
    [[nodiscard]] std::size_t area() const {
        return static_cast<std::size_t>(size_) * static_cast<std::size_t>(size_);
    }
    [[nodiscard]] std::size_t index(int x, int y) const {
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(size_) +
               static_cast<std::size_t>(x);
    }
    void fix(int x, int y, bool is_dark) {
        dark_[index(x, y)] = is_dark;
        fixed_[index(x, y)] = true;
    }
    void draw_patterns();
    void draw_finder(int center_x, int center_y);
    void draw_alignment(int center_x, int center_y);
    void draw_version();
    [[nodiscard]] int line_penalty(bool is_vertical) const;
    [[nodiscard]] int block_penalty() const;
    [[nodiscard]] int balance_penalty() const;

    int version_;
    int size_;
    std::vector<bool> dark_;
    std::vector<bool> fixed_;
};

bool bit(unsigned value, int position) {
    return ((value >> static_cast<unsigned>(position)) & 1U) != 0;
}

void Board::draw_patterns() {
    for (int i = 0; i < size_; ++i) {
        fix(6, i, i % 2 == 0);
        fix(i, 6, i % 2 == 0);
    }
    draw_finder(3, 3);
    draw_finder(size_ - 4, 3);
    draw_finder(3, size_ - 4);
    const std::vector<int> centers = alignment_positions(version_);
    for (const int x : centers) {
        for (const int y : centers) {
            const bool is_finder = (x == 6 && y == 6) || (x == 6 && y == centers.back()) ||
                                   (x == centers.back() && y == 6);
            if (!is_finder) draw_alignment(x, y);
        }
    }
    draw_format(0); // 置き場所を取っておく。値は後で書き直す
    draw_version();
}

void Board::draw_finder(int center_x, int center_y) {
    for (int dy = -4; dy <= 4; ++dy) {
        for (int dx = -4; dx <= 4; ++dx) {
            const int x = center_x + dx;
            const int y = center_y + dy;
            const int distance = std::max(std::abs(dx), std::abs(dy));
            if (x >= 0 && x < size_ && y >= 0 && y < size_)
                fix(x, y, distance != 2 && distance != 4);
        }
    }
}

void Board::draw_alignment(int center_x, int center_y) {
    for (int dy = -2; dy <= 2; ++dy)
        for (int dx = -2; dx <= 2; ++dx)
            fix(center_x + dx, center_y + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
}

// 誤り訂正の水準 (M = 00) と、反転の番号
void Board::draw_format(int mask) {
    const auto data = static_cast<unsigned>(mask);
    unsigned remainder = data;
    for (int i = 0; i < 10; ++i) remainder = (remainder << 1U) ^ ((remainder >> 9U) * 0x537U);
    const unsigned bits = ((data << 10U) | remainder) ^ 0x5412U;
    for (int i = 0; i <= 5; ++i) fix(8, i, bit(bits, i));
    fix(8, 7, bit(bits, 6));
    fix(8, 8, bit(bits, 7));
    fix(7, 8, bit(bits, 8));
    for (int i = 9; i < 15; ++i) fix(14 - i, 8, bit(bits, i));
    for (int i = 0; i < 8; ++i) fix(size_ - 1 - i, 8, bit(bits, i));
    for (int i = 8; i < 15; ++i) fix(8, size_ - 15 + i, bit(bits, i));
    fix(8, size_ - 8, true);
}

void Board::draw_version() {
    if (version_ < 7) return;
    const auto data = static_cast<unsigned>(version_);
    unsigned remainder = data;
    for (int i = 0; i < 12; ++i) remainder = (remainder << 1U) ^ ((remainder >> 11U) * 0x1F25U);
    const unsigned bits = (data << 12U) | remainder;
    for (int i = 0; i < 18; ++i) {
        const int far = size_ - 11 + i % 3;
        fix(far, i / 3, bit(bits, i));
        fix(i / 3, far, bit(bits, i));
    }
}

// 右下から 2 列ずつ、上下に折り返しながら置く。縦の目印の列 (6) は飛ばす
void Board::place(const std::vector<std::uint8_t>& bytes) {
    std::size_t next = 0;
    for (int right = size_ - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        const bool is_upward = ((right + 1) & 2) == 0;
        for (int step = 0; step < size_; ++step) {
            const int y = is_upward ? size_ - 1 - step : step;
            for (int x = right; x >= right - 1; --x) {
                if (fixed_[index(x, y)] || next >= bytes.size() * 8) continue;
                dark_[index(x, y)] = bit(bytes[next / 8], 7 - static_cast<int>(next % 8));
                ++next;
            }
        }
    }
}

bool is_flipped(int mask, int x, int y) {
    switch (mask) {
        case 0: return (x + y) % 2 == 0;
        case 1: return y % 2 == 0;
        case 2: return x % 3 == 0;
        case 3: return (x + y) % 3 == 0;
        case 4: return (x / 3 + y / 2) % 2 == 0;
        case 5: return x * y % 2 + x * y % 3 == 0;
        case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
        default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

void Board::apply_mask(int mask) {
    for (int y = 0; y < size_; ++y)
        for (int x = 0; x < size_; ++x)
            if (!fixed_[index(x, y)] && is_flipped(mask, x, y)) dark_[index(x, y)].flip();
}

// 同じ色の続きと、角の目印に似た並び (1:1:3:1:1 の横に、白が 4 つ)
int Board::line_penalty(bool is_vertical) const {
    constexpr unsigned kFinderBefore = 0b00001011101;
    constexpr unsigned kFinderAfter = 0b10111010000;
    constexpr unsigned kWindow = 0x7FF;
    constexpr int kFinderPenalty = 40;
    int total = 0;
    for (int line = 0; line < size_; ++line) {
        int run = 0;
        bool last = false;
        unsigned window = 0;
        for (int i = 0; i < size_; ++i) {
            const bool is_dark = is_vertical ? dark_[index(line, i)] : dark_[index(i, line)];
            run = i > 0 && is_dark == last ? run + 1 : 1;
            last = is_dark;
            if (run == 5) total += 3;
            if (run > 5) ++total;
            window = ((window << 1U) | (is_dark ? 1U : 0U)) & kWindow;
            if (i >= 10 && (window == kFinderBefore || window == kFinderAfter))
                total += kFinderPenalty;
        }
    }
    return total;
}

int Board::block_penalty() const {
    int total = 0;
    for (int y = 0; y + 1 < size_; ++y) {
        for (int x = 0; x + 1 < size_; ++x) {
            const bool is_dark = dark_[index(x, y)];
            if (is_dark == dark_[index(x + 1, y)] && is_dark == dark_[index(x, y + 1)] &&
                is_dark == dark_[index(x + 1, y + 1)]) {
                total += 3;
            }
        }
    }
    return total;
}

int Board::balance_penalty() const {
    const auto dark = static_cast<double>(std::ranges::count(dark_, true));
    const double percent = dark * 100 / static_cast<double>(dark_.size());
    return static_cast<int>(std::abs(percent - 50) / 5) * 10;
}

int Board::penalty() const {
    return line_penalty(false) + line_penalty(true) + block_penalty() + balance_penalty();
}

} // namespace

std::optional<QrCode> encode(std::string_view text) {
    const std::optional<Codewords> codewords = make_codewords(text);
    if (!codewords) return std::nullopt;
    Board board(codewords->version);
    board.place(codewords->bytes);
    int best = 0;
    int lowest = (std::numeric_limits<int>::max)();
    for (int mask = 0; mask < kMasks; ++mask) {
        board.apply_mask(mask);
        board.draw_format(mask);
        if (const int penalty = board.penalty(); penalty < lowest) {
            lowest = penalty;
            best = mask;
        }
        board.apply_mask(mask); // もう一度かけると元に戻る
    }
    board.apply_mask(best);
    board.draw_format(best);
    return board.finish();
}

} // namespace bibliotheca::qr
