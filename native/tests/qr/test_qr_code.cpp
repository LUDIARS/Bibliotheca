// Domain: screens
#include "qr/codewords.h"
#include "qr/qr_code.h"

#include <lapilli/test/check.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace bibliotheca;

LAPILLI_TEST("文字列は、入るいちばん小さい版に詰める") {
    // JIS X 0510 と同じ詰め方。"HELLO WORLD" は英数字のまとまりで、版 1 に入る
    const std::vector<std::uint8_t> expected{32, 91,  11,  120, 209, 114, 220, 77,  67,
                                             64, 236, 17,  236, 17,  236, 17,  196, 35,
                                             39, 119, 235, 215, 231, 226, 93,  23};
    const auto hello = qr::make_codewords("HELLO WORLD");
    LAPILLI_CHECK_EQ(hello->version, 1);
    LAPILLI_CHECK(hello->bytes == expected);

    LAPILLI_CHECK_EQ(qr::make_codewords(std::string(20, 'A'))->version, 1);
    LAPILLI_CHECK_EQ(qr::make_codewords(std::string(21, 'A'))->version, 2);
    LAPILLI_CHECK_EQ(qr::make_codewords(std::string(14, 'a'))->version, 1);
    LAPILLI_CHECK_EQ(qr::make_codewords(std::string(15, 'a'))->version, 2);
    LAPILLI_CHECK_EQ(qr::make_codewords(std::string(32, 'a'))->version, 3);
    LAPILLI_CHECK_EQ(qr::make_codewords(std::string(2331, 'a'))->version, 40);
    LAPILLI_CHECK(!qr::encode(std::string(2332, 'a')));
}

LAPILLI_TEST("位置合わせの模様は、決まった座標に置く") {
    LAPILLI_CHECK(qr::alignment_positions(1).empty());
    LAPILLI_CHECK(qr::alignment_positions(2) == std::vector<int>({6, 18}));
    LAPILLI_CHECK(qr::alignment_positions(7) == std::vector<int>({6, 22, 38}));
    LAPILLI_CHECK(qr::alignment_positions(32) == std::vector<int>({6, 34, 60, 86, 112, 138}));
    LAPILLI_CHECK(qr::alignment_positions(40) == std::vector<int>({6, 30, 58, 86, 114, 142, 170}));
}

LAPILLI_TEST("角の目印と、1 つおきの線がある") {
    const auto code = qr::encode("BB-CAMERA-1");
    LAPILLI_CHECK_EQ(code->size(), 21);
    for (const auto& [x, y] : {std::pair{0, 0}, {14, 0}, {0, 14}}) {
        LAPILLI_CHECK(code->is_dark(x, y) && !code->is_dark(x + 1, y + 1));
        LAPILLI_CHECK(code->is_dark(x + 3, y + 3) && code->is_dark(x + 6, y + 6));
    }
    for (int i = 8; i < 13; ++i) LAPILLI_CHECK_EQ(code->is_dark(i, 6), i % 2 == 0);
}
