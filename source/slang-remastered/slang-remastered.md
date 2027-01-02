# The Remastered Library

Slang Remastered is this repository: a fork of the Slang compiler whose contributors are replacing the compiler's front end.
While they write the replacement, the build produces two compiler libraries that share most of their code: the [legacy library](../slang/compiler.md#concepts), which [holds](../slang/compiler.md#concepts) the [legacy front end](../slang/compiler.md#concepts), and the _remastered library_, which holds the _remastered front end_ in its place.
This directory contains the following:

- The code that the remastered library links and the legacy library does not
- Lowering, which turns a checked module of the remastered front end into IR
- The unit tests of the remastered front end
- The description of how to build the remastered library, its `slangc`, its `slang-test`, and the unit tests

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
| Name of the front end               | `legacy`                            | `remastered`                 |
| `slangc` target                     | `slangc`                            | `slangc-remastered`          |
| `slang-test` target                 | `slang-test`                        | `slang-test-remastered`      |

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

The remastered library compiles the source code of a module with the remastered front end, as [the shim's description](shim/shim.md#compiling-a-module) says, and the common objects turn the IR of the module into code for a target as they do in the legacy library.
`slangc` of the remastered library therefore compiles a source file to SPIR-V, which is the one target that a test compiles for with the remastered library.
The remastered front end [does not check the whole language yet](front-end/front-end.md), and the library has further limits of its own:

- Its global session has no builtin modules.
  The remastered front end checks a core module of its own from text, in each compile scope, as [the checker's description](front-end/checker/checker.md#checking-a-module) says, and no global session holds that module.
  A request to compile a builtin module, such as `slangc -compile-core-module`, gives the global session a module with no declarations, because the library holds no source code of a builtin module.
- An entry point of a module has no generic parameters, and names its stage with a `[shader(...)]` attribute.
  Its stage is neither the geometry stage nor the mesh stage, and each of its parameters is one that [the shim](shim/shim.md#compiling-a-module) can describe to the rest of the compiler.
  The library reports any other entry point as not supported yet.
- A program parameter has a type that the shim can describe to the rest of the compiler, and no initial value.
  The library reports any other program parameter as not supported yet.
- A module imports no other module: the checker reports an `import` declaration as not supported yet.
- The library extracts no code from a literate source file, and reports such a file as not supported yet.
- The library has no preprocessor.
  It fails a request for the result of preprocessing, such as `slangc -E`, with a diagnostic.
  It ignores the options of a request that steer preprocessing, such as macro definitions and include paths, and the language version that the options give.
- A use that needs a function that only the legacy front-end objects define ends in a stub, which raises an internal error.
  Specializing a program, looking up a type or a function of a module by a name that is given as a string, and writing the reflection of a program as JSON, as `slangc -reflection-json` does, are such uses.

## Dependencies

- [The compiler](../slang/compiler.md) supplies the common objects, and the headers that declare the functions that the shim defines.
  It also supplies the headers of the IR, which lowering includes, and the validation of IR, the printing of IR and the global session, which `slang-remastered-ir-dump` uses.
- `tools/slang-test/` supplies the source code of `slang-test`, which `CMakeLists.txt` in this directory builds a second time, against the remastered library.
- The compiler also supplies `source/slang/slang-diagnostic-infos.h` and `source/slang/slang-diagnostic-infos.cpp`, which declare and define the `DiagnosticInfo` object of each diagnostic: the front end may include the header, and `CMakeLists.txt` in this directory compiles the source file again, into the executable of the unit tests and into the dump tool.
  The compiler supplies `slang-fiddle-output` as well: a target that links it gets the include directory of the code that `slang-fiddle` generates from the `.h` and `.cpp` files of `source/slang/`, and the build generates that code before it compiles the target.
- The compiler supplies its Lua catalog of diagnostics as well, which is `source/slang/slang-diagnostics.lua`, and two Lua files beside it: `slang-diagnostics-helpers.lua`, which processes the definitions of the catalog, and `slang-rich-diagnostics.h.lua`, which returns the processed definitions to a text template.
  The build generates the [diagnostic structs](front-end/front-end.md#diagnostics) of the remastered front end from them.
- `source/core/` and `source/compiler-core/` supply the infrastructure that the remastered front end may use, through those of their headers that the variable `slang_remastered_front_end_allowed_paths` in `CMakeLists.txt` lists.
- `source/slang-core-module/` supplies the object files that stand for an absent embedded core module and for absent core-module source code.
- `source/slangc/` supplies the source code of `slangc`, which `CMakeLists.txt` in this directory builds a second time, against the remastered library.
- `tools/unit-test/` supplies the macros with which a unit test is defined, and the registry that holds the unit tests of an executable.
- `extras/` supplies `check-remastered-front-end-uses.py`, the script that checks what the files of a directory include, and the tests of that script.
- `tools/slang-fiddle/` supplies the tool with which the build generates code from the text templates of the remastered front end and of its unit tests, as [the front end's description](front-end/front-end.md#generated-code) says.

## Decomposition

| Directory                           | Target                                 | Services                                                                                                |
| ----------------------------------- | -------------------------------------- | ------------------------------------------------------------------------------------------------------- |
| [Front end](front-end/front-end.md) | `slang-remastered-front-end`           | Name the front end, check the source code of a module, and read the stage attributes of an entry point. |
| [Shim](shim/shim.md)                | `slang-remastered-shim`                | Define the functions that the common objects expect from a front end.                                   |
| `front-end-unit-test/`              | `slang-remastered-front-end-unit-test` | Run the unit tests of the front end.                                                                    |
| `front-end-dump/`                   | `slang-remastered-dump`                | Show what the front end makes of a source file.                                                         |
| [Lowering](lowering/lowering.md)    | `slang-remastered-lowering`            | Turn a checked module into IR.                                                                          |
| `ir-dump/`                          | `slang-remastered-ir-dump`             | Show the IR that lowering makes of a source file.                                                       |
| `tool-support/`                     | `slang-remastered-tool-support`        | Read source files and write output for the two dump tools.                                              |
| `tests/`                            |                                        | Provide the input files of the tests that `CMakeLists.txt` registers.                                   |

## Tests

`CMakeLists.txt` in this directory registers up to nineteen tests with CTest.
`slang-remastered-front-end-unit-test` runs [the unit tests of the front end](#unit-tests-of-the-front-end).
`slang-remastered-lexer-reproduces-source-files` runs `slang-remastered-dump` on every `.slang` file under `tests/` and `source/`, and checks that the lexer finishes on each file and that the token list of each file holds the whole text of the file, as [the lexer's description](front-end/lexer/lexer.md#tests-and-tools) says.
`slang-remastered-parser-covers-source-files` runs the tool on the same files, and checks that the parser finishes on each file and that the syntax tree of each file has the properties that the verifier of the tree checks, as [the parser's description](front-end/parser/parser.md#tests-and-tools) says.
`slang-remastered-checker-covers-source-files` runs the tool on the same files, and checks that the steps of the checker finish on the syntax tree of each file, and that the declarations of each file and the facts about them have the properties that their verifiers check, as [the checker's description](front-end/checker/checker.md#tests-and-tools) says.
`slang-remastered-lowering-matches-expected-ir` runs `slang-remastered-ir-dump` on the source files of `tests/lowering/`, and checks that the IR of each is the IR of the expected file beside it, and `slang-remastered-lowering-covers-source-files` runs that tool on every `.slang` file under `tests/` and `source/`, and checks that lowering finishes on each module that checks without an error, and that the IR of each module that lowering reports nothing about is valid, as [the description of lowering](lowering/lowering.md#tests-and-tools) says.
`slang-remastered-fiddle-rejects-macro` checks that `slang-fiddle` rejects a file that invokes the `FIDDLE()` macro when the tool runs with the `--templates-only` option, with which the build generates code for the front end and for its unit tests.
[The front end's description](front-end/front-end.md#generated-code) says what that rejection is for.
Five tests run the script `extras/check-remastered-front-end-uses.py` or the tests of that script, and CMake registers them only where it finds a Python interpreter of at least the version that the script needs:

- `slang-remastered-front-end-passes-check-of-uses` checks the files of the front end against [what the front end may use](front-end/front-end.md#what-the-front-end-may-use).
- `slang-remastered-front-end-unit-test-passes-check-of-uses` checks the files of [the unit tests of the front end](#unit-tests-of-the-front-end) against the list of the headers that they may include, in a build that has the executable of the unit tests, which is a build with the option `SLANG_ENABLE_SLANG_RHI`.
- `slang-remastered-front-end-check-of-uses-reports-unlisted-header` checks that the script, with the include directories and the list of the first of these tests, reports a file that includes a header that the list does not allow.
- `slang-remastered-front-end-unit-test-check-of-uses-reports-unlisted-header` checks the same with the include directories and the list of the second of these tests, in a build that has the executable of the unit tests.
- `check-remastered-front-end-uses-script-tests` runs the tests of the script, which are in `extras/tests/test-check-remastered-front-end-uses.py`.

The other seven are tests of `slangc`:

- `slangc-remastered-reports-remastered-front-end` checks that `slangc -print-front-end` prints `remastered`.
- `slangc-remastered-compiles-source` checks that `slangc` compiles `tests/remastered/compute-entry-point.slang` to SPIR-V: it exits with the code for success, and the disassembly that it prints declares the compute entry point of the file.
  Only a build that has `slang-glslang`, which disassembles the SPIR-V, has this test.
- `slangc-remastered-compiles-program-parameter` checks that `slangc` compiles `tests/shim/program-parameter.slang`, which has a program parameter, to SPIR-V without a warning.
- `slangc-remastered-compiles-core-type-parameters` checks that `slangc` compiles `tests/shim/core-type-parameters.slang` to SPIR-V without a warning.
  The file has program parameters of the two parameter group types and of the two byte address buffer types, and variables with a storage rate.
  Only a build that has `slang-glslang` has this test either.
- `slangc-remastered-reports-unsupported-entry-points` checks that `slangc` reports each entry point of `tests/shim/unsupported-entry-points.slang` as not supported yet, in the order of the declarations.
- `slangc-remastered-reports-unsupported-program-parameter` checks that `slangc` reports each program parameter of `tests/shim/unsupported-program-parameter.slang` as not supported yet, in the order of the declarations.
- `slangc-remastered-reports-specialization-argument` checks that `slangc` reports a specialization argument for an entry point as not supported yet.

The test for the legacy library that matches the first of them is `slangc-reports-legacy-front-end`, which `source/slangc/CMakeLists.txt` registers.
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

- `slang-test` runs a test of `slangc` through its own copy of the `slangc` driver, in `tools/slang-test/slangc-tool.cpp`.
  Such a test does not start the `slangc` executable, and does not reach the `-print-front-end` option, which only `source/slangc/main.cpp` implements.
- The tests of the reported name, and the three tests of what the remastered library reports as not supported, hold for one of the two libraries only, and `slang-test` has no way to say which library a test under `tests/` is for.

`slangc-remastered-compiles-source` compiles a file that `slang-test` also runs, with either library.
It runs under CTest as well so that one test compiles a source file with the `slangc` executable of the remastered library.

The tests that hold for one library can move under `tests/` when a test runner starts the `slangc` executable of the directory that it is given, and knows which library each test is for.

### Tests That Both Front Ends Pass

A test of the inherited suite under `tests/` that is written in the part of the language that both front ends accept can run against either library.
The `slang-test` of each library compiles such a test with the compiler library in its own directory, so the choice of the program chooses the front end:

```bash
build/<config>/bin/slang-test tests/remastered/compute-entry-point.slang
build/remastered/<config>/bin/slang-test tests/remastered/compute-entry-point.slang
```

The `slang-test` of the remastered library compiles a test inside its own process, which is the default of `slang-test`.
Its directory holds neither the test server nor `slangi`, so the option `-use-test-server` does not work with it, and it reports a test that runs under the interpreter, which a test file marks with `INTERPRET`, as ignored.
The build copies `slang-glslang` and `slang-llvm` into the `remastered` directory, so that a test of the remastered library validates SPIR-V and runs FileCheck with the same libraries as a test of the legacy library.
It also copies the library of `render-test` and `platform` there, with which `slang-test` runs a test that renders or computes with a graphics API, so that such a test compiles its shaders with the remastered library.

`tests/remastered/` holds the tests of the forms of the remastered language that the legacy front end accepts.
The legacy library passes every test of the directory.
The remastered library passes the tests that stay inside what it supports, and the comment at the top of each file of the directory says which front ends the test is for.

### Unit Tests of the Front End

The `.cpp` files in `front-end-unit-test/` define the unit tests of the remastered front end and the `main` function that runs them, and the build links them into the executable `slang-remastered-front-end-unit-test`.
The unit tests need two things of the binary that holds them:

- The binary links the front end as a static library, so that a unit test can call any function that a header of the front end declares.
- The binary links neither compiler library, so that a contributor can build and run the unit tests without building a compiler library.

Each binary that holds the project's other unit tests links the legacy library: the shared libraries `slang-unit-test` and `gfx-unit-test` that `slang-test` loads, and the executable `slang-static-unit-test` that exists only in a build that links the compiler statically.
The unit tests of the front end therefore have an executable of their own.

The executable links the front end, the `unit-test` library, and the two libraries that the target of the front end links, `core` and `compiler-core`.
It also links three targets that stand for code that `slang-fiddle` generates: `slang-fiddle-output`, which the compiler supplies, and the two targets that stand for the [generated files](front-end/front-end.md#generated-code) of the front end and of its unit tests.
Because of `slang-fiddle-output`, the build runs `slang-fiddle` over the `.h` and `.cpp` files of `source/slang/`, the legacy front end's included, before it compiles the executable.
`source/slang/slang-diagnostic-infos.cpp` is the only file of `source/slang/` that the build compiles into the executable, and the same holds for the dump tool.
That file defines the `DiagnosticInfo` objects, which [the front end may refer to](front-end/front-end.md#what-the-front-end-may-use), and the executable links no compiler library that would supply the definitions.
The front end does not use the IR, which is part of the common objects.
[Lowering](lowering/lowering.md) uses the IR, and it is a target of its own, which the executable of the unit tests does not link.
The tests of lowering run in `slang-remastered-ir-dump`, which links the common objects.

A unit test receives a `UnitTestContext` whose fields are all null or zero: the executable has no compiler library to create a global session with, and it supplies no directory and no render API only because none of the unit tests needs one.

The unit tests are not part of the front end, so a file of `front-end-unit-test/` may hold the text `Slang::`.
The unit tests nevertheless have a list of the headers that their files may include, so that they stay as separable from the rest of the compiler as the front end that they test: a unit test that included a header of the legacy front end could not move with the front end into another library.
The list is the variable `slang_remastered_front_end_unit_test_allowed_paths` in `CMakeLists.txt`, which adds two entries to the list of the front end, and the test `slang-remastered-front-end-unit-test-passes-check-of-uses` checks the files of `front-end-unit-test/` against it.
A change whose unit test needs another header adds an entry to that list, with a comment that gives its purpose.

CTest runs the executable as the test `slang-remastered-front-end-unit-test`.
A contributor can also build the executable and run it alone, with these commands, which are for the `release` preset:

```bash
cmake --build --preset release --target slang-remastered-front-end-unit-test
build/Release/bin/slang-remastered-front-end-unit-test
```

The executable writes the outcome of each test to standard output.
It exits with a nonzero code when a test fails, and when it holds no test.
No test checks either of those exits.

#### Test Cases That Are Lua Code

The code of a Lua file that a text template loads runs during the build, and not in the executable, so a unit test cannot call that code.
A unit test therefore tests such code with test cases that are Lua code as well, which a text template of the unit test runs.
A test case that fails does not fail the build: the text template generates the outcome of each test case as C++ code, and the unit test reports the outcomes when the executable runs.
`front-end-unit-test/lua-test-cases.lua` defines the functions that make and run test cases, and gives the reason for that arrangement.
`front-end-unit-test/lua-test-cases.h` declares the function that reports the outcomes.

The following example shows the two files of a unit test `example`, which tests a Lua file `front-end/example.lua`.
The Lua file `front-end-unit-test/unit-test-example.lua` makes a list of test cases and returns it:

```lua
local luaTestCases = require("source/slang-remastered/front-end-unit-test/lua-test-cases.lua")
local example = require("source/slang-remastered/front-end/example.lua")

local testCases = {}

luaTestCases.addTestCase(testCases, "the sum of 1 and 2 is 3", function()
    assert(example.getSum(1, 2) == 3)
end)

luaTestCases.addTestCaseThatExpectsError(
    testCases,
    "the sum of a number and a text is an error",
    "a sum needs two numbers",
    function()
        example.getSum(1, "two")
    end
)

return testCases
```

The source file `front-end-unit-test/unit-test-example.cpp` defines an array of outcomes, whose elements a text template generates by running the test cases, and a unit test that reports the array:

```cpp
#include "slang-remastered/front-end-unit-test/lua-test-cases.h"

namespace
{

const LuaTestCaseOutcome kTestCaseOutcomes[] = {
#if 0 // FIDDLE TEMPLATE:
% local luaTestCases = require("source/slang-remastered/front-end-unit-test/lua-test-cases.lua")
% local testCases = require("source/slang-remastered/front-end-unit-test/unit-test-example.lua")
$(luaTestCases.getOutcomeInitializers(luaTestCases.runTestCases(testCases)))
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end-unit-test/unit-test-example.cpp.fiddle"
#endif // FIDDLE END
};

} // namespace

SLANG_UNIT_TEST(example, NoRenderApi)
{
    reportLuaTestCaseOutcomes(kTestCaseOutcomes, getTestReporter());
}
```

The unit test `example` fails when one of its test cases fails, and the executable then writes the name of that test case and the error that it raised.

## Ownership Notes

- The build does not install the remastered library or its `slangc`.
  An installation has one directory for libraries and one for tools, where they would replace the legacy library and its `slangc`.
- `slangc` and `slang-test` are the only tools that are built against the remastered library.
  `slang-remastered-ir-dump` links the objects that the library links, and not the library, because the library exports only the functions of the compiler's API.
  `slang-remastered-dump` links neither library.
  Every other tool, and the `slang` proxy library, exist only in the legacy library's directory.
  Of the libraries that the compiler loads at run time, the build copies `slang-glslang` and `slang-llvm` into the directory of the remastered library.
- The build does not support the CMake variables that ask for every output of one kind in a single directory, such as `CMAKE_RUNTIME_OUTPUT_DIRECTORY`, and `cmake/SlangTarget.cmake` stops the configuration when one of them is defined.
  In a single directory, the two libraries, or the two copies of `slangc`, would overwrite each other.
