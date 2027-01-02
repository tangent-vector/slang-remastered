# Slang Remastered

Slang Remastered is an experimental fork of [Slang](https://github.com/shader-slang/slang): of the language, of its compiler, and of its specification.
The fork exists to try out designs for the language, and for the front end of its compiler, that cost too much to try in a compiler that must keep existing code working.
Theresa Foley (`tangent-vector` on GitHub) maintains the fork and decides its design.

The fork left the history of the Slang project at release `v2026.24.2`, which this document calls the _fork point_, and it does not merge the Slang project's later changes.
The fork promises no compatibility with HLSL, with GLSL, with the Slang project's language, API, or serialized modules, or with its own earlier commits.

## The Compiler

The compiler works in three steps:

- The _front end_ compiles the source code of one module to the Slang IR.
  It lexes, parses, and checks the module, lowers the checked module to IR, and runs the IR passes that apply to a single module.
- _Composition_ assembles a program from compiled modules, computes the layout of the program for a target, and answers reflection queries.
- The _back end_ links the IR of the modules of a program, specializes and legalizes the linked IR, and emits code for one target.

The Slang project's documents use "front end" in a wider sense, which includes the computation of layout.

The repository holds two front ends, which accept two languages:

- The _legacy front end_ is the front end that the fork inherited: the lexer and the preprocessor, the parser, the AST, the checker, the lowering from the AST to IR, and the core module.
  It accepts the _legacy language_, which began as the Slang project's language at the fork point.
- The _remastered front end_ is written from scratch, in [`source/slang-remastered`](../../source/slang-remastered/slang-remastered.md).
  It accepts the _new language_, which the fork designs.
  It holds the lexer, the parser and the checker of the new language and the declarations of its diagnostics, and a step beside it lowers a checked module to IR.
  The compiler does not yet compile a module with it.

The build produces one compiler library for each front end, and both libraries contain the same code for composition and for the back end.
[The description of the remastered library](../../source/slang-remastered/slang-remastered.md) says how the two libraries differ and how to build and test each.

The _common subset_ of the two languages is the source code that is valid in both and that means the same thing in both.
A test whose source code is in the common subset can run with both front ends, which makes the legacy front end a reference for the remastered one.
A difference between the two outcomes of such a test is a question to settle, and it does not show by itself which front end is wrong.

The back end has two targets: SPIR-V, which the back end emits directly from IR, and host code, which the back end generates through LLVM.

## The Specification

[`spec/`](../../spec) holds the specification, with its chapters in `spec/specification/` and the Slang project's feature proposals in `spec/proposals/`.
Its starting text is a working draft of the Slang project's specification, from commit `64d4027` of the `tfoley/jargon` branch of `shader-slang/spec`.

That draft describes the Slang project's language.
A passage of the specification defines the new language once the remastered front end implements the feature that the passage describes, and until then the passage is _inherited draft_.
Where the remastered front end and such a passage disagree, the passage is the definition.

## Design Principles

The following principles guide the design of the fork.
They state aims, and the maintainer weighs them against each other where they pull apart.

- **Compatible IR.**
  The remastered front end produces IR from the instructions and decorations that the IR had at the fork point, so that the Slang project could adopt the front end into its own compiler.
- **One front end per program.**
  One front end compiles every module of a program, its core module included, and the compiler never links IR from both front ends.
- **A large common subset.**
  A test is written in the common subset where it can be.
  The legacy front end can learn a construct of the new language so that tests stay in the common subset.
- **A stable legacy front end.**
  The legacy front end is a reference, and not a codebase to improve.
  It changes in order to keep building after a removal elsewhere in the compiler, or in order to widen the common subset.
- **Shared diagnostic IDs.**
  Where the legacy front end has a diagnostic for a condition, the remastered front end reports that condition under the same diagnostic ID, so that one test can state what it expects from both front ends.
  A diagnostic of the legacy front end for a special case is the exception, as one about a single type of the core module is: where the remastered front end handles the case by a general rule, it reports the diagnostic of that rule.
- **Specification with implementation.**
  A feature enters the remastered front end together with the text of the specification that defines it.
- **Grammar before parser.**
  The maintainer settles the grammar of a construct before anyone writes parser code for the construct.
- **Definitions in schemas.**
  The remastered front end defines its lexemes, its tree nodes, its syntax declarations, its operators, and its diagnostics in schema files, from which a generator produces C++ code.
  No tool parses the C++ source code of the remastered front end in order to find definitions.
- **A separable front end.**
  The remastered front end is a build target of its own, in a C++ namespace of its own.
  The definition of that build target lists what the front end uses from the rest of the source tree, and the front end keeps no mutable state that a whole process shares.
