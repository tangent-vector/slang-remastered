<!--
SPDX-FileCopyrightText: The Khronos Group, Inc.
SPDX-License-Identifier: CC-BY-4.0
-->

# Repository Guidelines

This repository is Slang Remastered, an experimental fork of the Slang compiler.
[`docs/remastered/README.md`](docs/remastered/README.md) describes the fork, its two front ends, and the principles of its design.

The repository also holds guidance that the fork inherited from the Slang project, in `CONTRIBUTING.md`, `REVIEW.md`, `.github/copilot-instructions.md`, and most of `docs/`.
That guidance was written for the Slang project, and this file prevails wherever the two conflict.

## Changes

- A pull request targets the `main` branch of `tangent-vector/slang-remastered`.
  Work on the fork changes nothing in a repository of the Slang project: it pushes nothing there, opens no pull request and no issue there, and posts no comment there.
  A remote that points to a repository of the Slang project is for fetching only.
- A pull request needs no label, and the fork has no Contributor License Agreement.
- Compatibility with the public API of the Slang project's compiler is not a goal, so a change may alter a header under `include/` when its task requires that.
- A commit message does not mention a coding agent.
- The skills under `.claude/skills/` were written for the Slang project's repository.
  `slang-release-process` is not for use in the fork, and the review skills post to GitHub, so check where a skill pushes or posts before following it.

## Where Things Are

| Path                                    | Contents                                                                                           |
| --------------------------------------- | -------------------------------------------------------------------------------------------------- |
| `source/slang-remastered/`              | The remastered front end, the library that holds it, and its unit tests                            |
| `source/slang/`                         | The inherited compiler: the legacy front end, composition, the IR and its passes, and the back end |
| `source/core/`, `source/compiler-core/` | Utilities and compiler infrastructure that the rest of the source tree uses                        |
| `source/slangc/`                        | The command-line compiler                                                                          |
| `spec/`                                 | The specification                                                                                  |
| `tests/`                                | The inherited test suite, which `slang-test` runs                                                  |
| `tools/run-tests/`                      | `run-tests`, a test runner that starts `slangc` as a process                                       |
| `tools/slang-fiddle/`                   | The generator that produces C++ code from text templates                                           |
| `include/`                              | The public headers                                                                                 |

[`source/slang-remastered/slang-remastered.md`](source/slang-remastered/slang-remastered.md) and [`source/slang/compiler.md`](source/slang/compiler.md) describe the two halves of the compiler.

## Building

```bash
cmake --preset default            # configure, with Ninja Multi-Config
cmake --build --preset release    # or `debug`
```

A full build takes between 5 and 20 minutes.
The output of a successful build is long, so an agent does well to discard it and to run the build again for its output only when the build fails:

```bash
cmake --build --preset release >/dev/null 2>&1 || cmake --build --preset release
```

[`docs/building.md`](docs/building.md) has the details for each platform.
On Windows, an assertion failure or a crash in a built executable prints to stderr and exits, and opens no dialog, unless the build is configured with `-DSLANG_IGNORE_ABORT_MSG=OFF`.

## Testing

- `slang-test` runs the inherited suite, and it must run from the root of the repository:

  ```bash
  ./build/Release/bin/slang-test -use-test-server        # the whole suite, 10 to 30 minutes
  ./build/Release/bin/slang-test tests/path/to/test.slang
  ```

- The remastered front end has unit tests and checks of its own, and `slang-test` runs none of them.
  [The description of the remastered library](source/slang-remastered/slang-remastered.md#tests) says how to build and run them.
- [`tools/run-tests/README.md`](tools/run-tests/README.md) describes `run-tests`.

`slangc` takes a single dash before an option of several characters: `-target spirv`, `-help`, `-dump-ir`.

## Code

- Run `./extras/formatting.sh` before committing; `./extras/formatting.sh --check-only` checks without changing a file.
- Follow [`docs/design/coding-conventions.md`](docs/design/coding-conventions.md): `UpperCamelCase` for types, `lowerCamelCase` for values, and `SLANG_`-prefixed `SCREAMING_SNAKE_CASE` for macros.
- Avoid STL containers, iostreams, RTTI, and exceptions for ordinary errors.
- Write an `#include` of a header under `source/` as a path from `source/`, such as `"core/slang-string.h"`, and not as a relative path with `../`.
- Assert an input that is outside the contract of a function, with `SLANG_ASSERT` or `SLANG_RELEASE_ASSERT`, instead of returning a default for it.
