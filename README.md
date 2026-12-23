<!--
SPDX-FileCopyrightText: The Khronos Group, Inc.
SPDX-License-Identifier: CC-BY-4.0
-->

# Slang Remastered

Slang Remastered is an experimental fork of [Slang](https://github.com/shader-slang/slang), which is a shading language and the compiler for it.
The fork is a place to try out designs for the language, and for the front end of its compiler, without having to keep existing Slang code working.

The fork is not Slang, and nothing that it publishes is a release of the Slang project.
It makes no promise to accept Slang code, to support the features and the targets of the Slang project's compiler, or to provide that compiler's API.
To use Slang, go to [`shader-slang/slang`](https://github.com/shader-slang/slang).

The repository holds the following:

- The compiler of the Slang project as it was at release `v2026.24.2`, without record/replay, repro, the `gfx` library, the WebAssembly build, and the `slang-cpp-parser` library
- The beginning of a second front end for that compiler, in [`source/slang-remastered`](source/slang-remastered/slang-remastered.md)
- A working draft of the specification of the language, in [`spec`](spec)
- `run-tests`, a test runner that starts `slangc` as a process, in [`tools/run-tests`](tools/run-tests/README.md)

[`docs/remastered/README.md`](docs/remastered/README.md) describes the design of the fork, and [`docs/building.md`](docs/building.md) says how to build the compiler.

## License

The Slang code itself is under the Apache 2.0 with LLVM Exception license (see [LICENSE](LICENSE)).

Builds of the core Slang tools depend on the following projects, either automatically or optionally, which may have their own licenses:

- [`ankerl::unordered_dense::{map, set}`](https://github.com/martinus/unordered_dense) (MIT)
- [`cmark-gfm`](https://github.com/swiftlang/swift-cmark) (BSD 2-Clause and MIT)
- [`fast_float`](https://github.com/fastfloat/fast_float) (Apache 2.0 / MIT / Boost)
- [`glslang`](https://github.com/KhronosGroup/glslang) (BSD)
- [`lz4`](https://github.com/lz4/lz4) (BSD)
- [`mimalloc`](https://github.com/microsoft/mimalloc) (MIT)
- [`miniz`](https://github.com/richgel999/miniz) (MIT)
- [`spirv-headers`](https://github.com/KhronosGroup/SPIRV-Headers) (Modified MIT)
- [`spirv-tools`](https://github.com/KhronosGroup/SPIRV-Tools) (Apache 2.0)

Slang releases may include [LLVM](https://github.com/llvm/llvm-project) under the license:

- [`llvm`](https://llvm.org/docs/DeveloperPolicy.html#new-llvm-project-license-framework) (Apache 2.0 License with LLVM exceptions)

Some of the tests and example programs that build with Slang use the following projects, which may have their own licenses:

- [`glm`](https://github.com/g-truc/glm) (MIT)
- `stb_image` and `stb_image_write` from the [`stb`](https://github.com/nothings/stb) collection of single-file libraries (Public Domain)
- [`tinyobjloader`](https://github.com/tinyobjloader/tinyobjloader) (MIT)
