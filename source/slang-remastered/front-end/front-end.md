# The Remastered Front End

The remastered front end is the front end that the contributors to Slang Remastered are writing to replace the [legacy front end](../../slang/compiler.md#concepts).
Its task is to turn the source code of a module into IR.
It does not read source code yet.
The one service that it provides at present is its name: `getFrontEndName()` in `slang-remastered-front-end.h` returns `remastered`.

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

A change that needs the front end to use something else adds an item to the first list in the same change, with its purpose.

Nothing checks the whole list mechanically.
`slang-remastered-front-end` links only `core` and `compiler-core`, the libraries that own the listed headers of `source/core/` and `source/compiler-core/`, and one more target, `slang-fiddle-output`, for the declarations that `slang-fiddle` generates for `slang-diagnostic-infos.h`.
That does not enforce the list: `compiler-core` owns more headers than the list names, `slang-fiddle-output` gives the include directory of the code that `slang-fiddle` generates from every `.h` and `.cpp` file of `source/slang/`, a static library is not linked when it is built, and the include path that `core` provides reaches every directory under `source/`.
A use of something that is off the list therefore compiles, and it links into the remastered library whenever that library defines what was used.
`slang-remastered-front-end-unit-test`, the executable that runs the unit tests of the front end, links the front end without the [common objects](../../slang/compiler.md#concepts), so there the linker reports a use of something that only the common objects define, once a unit test needs the object file that holds the use.
The linker does not report a use of a `DiagnosticInfo` object, which the list allows, because the build compiles `source/slang/slang-diagnostic-infos.cpp` into the executable.

## Decomposition and Ownership

`slang-remastered-front-end.h` declares the front end's services, and `slang-remastered-front-end.cpp` implements them.
`../front-end-unit-test/` holds the unit tests of the front end, and [the description of the remastered library](../slang-remastered.md#unit-tests-of-the-front-end) says how to build and run them.
