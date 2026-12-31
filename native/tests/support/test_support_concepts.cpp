// Domain: native-foundation
#include "support/concepts.h"

#include <lapilli/test/check.hpp>

#include <memory>

using bibliotheca::support::Error;
using bibliotheca::support::ExpectedValue;

static_assert(ExpectedValue<int>);
static_assert(ExpectedValue<bool>);
static_assert(ExpectedValue<const char*>);
static_assert(ExpectedValue<std::unique_ptr<int>>);
static_assert(!ExpectedValue<int&>);
static_assert(!ExpectedValue<void>);
static_assert(!ExpectedValue<int[3]>);
static_assert(!ExpectedValue<Error>);

LAPILLI_TEST("条件はコンパイルのときに確かめる") { LAPILLI_CHECK(ExpectedValue<int>); }
