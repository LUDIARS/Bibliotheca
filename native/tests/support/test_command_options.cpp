// Domain: native-foundation
#include "support/command_options.h"
#include "support/file_text.h"
#include "temp_folder.h"

#include <lapilli/test/check.hpp>

#include <array>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

using namespace bibliotheca;

namespace {

constexpr std::array<support::CommandOptionView, 2> kOptions{
    {{.name = "--in"}, {.name = "--out", .is_required = false}}};

std::string read(const std::vector<std::string_view>& arguments) {
    const auto values = support::read_options(arguments, kOptions);
    return values ? values->front() + "|" + values->back() : values.error().message;
}

} // namespace

LAPILLI_TEST("引数の順によらず、決めた順に返す") {
    LAPILLI_CHECK_EQ(std::string(read({"--out", "b", "--in", "a"})), std::string("a|b"));
    LAPILLI_CHECK_EQ(std::string(read({"--in", "a"})), std::string("a|"));
}

LAPILLI_TEST("足りない、2 回ある、知らない引数は、使い方を返す") {
    const std::string usage = "expected arguments: --in [--out]";
    LAPILLI_CHECK_EQ(std::string(read({})), std::string(usage));
    LAPILLI_CHECK_EQ(std::string(read({"--in"})), std::string(usage));
    LAPILLI_CHECK_EQ(std::string(read({"--in", ""})), std::string(usage));
    LAPILLI_CHECK_EQ(std::string(read({"--in", "a", "--in", "b"})), std::string(usage));
    LAPILLI_CHECK_EQ(std::string(read({"--in", "a", "--other", "b"})), std::string(usage));
}

LAPILLI_TEST("作るときは重ねず、入れ替えるときは前の中身を残さない") {
    const bibliotheca::testing::TempFolder folder;
    const std::filesystem::path file = folder.path() / "a.txt";
    LAPILLI_CHECK(support::create_file(file, "1"));
    LAPILLI_CHECK(!support::create_file(file, "2"));
    LAPILLI_CHECK_EQ(std::string(support::read_file(file).value_or("")), std::string("1"));
    LAPILLI_CHECK(support::replace_file(file, "3"));
    LAPILLI_CHECK_EQ(std::string(support::read_file(file).value_or("")), std::string("3"));
    LAPILLI_CHECK(!support::replace_file(folder.path() / "none" / "b.txt", "4"));
    LAPILLI_CHECK(std::distance(std::filesystem::directory_iterator(folder.path()), {}) == 1);
}
