// GENESIS core: build identity implementation.

#include "genesis/core/version.hpp"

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

BuildInfo current_build_info() noexcept {
    return BuildInfo{
        GENESIS_COMPILER_ID,      GENESIS_COMPILER_VERSION, GENESIS_OPERATING_SYSTEM,
        GENESIS_TARGET_PROCESSOR, GENESIS_GIT_COMMIT,       GENESIS_BUILD_TYPE,
    };
}

} // namespace genesis::core
