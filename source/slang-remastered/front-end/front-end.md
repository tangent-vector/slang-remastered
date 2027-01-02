# The Remastered Front End

The remastered front end turns the source code of a module into a checked module in [the HIR](hir/hir.md).
Slang Remastered is building it to replace the [legacy front end](../../slang/compiler.md#concepts), and it does not check the whole language yet.
[Lowering](../lowering/lowering.md) turns a checked module into IR.
Lowering is a build target of its own, because the front end does not use the IR.

## Parts

The front end has three main parts:

- [The lexer](lexer/lexer.md) turns a source unit into a list of tokens.
- [The parser](parser/parser.md) turns the token lists of the source units of a module into [concrete syntax trees](cst/cst.md).
- [The checker](checker/checker.md) turns the syntax trees of a module into [the HIR](hir/hir.md): the declarations of the module, the values that describe them, and the checked bodies of its functions.

The front end also declares the structs through which it reports diagnostics, which [Diagnostics](#diagnostics) describes.

## Services

The front end provides three functions to the rest of the compiler:

| Function              | Header                                        | What it does                                                                 |
| --------------------- | --------------------------------------------- | ---------------------------------------------------------------------------- |
| `checkModule`         | `checker/slang-remastered-module.h`           | Checks the source units of a module                                          |
| `readStageAttributes` | `checker/slang-remastered-stage-attributes.h` | Reads the attributes of an entry point that say how a pipeline stage runs it |
| `getFrontEndName`     | `slang-remastered-front-end.h`                | Returns the name of the front end, `remastered`                              |

[The shim](../shim/shim.md#compiling-a-module) calls `checkModule` for each translation unit that the remastered library compiles, and lowering reads the checked module.
The unit tests of the front end and the two dump tools, `slang-remastered-dump` and `slang-remastered-ir-dump`, call the lexer, the parser and the checker as well.

## The Boundary Around the Front End

The front end is a component with a narrow boundary.
The boundary lets the front end be linked into a different library, or into one library together with the legacy front end, where sessions that use either front end could run side by side in one process.
Four rules keep the boundary narrow:

- **Its own build target.**
  The front end is the static library `slang-remastered-front-end`, and nothing else is compiled into that target.
- **Its own namespace.**
  The declarations of the front end are in the namespace `SlangRemastered`, which is not nested in `Slang`.
  A front end needs types with names such as `Type`, `Decl`, `Token` and `Scope`, and the rest of the compiler already declares types with those names in `Slang`.
  Inside a namespace nested in `Slang`, an unqualified use of such a name would refer to the existing type whenever the front end's own declaration was missing or not yet visible, and the C++ compiler would accept it.
  The project's [coding conventions](../../../docs/design/coding-conventions.md) ask for the namespace `Slang`, so that a name of the project cannot clash with a name of a program that links the compiler statically, and they record `SlangRemastered` as an exception.
  A second namespace of the project's own protects against such a clash as `Slang` does.
- **No process-wide mutable state.**
  The front end declares no variable with static or thread storage duration unless the variable is `const`.
  State that changes belongs to a value that a caller of the front end creates and owns, so that two compilations in one process cannot affect each other through the front end.
- **A stated list of what it may use.**
  The front end uses the rest of the source tree only as the next section allows.

## What the Front End May Use

A file of the front end may include another file of the front end, a header that is not in the source tree, and an _allowed header_: a header at or under an _allowed path_.
The variable `slang_remastered_front_end_allowed_paths` in [`CMakeLists.txt`](../CMakeLists.txt) lists the allowed paths, and a comment on each says what the front end needs it for:

- `source/core`, for containers, strings, memory arenas and assertions
- The headers of `source/compiler-core` that declare source locations, names, diagnostic sinks, and the diagnostics of the lexer of that directory
- `source/slang/slang-diagnostic-infos.h`, for the `DiagnosticInfo` object of each diagnostic
- `include/slang.h`, for result codes and enumerations

A text template of the front end, which [Generated Code](#generated-code) describes, may load a Lua file of this directory.
It may also load three Lua files of `source/slang/`, from which the build generates the [diagnostic structs](#diagnostics): `slang-diagnostics.lua`, `slang-rich-diagnostics.h.lua` and `slang-diagnostics-helpers.lua`.
It loads no other Lua file, and nothing checks which Lua files a text template of the front end loads.

The front end uses nothing else from the source tree, and it leaves two services of `source/core/` unused.
Each of the following exclusions has a reason:

- It uses neither the AST nor the legacy front end, because it is to replace the legacy front end, and represents programs with types of its own.
- It uses neither the lexer nor the token types of `source/compiler-core/`, because it has a lexer of its own.
- It does not use the IR, whose headers include those of the AST.
- It does not use the compiler's sessions, modules and component types, because the code that calls the front end connects it to them.
- It does not open files: its caller gives it the text of each source file.
- It does not use a process-wide singleton of `source/core/`, because of the rule against process-wide mutable state.

A change that needs the front end to use something else adds it in the same change, with its purpose: a header as an entry of the list in `CMakeLists.txt`, and a Lua file of another directory in the paragraph above about text templates.

The front end never writes `using namespace Slang`.
Three _imported-names headers_ import what the front end uses from the namespace `Slang` into `SlangRemastered`, one name or one nested namespace at a time:

- `slang-remastered-imported-core-names.h` imports the names of `source/core/`, such as `String` and `List`.
- `slang-remastered-imported-source-loc-names.h` imports the names of source locations and of the source manager.
- `slang-remastered-imported-diagnostic-names.h` imports the names of the diagnostic sink and of the `DiagnosticInfo` objects.

Every other file of the front end writes an imported name without `Slang::`.
A change that makes a file of the front end write another name of `Slang` adds the name to an imported-names header, and a change that removes the last use of an imported name removes its import, so that the imported-names headers record which names of `Slang` the front end uses.

The CTest test `slang-remastered-front-end-passes-check-of-uses` checks the files of the front end against two rules:

- An include directive names a file of the front end, an allowed header, or a header that is not in the source tree.
- The text `Slang::` appears in no file of the front end but the imported-names headers, not even in a comment or a string literal.

The test runs the script `extras/check-remastered-front-end-uses.py`, whose documentation states the two rules in full.
A pass of the test does not show that the front end uses nothing else: the script reads the files as text, and it reads no Lua file and no generated file.
The documentation of the script lists what the script does not find, and the comments in `CMakeLists.txt` say what the build gives the script.
[The description of the remastered library](../slang-remastered.md#tests) says how to run the test.

## Generated Code

The design of the fork has the definitions of tree nodes, of tokens and of similar classes written once, in a schema, from which a generator produces their C++ code ([Design Principles](../../../docs/remastered/README.md#design-principles), "Definitions in schemas").
Each schema of the front end is a Lua file:

| Schema                                                | What it states                                                                    |
| ----------------------------------------------------- | --------------------------------------------------------------------------------- |
| `lexer/slang-remastered-lexeme-defs.lua`              | The kinds of lexeme                                                               |
| `cst/slang-remastered-cst-defs.lua`                   | The node classes of the concrete syntax tree                                      |
| `parser/slang-remastered-operator-defs.lua`           | The operators of terms                                                            |
| `parser/slang-remastered-syntax-declaration-defs.lua` | The syntax classes and the syntax declarations                                    |
| `checker/slang-remastered-validation-defs.lua`        | Where a declaration of each content class may stand, and which modifiers it takes |
| `hir/slang-remastered-decl-defs.lua`                  | The content classes, the analyses and the rates                                   |
| `hir/slang-remastered-value-defs.lua`                 | The value classes                                                                 |
| `hir/slang-remastered-body-defs.lua`                  | The node classes of body nodes                                                    |

`slang-remastered-diagnostics.lua` is no schema of its own: it describes the [diagnostic structs](#diagnostics) that the build generates from the catalog of diagnostics.

The generator is `slang-fiddle`.
A `.h` or `.cpp` file of the front end, or of its unit tests, can hold a _text template_: C++ text mixed with Lua code, which loads a schema and produces C++ code from it.
The build runs the tool over those files, and the tool writes a _generated file_ for each of them, which the file includes.
[The README of `slang-fiddle`](../../../tools/slang-fiddle/README.md) describes the form of a text template and how the tool evaluates one.

Three facts about the generated code are particular to the front end:

- The front end uses text templates alone.
  The tool can also parse C++ declarations that the `FIDDLE()` macro marks, which the same design principle excludes.
  The build therefore runs the tool with its `--templates-only` option, and fails on a file of the front end that holds the name `FIDDLE` outside a template marker, even in a comment or in a string literal.
  A comment of the front end therefore calls the tool "Fiddle".
- A text template names a Lua file by its path from the root of the repository, and loads only Lua files under `source/`.
  The build runs the tool again when a Lua file under `source/` changes, and it depends on no other Lua file.
- A header of the front end can include its generated file, so each target that links the front end gets the directory of the generated files as an include directory.

## Diagnostics

The remastered front end reports a condition under the diagnostic ID under which the legacy front end reports it ([Design Principles](../../../docs/remastered/README.md#design-principles), "Shared diagnostic IDs").
A condition is the same only where both languages make it the same thing: the legacy lexer warns that it reads `0755` as an octal literal, and the lexer of the remastered front end rejects that literal, so the two report under different IDs.
The principle excepts a diagnostic of the legacy front end for a special case that the remastered front end handles by a general rule, and the conditions below are of that kind.

`source/slang/slang-diagnostics.lua` is the Lua catalog of diagnostics: each of its definitions gives a diagnostic its diagnostic ID, its severity and its messages.
A diagnostic that both front ends report has one definition there, and so one wording.
A diagnostic that only the remastered front end reports is defined there as well.

The checker reports a term that does not check against what its position expects with one diagnostic for every position, which [the description of the checker](checker/checker.md#type-terms) lists.
The legacy front end has a diagnostic of its own for three of those positions, and the remastered front end reports them under the ID of the general diagnostic:

| Condition                                                     | Legacy front end | Remastered front end |
| ------------------------------------------------------------- | ---------------- | -------------------- |
| A constraint that names no interface                          | 30401            | 31445                |
| A base of a struct or of an extension that names no interface | 30811, 30813     | 31445                |
| A `case` label whose value is not known at link time          | 39999            | 31442                |

The remastered front end does not report an array type with a negative element count, which the legacy front end reports as 30025: [the description of the checker](checker/checker.md#type-terms) says why.

The build generates a _diagnostic struct_ for each definition of the catalog, in the namespace `SlangRemastered::Diagnostics`, which `slang-remastered-diagnostics.h` declares.
The struct has a text field for each text that a message shows in place of an interpolation, and a source range for each location.
The front end reports a diagnostic by filling in its struct, and passing the struct to the diagnostic sink:

```cpp
sink->diagnose(Diagnostics::UnknownLanguageVersion{.version = versionText, .location = versionRange});
```

The structs hold text because a definition of the shared catalog cannot name a type of either front end, such as a `DeclBinding` or a `Value`.
The code that reports a diagnostic therefore turns each thing that the diagnostic is about, such as a declaration or a type, into text itself.
The legacy front end produces that text from an AST node, through diagnostic structs of its own, and nothing checks that the two texts agree.

The compiler has other catalogs as well, which are C++ files in `source/compiler-core/` and define the diagnostics of its lexer among others.
A diagnostic of such a catalog has no struct, and the front end reports it with its `DiagnosticInfo` object.

The comment at the top of `slang-remastered-diagnostics.h` says how the fields of a struct follow from its definition, and [the guide to diagnostics](../../../docs/diagnostics.md) describes the form of a definition.

## Decomposition and Ownership

Beside this document, the directory holds the following:

| Path                                                | Contents                                                                                     |
| --------------------------------------------------- | -------------------------------------------------------------------------------------------- |
| `lexer/`                                            | [The lexer](lexer/lexer.md)                                                                  |
| `cst/`                                              | [The concrete syntax tree](cst/cst.md), which holds the syntactic structure of a source unit |
| `parser/`                                           | [The parser](parser/parser.md)                                                               |
| `hir/`                                              | [The HIR](hir/hir.md), which holds a module that has been checked                            |
| `checker/`                                          | [The checker](checker/checker.md)                                                            |
| `slang-remastered-front-end.h` and `.cpp`           | `getFrontEndName()`                                                                          |
| `slang-remastered-diagnostics.h`, `.cpp` and `.lua` | The diagnostic structs                                                                       |
| The three files whose names end in `-names.h`       | The [imported-names headers](#what-the-front-end-may-use)                                    |

`../front-end-unit-test/` holds the unit tests of the front end, and [the description of the remastered library](../slang-remastered.md#unit-tests-of-the-front-end) says how to build and run them.
