# The Compiler

The compiler implements the Slang language and its compilation services.
It preprocesses and parses programs, checks their meaning, translates them into IR, specializes and transforms that IR, and emits code for the requested targets.
It also provides type layout, parameter binding, reflection, serialization, and the language server's understanding of Slang programs.

`source/slang/` contains the compiler implementation rather than the entire Slang project.
The [source organization strategy](../../docs/design/source-organization.md) describes the conventions used by this document and its children.
The [compiler overview](../../docs/design/overview.md) provides a longer explanation of the compilation model and pipeline.

## Concepts

- A _translation unit_ groups the files checked together as a program module.
- A _component type_ represents a composable unit of compilation, such as a module, an entry point, or a specialization.
- A _target_ identifies the requested output format and the capabilities available for that output.
- The [AST](ast/ast.md) represents both unchecked and checked Slang programs, including their types and compile-time values.
- The [IR](ir/ir.md) represents programs in the form used for linking, specialization, optimization, and target legalization.
- The _legacy front end_ comprises the four concerns that turn the source code of a module into IR: the [preprocessor](preprocessor/preprocessor.md), the [parser](parser/parser.md), [semantic checking](semantic-checking/semantic-checking.md), and [lowering to IR](lower-to-ir/lower-to-ir.md).
  The contributors to this fork of Slang, which is called Slang Remastered, are writing a new front end to replace those four, and the word "legacy" tells the existing front end apart from the new one, which is the [remastered front end](../slang-remastered/front-end/front-end.md).
  The [compiler overview](../../docs/design/overview.md) uses "front end" more widely: its front end begins with lexing, which is in `source/compiler-core/`, and ends with layout and binding, which is a concern of its own here.
  The names of `FrontEndCompileRequest`, `FrontEndEntryPointRequest`, and `FrontEndPreprocessorHandler` use the word in that wider sense, and do not mark those classes as part of the legacy front end.
- The _legacy front-end objects_ are the object files that the build compiles from the legacy front end, and from two further concerns: the [language server](language-server/language-server.md), which works only with the legacy front end, and the [description of the legacy front end](legacy-front-end-description/legacy-front-end-description.md), which a library has to link exactly when it holds the legacy front end.
- The _common objects_ are the object files that the build compiles from every other part of the compiler.
- A library _holds_ a front end when it links the object files of that front end.
  A library holds the legacy front end when it links the legacy front-end objects.
- The _legacy library_ is the library that the `slang` target builds, which holds the legacy front end.

## Dependencies

- `source/core/` supplies containers, memory management, files, strings, and platform services shared by the implementation.
- `source/compiler-core/` supplies lexing, tokens, source locations and source management, diagnostic sinks, artifacts, downstream compiler integration, and protocol infrastructure.
  These services retain their existing ownership outside this directory.
- `include/` defines the public interfaces implemented by the compiler.
- The standard modules and preludes supply built-in declarations and target support used during compilation.

## Decomposition

The children below describe responsibilities, rather than independent libraries or enforced layers.
All are directly under `source/slang/`; this initial organization does not introduce deeper directories.

| Concern                                                                                      | Services                                                                |
| -------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------- |
| [Parser](parser/parser.md)                                                                   | Construct the program AST from tokens and parse deferred bodies.        |
| [Preprocessor](preprocessor/preprocessor.md)                                                 | Expand macros and process includes and conditional directives.          |
| [AST](ast/ast.md)                                                                            | Represent and manipulate unchecked and checked programs.                |
| [Semantic Checking](semantic-checking/semantic-checking.md)                                  | Resolve names and establish the meaning and validity of programs.       |
| [Lowering to IR](lower-to-ir/lower-to-ir.md)                                                 | Translate checked programs and specialization information into IR.      |
| [IR](ir/ir.md)                                                                               | Define, build, inspect, and manipulate the intermediate representation. |
| [IR Passes](ir-passes/ir-passes.md)                                                          | Analyze, validate, link, specialize, and transform IR programs.         |
| [Emission](emission/emission.md)                                                             | Produce target code from the representations prepared for emission.     |
| [Layout and Binding](layout-and-binding/layout-and-binding.md)                               | Lay out types and bind program parameters for a target.                 |
| [Serialization](serialization/serialization.md)                                              | Read and write compiler representations and module containers.          |
| [Language Server](language-server/language-server.md)                                        | Answer editor requests using program and workspace information.         |
| [Legacy Front-End Description](legacy-front-end-description/legacy-front-end-description.md) | Describe the legacy front end to the common objects.                    |

## Ownership Notes

The files directly in this directory retain compiler services whose decomposition has not been introduced here.
They include public API implementation, compilation requests and sessions, module and component composition, compiler options, capabilities and profiles, reflection, diagnostics, built-in module construction, documentation generation, and repro support.
Their location does not make those responsibilities a single additional concern.

Some files at this level also coordinate several children.
For example, `slang-code-gen.cpp` and `slang-emit.cpp` arrange processing and emission rather than implementing only one concrete emitter.
Those files remain at this level rather than being split to complete the directory map.

The dependency graph still contains cycles and dependencies on implementation details in neighboring directories.
For example, the parser uses semantic lookup, and semantic checking invokes the parser for deferred bodies.
The AST representation also uses checking services in some operations.
The child descriptions record these relationships; moving the files does not change them or impose a new visibility policy.

The build compiles the compiler as the two sets of object files that [Concepts](#concepts) defines.
`CMakeLists.txt` in this directory lists the directories whose files become the legacy front-end objects, in the `slang-legacy-front-end-objects` target, and compiles every other file under `source/slang/` into the `slang-common-objects` target.
A directory is on that list when its concern is part of the legacy front end, works only with the legacy front end, or has to be linked exactly when the legacy front end is.
The language server is on the list for the second reason: it is written against the legacy parser and checker throughout.
The description of the legacy front end is on the list for the third reason.
The two sets are not layers.
The common objects depend on functions that the listed directories define, so a library that holds a different front end has to define each of those functions itself.
Some of those functions serve purposes that have nothing to do with a front end, such as `isInterfaceType()`, which tests whether a type is an interface.
The definitions of such functions are in the listed directories only because of the files in which they were written, and belong among the common objects.
The legacy library links both sets.
