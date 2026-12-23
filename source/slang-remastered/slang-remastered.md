# The Remastered Library

Slang Remastered is this repository: a fork of the Slang compiler whose contributors are replacing the compiler's front end.
While they write the replacement, the build produces two compiler libraries that share most of their code: the [legacy library](../slang/compiler.md#concepts), which [holds](../slang/compiler.md#concepts) the [legacy front end](../slang/compiler.md#concepts), and the _remastered library_, which holds the _remastered front end_ in its place.
This directory contains the following:

- The code that the remastered library links and the legacy library does not
- The unit tests of the remastered front end
- The test that the two families of diagnostic structs agree
- The description of how to build the remastered library, its `slangc`, and the tests

## Concepts

- The _remastered front end_ is the front end that the contributors to Slang Remastered are writing.
  It will turn the source code of a module into IR without any part of the legacy front end.
- The common objects and the legacy front-end objects are the two sets of object files that [the compiler's description](../slang/compiler.md#concepts) defines.
  Both libraries link the common objects, and only the legacy library links the legacy front-end objects.
- The shim connects the common objects to the remastered front end, and a stub is a definition in the shim that only raises an internal error.
  [The shim's description](shim/shim.md#concepts) defines both terms.

## The Two Libraries

|                                     | Legacy library                      | Remastered library           |
| ----------------------------------- | ----------------------------------- | ---------------------------- |
| CMake target                        | `slang`                             | `slang-remastered`           |
| Output name                         | `slang-compiler`                    | `slang-compiler`             |
| Directory under the build directory | `<config>/`                         | `remastered/<config>/`       |
| Target of the front end             | `slang-legacy-front-end-objects`    | `slang-remastered-front-end` |
| Connection to the common objects    | Direct calls                        | `slang-remastered-shim`      |
| Rest of the compiler                | `slang-common-objects`              | `slang-common-objects`       |
| Builtin modules                     | The core module and the GLSL module | None                         |
| Language server                     | Yes                                 | No                           |
| Name of the front end               | `legacy`                            | `remastered`                 |
| `slangc` target                     | `slangc`                            | `slangc-remastered`          |

When the core module is embedded in the legacy library, the build also links `slang-without-embedded-core-module`, a variant of the legacy library with which it compiles the core module.

The two libraries have the same output name, and so the same file name on every platform, and both export every function that `slang.h` declares.
A tool loads the library of that name from its own output directory, so a tool does not choose a front end when it runs.
A user, or a test runner, chooses a front end by choosing which copy of a tool to run.
Each library reports the name of the front end that it holds, and `slangc -print-front-end` prints that name and exits.

## Why Two Libraries

The front end is chosen when a library is linked, and not by a setting of the running compiler, for two reasons:

- The build checks that the common objects need nothing from the legacy front-end objects beyond the functions that the shim defines.
  The linker links the remastered library and its `slangc` without the legacy front-end objects, so it reports each function of those objects that the common objects depend on and that the shim does not define.
- Removing the legacy front end, once the remastered front end has replaced it, removes one library and one set of objects from the build, and leaves the rest of the build as it is.

The libraries have the same API so that a program that links the compiler, such as a test tool or an example, can be built against either library without a change to its source code.
They have the same file name so that such a program also needs no change to the way in which it finds the library: it loads the library of that name from its own output directory, whichever library that is.
The price of the shared file name is that nothing about a program shows which library it has loaded.
Each library reports the name of its front end so that a user, or a test, can find out.

The arrangement can change.
The remastered front end is written as a component with [a boundary of its own](front-end/front-end.md#the-boundary-around-the-front-end), so that it could also be linked into one library together with the legacy front end.

## What the Remastered Library Does

The remastered front end [does not read source code yet](front-end/front-end.md), and the remastered library is limited accordingly:

- It creates a global session, and sessions from it.
  The global session has no builtin modules, because none has been written for the remastered front end.
- It rejects source code with the diagnostic `front-end-cannot-compile-source`, error 137.
  It reports the diagnostic for each translation unit of a compile request, and for each module that a function of the API loads into a session from source code.
- It ends an attempt to compile a builtin module, such as `slangc -compile-core-module`, with error 137 followed by an internal error, because a global session treats a builtin module that does not compile as a defect of the compiler.
- It ends every other use that needs the legacy front-end objects in a stub, which raises an internal error.
  A compile request that names no source code is such a use, because a compile request assembles its program with functions of the legacy front end even when it has compiled nothing.
- It offers no language server, because the language server is part of the legacy front-end objects.

## Dependencies

- [The compiler](../slang/compiler.md) supplies the common objects, and the headers that declare the functions that the shim defines.
  It also supplies the registry of diagnostics, `slang-diagnostics.lua`, from which the build generates the diagnostic structs of the remastered front end.
- `source/core/` and `source/compiler-core/` supply the infrastructure that the remastered front end may use, as [its description](front-end/front-end.md) lists.
- `source/slang-core-module/` supplies the object files that stand for an absent embedded core module and for absent core-module source code.
- `source/slangc/` supplies the source code of `slangc`, which `CMakeLists.txt` in this directory builds a second time, against the remastered library.
- `source/slang/slang-diagnostic-infos.cpp` defines the `DiagnosticInfo` object of each diagnostic, and `CMakeLists.txt` in this directory compiles it a second time, into a static library.
- `tools/unit-test/` supplies the macros with which a unit test is defined, and the registry that holds the unit tests of an executable.

## Decomposition

| Directory                           | Target                                      | Services                                                                                             |
| ----------------------------------- | ------------------------------------------- | ---------------------------------------------------------------------------------------------------- |
| [Front end](front-end/front-end.md) | `slang-remastered-front-end`                | Name the front end, and declare its diagnostic structs. Intended: compile a module from source code. |
| [Shim](shim/shim.md)                | `slang-remastered-shim`                     | Define the functions that the common objects expect from a front end.                                |
| `front-end-unit-test/`              | `slang-remastered-front-end-unit-test`      | Run the unit tests of the front end.                                                                 |
| `diagnostic-families-test/`         | `slang-remastered-diagnostic-families-test` | Test that the two families of diagnostic structs agree.                                              |
| One file of `../slang/`             | `slang-remastered-diagnostic-infos`         | Define the `DiagnosticInfo` objects for a binary without the common objects.                         |
| `tests/`                            |                                             | Provide the input files of the tests that `CMakeLists.txt` registers.                                |

## Tests

`CMakeLists.txt` in this directory registers four tests with CTest.
`slang-remastered-front-end-unit-test` runs [the unit tests of the front end](#unit-tests-of-the-front-end), and `slang-remastered-diagnostic-families-test` runs [the test of the two families of diagnostic structs](#the-test-of-the-two-families-of-diagnostic-structs).
The other two are tests of `slangc`:

- `slangc-remastered-reports-remastered-front-end` checks that `slangc -print-front-end` prints `remastered`.
- `slangc-remastered-rejects-source` checks that `slangc` rejects a source file with error 137 as its whole output, and that it exits with the code for a compilation that failed with diagnostics.
  A call to a stub ends in an internal error, for which `slangc` exits with a different code.
  The test holds for as long as the remastered front end cannot compile source code.

The matching test for the legacy library is `slangc-reports-legacy-front-end`, which `source/slangc/CMakeLists.txt` registers.
The two tests of the reported name guard against a `slangc` that loads the library of the other directory, which nothing else about the `slangc` would show.

Nothing runs the tests of either `CMakeLists.txt` automatically.
The top-level `CMakeLists.txt` does not enable testing for the whole build, so each of the two directories enables it for its own tests, and `ctest` finds them only in the build directory of each.
A contributor runs the tests after a build, with these commands:

```bash
ctest --test-dir build/source/slang-remastered -C <config>
ctest --test-dir build/source/slangc -C <config>
```

The project's tests of `slangc` are files under `tests/`, which `slang-test` runs.
The tests of `slangc` that this section names run under CTest for two reasons:

- `slang-test` runs most tests of `slangc` through its own copy of the `slangc` driver, in `tools/slang-test/slangc-tool.cpp`, inside processes that link the legacy library.
  Such a test reaches neither the remastered library nor the `-print-front-end` option, which only `source/slangc/main.cpp` implements.
- `slang-test` runs every test under `tests/` against the tools of one directory, and each of these tests holds for one of the two libraries only.

Those tests can move under `tests/` when a test runner starts the `slangc` executable of the directory that it is given, and knows which library each test is for.

### Unit Tests of the Front End

The source files in `front-end-unit-test/` define the unit tests of the remastered front end, and the build links them into the executable `slang-remastered-front-end-unit-test`.
The unit tests need two things of the binary that holds them:

- The binary links the front end as a static library, so that a unit test can call any function that a header of the front end declares.
- The binary links neither compiler library, so that a contributor can build and run the unit tests without building a compiler library.

Each binary that holds the project's other unit tests links the legacy library: the shared libraries `slang-unit-test` and `gfx-unit-test` that `slang-test` loads, and the executable `slang-static-unit-test` that exists only in a build that links the compiler statically.
The unit tests of the front end therefore have an executable of their own.

The executable links `core` and `compiler-core`, which the target of the front end links, and `slang-remastered-diagnostic-infos`.
That static library defines the `DiagnosticInfo` object of each diagnostic, which the remastered library has in the common objects.
[The diagnostic structs of the front end](front-end/front-end.md#diagnostics) refer to those objects, so the executable does not link without them.
The executable links nothing else of the compiler.
[The front end's description](front-end/front-end.md#what-the-front-end-may-use) expects the front end to use the IR, which is part of the common objects, and the change that makes the front end use the IR decides how the executable links what the front end then needs.

A unit test receives a `UnitTestContext` whose fields are all null or zero: the executable has no compiler library to create a global session with, and it supplies no directory and no render API only because none of the unit tests needs one.

CTest runs the executable as the test `slang-remastered-front-end-unit-test`.
A contributor can also build the executable and run it alone, with these commands, which are for the `release` preset:

```bash
cmake --build --preset release --target slang-remastered-front-end-unit-test
build/Release/bin/slang-remastered-front-end-unit-test
```

The executable writes the outcome of each test to standard output.
It exits with a nonzero code when a test fails, and when it holds no test.
No test checks either of those exits.

### The Test of the Two Families of Diagnostic Structs

The build generates two families of diagnostic structs from one registry, as [the front end's description](front-end/front-end.md#diagnostics) says: the structs of `Slang::Diagnostics`, through which the rest of the compiler reports a diagnostic, and the structs of `SlangRemastered::Diagnostics`, through which the remastered front end reports it.
A diagnostic is to read the same whichever family reports it, and separate templates generate the two families.
The executable `slang-remastered-diagnostic-families-test` therefore reports a diagnostic through its struct of each family, with equal arguments, and fails unless both structs give a diagnostic sink the same `DiagnosticInfo` object and the sink writes the same text for both, byte for byte.
It compares the two families with each other, and not with text that the test holds, so that it also fails when a change makes one family differ from the other.

The test has an executable of its own because no other binary holds both families.
The structs of `Slang::Diagnostics` are part of the common objects, which the executable of the unit tests does not link, and neither compiler library exports them.
The executable therefore links the objects that the remastered library links: the common objects, the shim, and the front end.

The source file of the executable, in `diagnostic-families-test/`, names the diagnostics that the test compares, and says why it compares those.
A struct of `Slang::Diagnostics` that holds a pointer to an AST node or to an IR instruction is not among them, because the executable has no AST and no IR.

CTest runs the executable as the test `slang-remastered-diagnostic-families-test`.
A contributor can also build the executable and run it alone, with these commands, which are for the `release` preset:

```bash
cmake --build --preset release --target slang-remastered-diagnostic-families-test
build/Release/bin/slang-remastered-diagnostic-families-test
```

The executable writes the outcome of each comparison to standard output, with both texts for a comparison that fails, and it exits with a nonzero code when a comparison fails.

## Ownership Notes

- The build does not install the remastered library or its `slangc`.
  An installation has one directory for libraries and one for tools, where they would replace the legacy library and its `slangc`.
- `slangc` is the only tool that is built against the remastered library.
  The other tools, the `slang` proxy library, and the libraries that the compiler loads at run time, such as `slang-llvm`, exist only in the legacy library's directory.
- The build does not support the CMake variables that ask for every output of one kind in a single directory, such as `CMAKE_RUNTIME_OUTPUT_DIRECTORY`, and `cmake/SlangTarget.cmake` stops the configuration when one of them is defined.
  In a single directory, the two libraries, or the two copies of `slangc`, would overwrite each other.
