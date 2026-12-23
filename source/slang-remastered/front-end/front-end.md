# The Remastered Front End

The remastered front end is the front end that the contributors to Slang Remastered are writing to replace the [legacy front end](../../slang/compiler.md#concepts).
Its task is to turn the source code of a module into IR.
It cannot compile source code yet.
The one service that it provides at present is its name: `getFrontEndName()` in `slang-remastered-front-end.h` returns `remastered`.
Of the parts that the front end needs for its task, it holds the beginning of [its lexer](lexer/lexer.md), which no service uses yet.

## The Boundary Around the Front End

The remastered front end is written as a component with a narrow boundary.
The boundary lets the front end be linked into a different library, or into one library together with the legacy front end, where sessions that use either front end could run side by side in one process.
Four rules keep the boundary narrow:

- **Its own build target.**
  The front end is the static library `slang-remastered-front-end`, and nothing else is compiled into that target.
- **Its own namespace.**
  The front end's declarations are in the namespace `SlangRemastered`, which is not nested in `Slang`.
  A front end needs types with names such as `Type`, `Decl`, `Token` and `Scope`, and the AST and `source/compiler-core/` already declare types with those names in `Slang`.
  Inside a namespace nested in `Slang`, an unqualified use of such a name would refer to the existing type whenever the front end's own declaration was missing or not yet visible, and the C++ compiler would accept it.
  For the same reason, the front end names what it uses from `Slang` one name at a time, with a qualified name or a using-declaration, and never with `using namespace Slang`.
  The project's [coding conventions](../../../docs/design/coding-conventions.md) ask for the `Slang` namespace, so that a name of the project cannot clash with a name of a program that links the compiler statically, and they record `SlangRemastered` as an exception.
  A second namespace of the project's own protects against such a clash as `Slang` does.
- **No process-wide mutable state.**
  The front end declares no variable with static or thread storage duration unless the variable is `const`.
  State that changes belongs to a value that a caller of the front end creates and owns, so that two compilations in one process, on any threads and with either front end, cannot affect each other through the front end.
- **A stated list of what it may use.**
  The front end uses the rest of the tree only as the next section allows.

## What the Front End May Use

The note on each item below says what the front end is expected to need the item for, and does not narrow the permission.
The front end may include these headers:

- The front end may include the headers of `source/core/`, for containers, strings, reference counting, memory arenas, and assertions.
- The front end may include `source/compiler-core/slang-source-loc.h`, for source locations, source files, and the source manager.
- The front end may include `source/compiler-core/slang-diagnostic-sink.h` and `source/compiler-core/slang-rich-diagnostics-render.h`, for diagnostic sinks and for the `GenericDiagnostic` form in which a sink takes a diagnostic.
- The front end may include `source/compiler-core/slang-core-diagnostics.h`, for the lexer's existing diagnostics, so that the front end can report the same conditions under the same identifiers.
- The front end may include `source/slang/slang-diagnostic-infos.h`, for the `DiagnosticInfo` object of each diagnostic, so that the front end can report a diagnostic under the code, the severity, and the name that the rest of the compiler gives it.
  That header includes no other header of `source/slang/`.
  Once the front end refers to a `DiagnosticInfo` object, a binary that links the front end needs the definitions of `source/slang/slang-diagnostic-infos.cpp`: the remastered library has them in the common objects, and the build of a binary without the common objects has to compile that file into the binary and to link `slang-fiddle-output`, for the generated code that the file includes.
- The front end may include `source/compiler-core/slang-name.h`, for names and name pools.
- The front end may include `include/slang.h`, for result codes and enumerations.

The build of the front end runs `slang-fiddle`, the tool of `tools/slang-fiddle/`, which generates code from the front end's text templates, as [Generated Code](#generated-code) describes.
A text template of the front end may load a Lua file of this directory.
It may load a Lua file of another directory only when this section names that file, and only a file under `source/`, as [Generated Code](#generated-code) requires of every Lua file that a text template loads.

The front end uses nothing else.
Each of the following exclusions has a reason:

- The front end does not open files, although the headers of `source/core/` would let it: its caller gives it the text of each source file.
- The front end does not use a process-wide singleton of `source/core/`, such as `StdWriters::getSingleton()` or the performance profiler that `SLANG_PROFILE` records into, because of the rule against process-wide mutable state.
- The front end uses neither the lexer nor the token types of `source/compiler-core/`, because it is to have a lexer of its own.
  Two of the headers above, `slang-diagnostic-sink.h` and `slang-core-diagnostics.h`, include `slang-token.h` for their own use, and the front end does not use the names that `slang-token.h` declares.
- The front end uses neither the AST nor the legacy front end, because it is to replace the legacy front end and represents programs with types of its own.
- The front end does not use the compiler's sessions, modules, and component types, or the headers that depend on them, because the code that calls the front end connects it to them.
- The front end does not use the IR yet, because it does not produce IR yet.
  The change that makes the front end build IR adds the IR's headers to the list above.

A change that needs the front end to use something else adds it to this section in the same change, with its purpose: a header as an item of the first list, and a Lua file of another directory in the paragraph that follows that list.

Nothing checks the whole list mechanically.
`slang-remastered-front-end` links only `core` and `compiler-core`, the libraries that own the listed headers of `source/core/` and `source/compiler-core/`, and two targets that stand for code that `slang-fiddle` generates: `slang-fiddle-output`, for the declarations that the tool generates for `slang-diagnostic-infos.h`, and `slang-remastered-front-end-fiddle-output`, for the [generated files](#generated-code) of the front end itself.
That does not enforce the list: `compiler-core` owns more headers than the list names, `slang-fiddle-output` gives the include directory of the code that `slang-fiddle` generates from every `.h` and `.cpp` file of `source/slang/`, a static library is not linked when it is built, and the include path that `core` provides reaches every directory under `source/`.
A use of something that is off the list therefore compiles, and it links into the remastered library whenever that library defines what was used.
`slang-remastered-front-end-unit-test`, the executable that runs the unit tests of the front end, links the front end without the [common objects](../../slang/compiler.md#concepts), so there the linker reports a use of something that only the common objects define, once a unit test needs the object file that holds the use.
The linker does not report a use of a `DiagnosticInfo` object, which the list allows, because the build compiles `source/slang/slang-diagnostic-infos.cpp` into the executable.

## Generated Code

[Rule R8](../../../docs/remastered/README.md#r8-generated-code) requires the definitions of tree nodes and of tokens to be written in a schema, from which a generator produces their C++ code by filling in templates.
The front end's generator is `slang-fiddle`, which [its README](../../../tools/slang-fiddle/README.md) describes.
The tool has two services, and the front end uses one of them, text templates.
A _text template_ is a part of a source file that holds C++ text mixed with Lua code, which the tool evaluates to produce C++ code.
Each schema of the front end is a Lua file, which a text template loads.
The front end does not use the tool's other service, which parses the C++ declarations that are marked with the `FIDDLE()` macro, because rule R8 excludes it.

A `.h` or `.cpp` file under this directory or under `../front-end-unit-test/` can hold text templates.
The build has a step for each of the two directories, which runs the tool over the `.h` and `.cpp` files under that directory.
The tool writes a _generated file_ for each of those files, which holds the code that the file's templates produce.
The following example shows a text template in a header `<file>.h` of this directory:

```cpp
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/<schema>.lua")
% for _, class in ipairs(schema.classes) do
class $(class.name);
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/<file>.h.fiddle"
#endif // FIDDLE END
```

The texts `FIDDLE TEMPLATE`, `FIDDLE OUTPUT`, and `FIDDLE END` are the three _template markers_, by which the tool finds a template.
The C++ compiler skips the template, and compiles the two lines between `FIDDLE OUTPUT` and `FIDDLE END`, which include the code that the tool generated from this template.
The author of a template can leave those two lines out, because the tool overwrites the source file to put them in.
The author commits the file with the two lines, so that a build does not modify a source file in the checkout of another contributor.
The `#include` line names the generated file by the path of the source file from `source/`, with `.fiddle` appended, and the tool writes the generated files under `fiddle` in the build directory of `source/slang-remastered/`.
Every text template names a Lua file by the path of that file from the root of the repository, and loads only Lua files under `source/`, because the build steps depend on no other Lua file.
[What the Front End May Use](#what-the-front-end-may-use) says which of those Lua files a text template of the front end may load.

The build of the generated code has three properties that a contributor relies on:

- **A step fails on the `FIDDLE()` macro.**
  A step runs the tool with its `--templates-only` option, with which the tool parses no C++ declaration.
  With that option, the tool reports an error for each appearance of the name `FIDDLE` in a source file, except at the start of a template marker, so the step, and with it the build, fails on a source file that invokes the macro.
  The tool searches the text of the file without regard to the syntax of C++, so it reports the name in a comment as well, which is why a comment in a source file refers to the tool as Fiddle.
  The failure keeps the front end and its unit tests from depending on the parsing of C++ declarations that rule R8 excludes.
- **A step runs again when a Lua file under `source/` changes.**
  A step depends on every Lua file under `source/`, because only the text of a template says which Lua files the template loads.
- **Every target that links the front end gets the generated files of the front end.**
  A header of the front end can include its generated file, so a target that includes the header needs the generated file as well.
  The target `slang-remastered-front-end` therefore links `slang-remastered-front-end-fiddle-output`, the target that stands for those generated files, publicly.
  Each target that links the front end gets the directory of the generated files as an include directory, and the build runs the front end's step before it compiles such a target.

`../front-end-unit-test/unit-test-text-template.cpp` holds a small text template that loads a Lua file, with which a unit test checks that the build evaluated the template.
The CTest test `slang-remastered-fiddle-rejects-macro` checks the first of the properties above only in part: it runs the tool, and not a step, on a file that invokes the macro, with the `--templates-only` option, which the test and the steps take from one variable of the build file.
The build of the executable of the unit tests checks the third property in part.
`lexer/slang-remastered-lexeme-kinds.h` is a header of the front end that holds text templates, and `../front-end-unit-test/unit-test-lexeme-kinds.cpp` includes it, so the build can compile that unit-test file only after the front end's step has run.
The executable does not show that a target gets the directory of the generated files through the front end, because it also links the target that stands for its own generated files, which gives it the same include directory.
No test checks the second property.

## Decomposition and Ownership

`slang-remastered-front-end.h` declares the front end's services, and `slang-remastered-front-end.cpp` implements them.
`lexer/` holds [the lexer](lexer/lexer.md), whose task is to divide source code into lexemes.
`../front-end-unit-test/` holds the unit tests of the front end, and [the description of the remastered library](../slang-remastered.md#unit-tests-of-the-front-end) says how to build and run them.
