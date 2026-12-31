// Domain: native-foundation
#include "support/expected.h"

#include <lapilli/test/check.hpp>

#include <memory>
#include <string>

using bibliotheca::support::Expected;
using bibliotheca::support::failure;

LAPILLI_TEST("値か、理由のどちらかを持つ") {
    const Expected<int> value = 3;
    LAPILLI_CHECK(value.has_value());
    LAPILLI_CHECK(*value == 3);
    const Expected<int> none = failure("だめ");
    LAPILLI_CHECK(!none);
    LAPILLI_CHECK_EQ(std::string(none.error().message), std::string("だめ"));
}

LAPILLI_TEST("写せない値は、取り出して渡せる") {
    Expected<std::unique_ptr<int>> boxed = std::make_unique<int>(7);
    const std::unique_ptr<int> taken = std::move(boxed).value();
    LAPILLI_CHECK(taken && *taken == 7);
}
