// GENESIS core: build identity implementation.

#include "genesis/core/version.hpp"

#include <cstddef>
#include <fstream>
#include <string>
#include <string_view>

#ifndef GENESIS_COMPILER_ID
#define GENESIS_COMPILER_ID "unknown"
#endif
#ifndef GENESIS_COMPILER_VERSION
#define GENESIS_COMPILER_VERSION "unknown"
#endif
#ifndef GENESIS_OPERATING_SYSTEM
#define GENESIS_OPERATING_SYSTEM "unknown"
#endif
#ifndef GENESIS_TARGET_PROCESSOR
#define GENESIS_TARGET_PROCESSOR "unknown"
#endif
#ifndef GENESIS_GIT_COMMIT
#define GENESIS_GIT_COMMIT "unknown"
#endif
#ifndef GENESIS_BUILD_TYPE
#define GENESIS_BUILD_TYPE "unknown"
#endif

namespace genesis::core {
namespace {

// The key of the processor model entry in the kernel processor
// information file, and the colon that separates it from the value.
constexpr std::string_view PROCESSOR_MODEL_KEY = "model name";

} // namespace

BuildInfo current_build_info() noexcept {
    return BuildInfo{
        GENESIS_COMPILER_ID,      GENESIS_COMPILER_VERSION, GENESIS_OPERATING_SYSTEM,
        GENESIS_TARGET_PROCESSOR, GENESIS_GIT_COMMIT,       GENESIS_BUILD_TYPE,
    };
}

std::string cpu_model() {
    // Linux exposes the model of the executing processor as the first
    // "model name" entry of the kernel processor information file. On
    // every other operating system the standard library offers no way to
    // read it, and the empty string records the gap explicitly.
#ifdef __linux__
    std::ifstream info{"/proc/cpuinfo"};
    std::string line;
    while (std::getline(info, line)) {
        if (!line.starts_with(PROCESSOR_MODEL_KEY)) {
            continue;
        }
        const std::size_t separator = line.find(':');
        if (separator == std::string::npos) {
            return {};
        }
        std::string_view model = std::string_view{line}.substr(separator + 1);
        while (!model.empty() && model.front() == ' ') {
            model.remove_prefix(1);
        }
        return std::string{model};
    }
    return {};
#else
    return {};
#endif
}

} // namespace genesis::core
