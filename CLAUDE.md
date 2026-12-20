# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

kis is a C++20 game engine with a Vulkan renderer that runs on Apple platforms through MoltenVK. Thin Swift apps (macOS, iOS, and a macOS editor) host a `CAMetalLayer` and call into the C++ engine through a C API.

## Build and test

Everything builds through `kis.xcodeproj`; there is no CMake or Makefile for the project's own code. List targets and schemes with:

```bash
xcodebuild -list -project kis.xcodeproj
```

Build a scheme (for example `kisTest`, `kisEditor`, `kis macOS`, `kisCore_macOS`):

```bash
xcodebuild -project kis.xcodeproj -scheme kisTest -configuration Debug build
```

Run the unit tests: `kisTest` is a command-line executable, not an XCTest bundle. Build it, then run the produced binary:

```bash
"$(xcodebuild -project kis.xcodeproj -scheme kisTest -configuration Debug -showBuildSettings | awk '/ BUILT_PRODUCTS_DIR =/{print $3}')/kisTest"
```

- Tests use the bundled UnitCpp header (`kisTest/UnitCpp/UnitCpp.h`): `TEST(Group, Name) { TEST_EQUAL(...); TEST_TRUE(...); }`.
- `kisTest/main.cpp` runs every test. To run one group, temporarily change it to `run_tests("Group")`.
- **A new test `.cpp` must also be added to the `kisTest` target in `kis.xcodeproj/project.pbxproj`**, or it is not compiled.
- A failing `KIS_ASSERT` raises `SIGTRAP`, so under a debugger it stops there and outside one it crashes the test run.

Shaders: GLSL sources are compiled to SPIR-V by hand with `glslc`, and the `.spv` files are committed:

```bash
cd data/triangle && ./compile.sh
```

## Architecture

Modules each have their own library target per platform (`_macOS` / `_iOS`), with headers in `src/public/<Module>/` and implementation in `src/private/`. Includes are written as `<kisCore/kisX.h>`, resolved through each target's `HEADER_SEARCH_PATHS`.

Layering, from the bottom up:

- **kisCore**: logging, asserts, memory, file IO, hashing, time, math, and fixed-capacity containers (`kisFixedArray`, `kisFixedHashMap`, `kisFixedStack`, `kisStaticArray`, `kisStringANSIStatic`, ...). Shared macros and helpers are in `kisCoreShared.h`.
- **kisGraphics**: the renderer. The public API (`kisGraphics.h`) is handle-based (`kisMeshHandle`, `kisTextureHandle`, `kisMeshInstanceHandle`). The Vulkan backend is in `src/private/kisVk/` and uses VulkanMemoryAllocator.
- **kisEngine** (game) and **kisEditor** (editor, imports assets with assimp): `extern "C"` facades (`kisEngineInit/Render/Resize/Shutdown`, `kisEditor...`). They initialize kisCore and then kisGraphics, and shut down in reverse order. Each exposes a `module.modulemap` so Swift can `import KisEngine` / `import KisEditor`.
- **Swift hosts** (`kis macOS/`, `kis iOS/`, `kis Editor macOS/`, shared code in `kis Shared/`): an `MTKViewDelegate` forwards draw and resize calls to the C API and passes the Metal layer and data path in at init.

`kisNet/`, `kisBuilder/` and `kisEngineiOS/` exist but contain no source yet. `Packages/RealityKitContent` is an untracked Xcode-generated package.

## Conventions

- Everything is prefixed `kis`: types (`kisFixedArray`), free functions (`kisGraphicsCreateMesh`), constants (`k_kisCore...`), macros (`KIS_...`). Members are `m_`, statics `s_`, thread-locals `tl_`.
- Allocate memory through kisMem, not raw `new`/`malloc`: `KIS_ALLOC` / `KIS_FREE`, `KIS_NEW(tag, name)` / `KIS_DELETE`. These are backed by rpmalloc and, in debug, tracked per `kisMemTag`. Threads that allocate must call `kisMemThreadInit()`. Add new tags both to `kisMemTag` and to the tag-name table in `kisMem.cpp`.
- Use `KIS_ASSERT` / `KIS_CHECK` rather than `assert`. `KIS_CHECK` still evaluates its expression when `KIS_DEBUG` is off. `KIS_DEBUG` is currently hard-defined in `kisCoreShared.h`.
- Prefer the fixed-capacity kisCore containers over the STL in engine code.
- Function bodies are separated by a pair of `//----...` comment lines (see any `.cpp`).

## Third-party code

`external/` contains vendored dependencies (Eigen, glm, MoltenVK, VulkanMemoryAllocator, assimp, nng, rpmalloc, zlib, ios-cmake). Don't edit them. They are added as source or prebuilt static libraries through the Xcode project. `build/` is ignored build output.
