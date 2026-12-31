// Domain: native-foundation
#include "temp_folder.h"

#include <atomic>
#include <random>
#include <string>
#include <system_error>

namespace bibliotheca::testing {
namespace {

std::string unique_name() {
    static std::atomic<unsigned> counter{0};
    static const unsigned long long seed = [] {
        std::random_device device;
        return (static_cast<unsigned long long>(device()) << 32U) ^ device();
    }();
    return "bibliotheca-test-" + std::to_string(seed) + "-" + std::to_string(counter.fetch_add(1));
}

} // namespace

TempFolder::TempFolder() : path_(std::filesystem::temp_directory_path() / unique_name()) {
    std::filesystem::create_directories(path_);
}

TempFolder::~TempFolder() {
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
}

} // namespace bibliotheca::testing
