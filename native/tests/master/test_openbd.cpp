// Domain: holdings
#include "master/openbd.h"

#include <lapilli/test/check.hpp>

#include <string>

using namespace bibliotheca;

LAPILLI_TEST("控えの鍵は、数字と X と空白だけ") {
    LAPILLI_CHECK_EQ(master::book_key("978-4-00-000000-X"), std::string("978400000000X"));
    LAPILLI_CHECK_EQ(master::book_key("978 4"), std::string("978 4"));
    LAPILLI_CHECK_EQ(master::book_key("本"), std::string());
}

LAPILLI_TEST("OpenBD の答えから、無い項目は null で書誌を作る") {
    const auto book = master::read_openbd_answer(
        R"([{"summary":{"isbn":"9784000000000","title":"題","author":"著"}}])", "1");
    LAPILLI_CHECK(book.has_value());
    LAPILLI_CHECK_EQ(
        book->json.dump(),
        std::string(
            R"({"isbn":"9784000000000","title":"題","author":"著","publisher":null,"cover":null})"));
    const auto bare = master::read_openbd_answer(R"([{"summary":{}}])", "123");
    LAPILLI_CHECK(bare && bare->isbn() == "123" && bare->title() == "(no title)");
}

LAPILLI_TEST("載っていない本と、形の違う答えは、見つからない") {
    for (const char* const body :
         {"[null]", "[]", "{}", "null", "<html>", R"([{"x":1}])", R"([{"summary":{"title":5}}])"}) {
        LAPILLI_CHECK(!master::read_openbd_answer(body, "123"));
    }
}
