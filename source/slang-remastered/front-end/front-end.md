# The Remastered Front End

The remastered front end is the front end that the contributors to Slang Remastered are writing to replace the [legacy front end](../../slang/compiler.md#concepts).
Its task is to turn the source code of a module into IR.
This directory holds the part of that task that ends at a checked module in [the HIR](hir/hir.md), and _the front end_ means that part in this document and in the other documents of this directory.
[Lowering](../lowering/lowering.md), which builds IR from the HIR, completes the task. It is a build target of its own, because it uses the IR, which the target of the front end may not use.
The front end does not check the whole language yet.
It provides three services to the rest of the compiler:

- `getFrontEndName()`, in `slang-remastered-front-end.h`, returns its name, `remastered`.
- `checkModule`, in `checker/slang-remastered-module.h`, checks the source units of a module.
- `readStageAttributes`, in `checker/slang-remastered-stage-attributes.h`, reads the attributes of an entry point that say how a pipeline stage runs it.

Of the parts that the front end needs for its task, it holds three:

- [Its lexer](lexer/lexer.md) turns a source unit into the list of its tokens.
- [Its parser](parser/parser.md) turns the token lists of the source units of a module into [concrete syntax trees](cst/cst.md).
- [Its checker](checker/checker.md) turns the syntax trees of a module into [the HIR](hir/hir.md). At present it collects the declarations of the module, validates where each stands and which modifiers it carries, and computes the type that each declaration states. It also checks the bodies of functions and the initial values of variables, as long as they use no generic declaration.

The front end also declares the structs through which it reports diagnostics, as [Diagnostics](#diagnostics) describes.
[The shim](../shim/shim.md#compiling-a-module) calls `checkModule` for each translation unit that the remastered library compiles, and lowering reads what the checker leaves.
The unit tests of the front end and the two dump tools, `slang-remastered-dump` and `slang-remastered-ir-dump`, call the lexer, the parser and the checker as well.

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
  For the same reason, the front end imports what it uses from `Slang` one name or one nested namespace at a time, in its [imported-names headers](#what-the-front-end-may-use), and never with `using namespace Slang`.
  The project's [coding conventions](../../../docs/design/coding-conventions.md) ask for the `Slang` namespace, so that a name of the project cannot clash with a name of a program that links the compiler statically, and they record `SlangRemastered` as an exception.
  A second namespace of the project's own protects against such a clash as `Slang` does.
- **No process-wide mutable state.**
  The front end declares no variable with static or thread storage duration unless the variable is `const`.
  State that changes belongs to a value that a caller of the front end creates and owns, so that two compilations in one process, on any threads and with either front end, cannot affect each other through the front end.
- **A stated list of what it may use.**
  The front end uses the rest of the tree only as the next section allows.

## What the Front End May Use

The headers that a file of the front end may include are listed in the variable `slang_remastered_front_end_allowed_paths` in [`CMakeLists.txt`](../CMakeLists.txt), beside the front end's build target.
Each entry of the list is an _allowed path_: a header, or a directory of headers.
An _allowed header_ is a header at or under an allowed path.
The comment on an entry says what the front end is expected to need the entry for, and does not narrow the permission.

The build of the front end runs `slang-fiddle`, the tool of `tools/slang-fiddle/`, which generates code from the front end's text templates, as [Generated Code](#generated-code) describes.
A text template of the front end may load a Lua file of this directory.
It may load a Lua file of another directory only when this section names that file, and only a file under `source/`, as [Generated Code](#generated-code) requires of every Lua file that a text template loads.
This section names three such files, all in `source/slang/`, which a text template may load directly or through another Lua file:

- `slang-rich-diagnostics.h.lua` returns diagnostic definitions in the processed form from which the build generates the [diagnostic structs](#diagnostics) of the front end.
  `slang-remastered-diagnostics.lua` in this directory loads it.
- `slang-diagnostics.lua` holds the definitions, and `slang-rich-diagnostics.h.lua` loads it.
- `slang-diagnostics-helpers.lua` holds the functions that process a definition, and `slang-rich-diagnostics.h.lua` loads it as well.
  Those functions read the three files `source/compiler-core/slang-*-diagnostic-defs.h`, to check that no definition shares its diagnostic ID with a diagnostic of another name in those files.

The front end uses nothing else.
Each of the following exclusions has a reason:

- The front end does not open files, although the headers of `source/core/` would let it: its caller gives it the text of each source file.
- The front end does not use a process-wide singleton of `source/core/`, such as `StdWriters::getSingleton()` or the performance profiler that `SLANG_PROFILE` records into, because of the rule against process-wide mutable state.
- The front end uses neither the lexer nor the token types of `source/compiler-core/`, because it is to have a lexer of its own.
  Two of the allowed headers, `slang-diagnostic-sink.h` and `slang-core-diagnostics.h`, include `slang-token.h` for their own use, and the front end does not use the names that `slang-token.h` declares.
- The front end uses neither the AST nor the legacy front end, because it is to replace the legacy front end and represents programs with types of its own.
- The front end does not use the compiler's sessions, modules, and component types, or the headers that depend on them, because the code that calls the front end connects it to them.
- The front end does not use the IR.
  The headers of the IR include those of the AST and of the rest of the compiler, so [lowering](../lowering/lowering.md), which builds IR from the HIR, is a build target of its own and uses the front end through its headers.

A change that needs the front end to use something else adds it in the same change, with its purpose: a header as an entry of the list, and a Lua file of another directory in the paragraph above about text templates.

A test checks the files of the front end against the list.
The CTest test `slang-remastered-front-end-passes-check-of-uses` runs the script `extras/check-remastered-front-end-uses.py` on the `.h`, `.cpp`, and `.mm` files under this directory, and [the description of the remastered library](../slang-remastered.md#tests) says when that test exists and how a contributor runs it.
The script has two rules, and the test fails when one of those files breaks either one:

- An include directive names one of those files, an allowed header, or a header that is not in the source tree.
- The text `Slang::` appears in none of those files but the imported-names headers, not even in a comment or a string literal.

The documentation of the script states the two rules in full, and says what else the script reports.

An _imported-names header_ is a file of the front end that may hold the text `Slang::`.
The front end has three, each of which imports names from one group of allowed headers, so that a file of the front end does not include the headers of a group that it does not use:

- `slang-remastered-imported-core-names.h` imports the names of `source/core/`, such as `String` and `List`.
- `slang-remastered-imported-source-loc-names.h` imports the names of source locations and of the source manager.
- `slang-remastered-imported-diagnostic-names.h` imports the names of the diagnostic sink and of the `DiagnosticInfo` objects.

Between them, the imported-names headers import, into `SlangRemastered`, each name or nested namespace of `Slang` that a file of the front end writes, with a using-declaration or a namespace alias.
A using-declaration needs the declaration that it names, so an imported-names header includes each allowed header that declares something that it imports, and a file that includes it needs no other header for an imported name.
A file of the front end that uses an imported name includes the imported-names header that imports it, and writes the name without `Slang::`.
The allowed headers declare many more names than the front end uses, and the imported-names headers record which names of `Slang` the files of the front end write: a using-declaration records one name, and a namespace alias records that the front end uses a nested namespace, and not which names of that namespace.
A change that makes a file of the front end write another name of `Slang` adds the name to an imported-names header, and a change that removes the last use of an imported name removes its import.
The imported-names headers also import each name of `Slang` that only a [generated file](#generated-code) of the front end writes, such as `Severity`, with a comment that says so, because a search of the `.h` and `.cpp` files of the front end does not find that use.
The imported-names headers record nothing that an allowed header declares outside `Slang`, such as a macro, or a name that `include/slang.h` declares in the global namespace or in the namespace `slang`.

A pass of the test does not show that the front end uses nothing else:

- The script reads the files that it checks as text, and its documentation lists what it does not find in them, such as the using-directive `using namespace Slang;`, which the rule about the front end's namespace forbids, and a name of `Slang` that a file writes after that directive.
- The script reads no Lua file and no [generated file](#generated-code), so the test reports nothing that the code of a Lua file puts into a generated file.
- The script does not read what an allowed header declares or goes on to include.
  The test reports a header that an exclusion above rules out, such as a header of the AST, only where a file of the front end includes it directly, and nothing checks a use of what an allowed header brings in, such as a function of `source/core/` that opens a file.
- The comment on the variables `<target>_source_tree_include_directories` in `CMakeLists.txt` says which include directories the test gives the script, and what the script does not find for that reason, such as a generated file that a file of the front end includes.
- The script does not report an include of a header in a directory that it is not given, and nothing checks that the test gives the script every include directory of the front end's target that is in the source tree.
  The test `slang-remastered-front-end-check-of-uses-reports-unlisted-header` checks one of those directories, `source`: it gives the script the same include directories and the same list, on a file that includes a header of `source/compiler-core/` that the list does not allow, and the script reports that include only when `source` is among the directories.
- Nothing checks that the test gives the script any imported-names header, and the script does not apply its second rule without one.
- Nothing checks which Lua files a text template of the front end loads.

The linker reports little of what the test does not find.
`slang-remastered-front-end` links only `core` and `compiler-core`, the libraries that own the listed headers of `source/core/` and `source/compiler-core/`, and two targets that stand for code that `slang-fiddle` generates: `slang-fiddle-output`, for the declarations that the tool generates for `slang-diagnostic-infos.h`, and `slang-remastered-front-end-fiddle-output`, for the [generated files](#generated-code) of the front end itself.
It links both of those targets publicly, because a header of the front end can include a file that `slang-fiddle` generates, and a target that includes such a header then needs the include directory of that generated file, which it gets through the front end: [Generated Code](#generated-code) gives the case of the front end's own generated files, and `slang-remastered-imported-diagnostic-names.h` includes `slang-diagnostic-infos.h` and with it the generated file for which the front end links `slang-fiddle-output`.
What the front end links does not enforce the list: `compiler-core` owns more headers than the list names, `slang-fiddle-output` gives the include directory of the code that `slang-fiddle` generates from every `.h` and `.cpp` file of `source/slang/`, a static library is not linked when it is built, and the include path that `core` provides reaches every directory under `source/`.
A use of something that is off the list therefore compiles, and it links into the remastered library whenever that library defines what was used.
`slang-remastered-front-end-unit-test`, the executable that runs the unit tests of the front end, links the front end without the [common objects](../../slang/compiler.md#concepts), so there the linker reports a use of something that only the common objects define, once a unit test needs the object file that holds the use.
The linker does not report a use of a `DiagnosticInfo` object, which the list allows, because the build compiles `source/slang/slang-diagnostic-infos.cpp` into the executable.

The [diagnostic structs](#diagnostics) of the front end refer to the `DiagnosticInfo` objects that the allowed header `source/slang/slang-diagnostic-infos.h` declares, so a binary that links the front end needs the definitions of `source/slang/slang-diagnostic-infos.cpp`: the remastered library has them in the common objects, and the build of a binary without the common objects has to compile that file into the binary.
The front end's public link of `slang-fiddle-output` gives such a binary the include directory of the generated code that the file includes.

## Generated Code

The fork's design has the definitions of tree nodes and of tokens written in a schema, from which a generator produces their C++ code by filling in templates ([Design Principles](../../../docs/remastered/README.md#design-principles), "Definitions in schemas").
The front end's generator is `slang-fiddle`, which [its README](../../../tools/slang-fiddle/README.md) describes.
The tool has two services, and the front end uses one of them, text templates.
A _text template_ is a part of a source file that holds C++ text mixed with Lua code, which the tool evaluates to produce C++ code.
Each schema of the front end is a Lua file, which a text template loads.
The front end does not use the tool's other service, which parses the C++ declarations that are marked with the `FIDDLE()` macro, because the same principle excludes it.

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
  The failure keeps the front end and its unit tests from depending on the parsing of C++ declarations, which that principle excludes.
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

## Diagnostics

`source/slang/slang-diagnostics.lua` is the Lua catalog of diagnostics: each of its definitions gives a diagnostic its diagnostic ID, its severity, and its messages.
The compiler has other catalogs as well, which are C++ files in `source/compiler-core/` and define the lexer's diagnostics among others, and the build generates no struct for the diagnostics of those.

The remastered front end reports a condition under the diagnostic ID under which the legacy front end reports it ([Design Principles](../../../docs/remastered/README.md#design-principles), "Shared diagnostic IDs").
A condition is the same only where both languages make it the same thing: the legacy lexer warns that it reads `0755` as an octal literal, and the lexer of the remastered front end rejects that literal, so the two report under different IDs.
The front end goes further for a diagnostic of the Lua catalog and reports it from the same definition, so that the diagnostic has one wording as well as one diagnostic ID, whichever front end reports it.

The build generates two families of diagnostic structs from the Lua catalog, with one struct of each family for each definition:

- The structs of `Slang::Diagnostics`, which `source/slang/slang-rich-diagnostics.h` declares, hold a pointer to an AST node or to an IR instruction for each parameter and each location to which a definition gives the type of one, such as `Decl`.
  The front end cannot use them, because that header includes a header of the AST, which the front end does not use.
- The structs of `SlangRemastered::Diagnostics`, which `slang-remastered-diagnostics.h` declares, hold text and source ranges.
  The front end reports each diagnostic of the Lua catalog through them.
  A diagnostic that a C++ catalog defines has no struct, and the front end reports it as the rest of the compiler does, with its `DiagnosticInfo` object, from the header that declares the `DiagnosticInfo` objects of that catalog.

A contributor reports a diagnostic of the Lua catalog from the front end in three steps:

1. If no catalog defines the diagnostic, add a definition to `source/slang/slang-diagnostics.lua`.
   [The guide to diagnostics](../../../docs/diagnostics.md) describes the form of a definition.
   A diagnostic that only the remastered front end reports is defined there as well.
2. Build the front end.
   The build generates the structs again before it compiles the files of the front end.
3. Fill in the struct of `SlangRemastered::Diagnostics`, and pass it to the diagnostic sink:

   ```cpp
   sink->diagnose(Diagnostics::UnknownLanguageVersion{.version = versionText, .location = versionRange});
   ```

The comment at the top of `slang-remastered-diagnostics.h` says how the fields of a struct follow from its definition.
A struct has a text field, which is a `String`, for the text that a message shows in place of an interpolation, and a range field, which is a `SourceRange`, for each location, whatever type the definition gives a parameter or a location.
The structs hold text because both front ends report through the definitions of one catalog, and a definition cannot name a type of one of them, such as a `DeclBinding` or a `Value`.
The code that reports a diagnostic therefore turns each thing that the diagnostic is about, such as a declaration or a type, into text itself.
The rest of the compiler produces that text from an AST node or an IR instruction, in the code that the build generates from `source/slang/slang-rich-diagnostics.cpp`, and nothing checks that the two texts agree: a diagnostic has one wording in both front ends only where the code of the remastered front end supplies the same text for the same thing.

`DiagnosticSink::diagnose` calls two member functions of the struct that it takes, which the build generates for each struct from the text template in `slang-remastered-diagnostics.cpp`: `toGenericDiagnostic()`, which returns the diagnostic in the form in which a sink takes it, and `getInfo()`, which gives the `DiagnosticInfo` object of the diagnostic.
The lexer reports a diagnostic of the Lua catalog through its struct, and a diagnostic of a C++ catalog with its `DiagnosticInfo` object.
The parser reports every diagnostic through its struct.
The checker does so as well, and holds the diagnostics of each run of an analysis in a buffer until the run ends, as [its description](checker/checker.md#how-the-analyses-run) says.

## Decomposition and Ownership

`slang-remastered-front-end.h` declares `getFrontEndName()`, and `slang-remastered-front-end.cpp` defines it.
The headers of [the checker](checker/checker.md) declare the other two services of the front end.
The three files whose names end in `-names.h` are the [imported-names headers](#what-the-front-end-may-use).
`slang-remastered-diagnostics.h` declares the diagnostic structs, `slang-remastered-diagnostics.cpp` defines their member functions, and `slang-remastered-diagnostics.lua` describes the structs to the templates in those two files.
`lexer/` holds [the lexer](lexer/lexer.md), which turns a source unit into the list of its tokens.
`cst/` holds [the concrete syntax tree](cst/cst.md), the form in which the front end holds the syntactic structure of a source unit.
`parser/` holds [the parser](parser/parser.md), which builds the trees of the source units of a module.
`hir/` holds [the HIR](hir/hir.md), the form in which the front end holds a module that has been checked, which at present is the declarations of the module, the values that describe them, the checked expressions and statements of their bodies, and the facts that the checker has computed about them.
`checker/` holds [the checker](checker/checker.md), which creates the HIR from the trees of a module.
`../front-end-unit-test/` holds the unit tests of the front end, and [the description of the remastered library](../slang-remastered.md#unit-tests-of-the-front-end) says how to build and run them.
