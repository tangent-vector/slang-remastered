# The Description of the Legacy Front End

This directory contains the description by which a library reports that it [holds](../compiler.md#concepts) the [legacy front end](../compiler.md#concepts).
The legacy front end itself is in the directories of its four concerns: the [preprocessor](../preprocessor/preprocessor.md), the [parser](../parser/parser.md), [semantic checking](../semantic-checking/semantic-checking.md), and [lowering to IR](../lower-to-ir/lower-to-ir.md).

## Concepts

A _front-end description_ is a `FrontEndDesc`, which `../slang-front-end.h` declares and documents.
The description of the legacy front end gives it the name `legacy`, and says that it can compile source code, that the common objects preprocess and parse the source files of a translation unit before it checks them, and that it has builtin modules.

## Dependencies

- `../slang-front-end.h` declares `FrontEndDesc`, and the function `getFrontEndDesc()`, which each library defines once.

## Decomposition and Ownership

`slang-legacy-front-end-desc.cpp` defines `getFrontEndDesc()` for a library that holds the legacy front end.
The build compiles this directory into the [legacy front-end objects](../compiler.md#concepts).
A library that links those object files therefore reports the legacy front end, and a library that holds a different front end has to define `getFrontEndDesc()` itself.

The definition has a directory of its own for two reasons.
The build divides the files of `source/slang/` between the two sets of object files by directory, so the definition cannot be a file of `source/slang/` itself, which would make it a common object.
The definition describes the legacy front end as a whole, so it belongs to none of the four concerns of that front end.

`../slang-front-end.h` declares one more function that each library defines for its front end, `createBaseLanguageModuleInScope()`.
The legacy front end's definition of it is part of the [parser](../parser/parser.md), in `../parser/slang-parser.cpp`, because the members that it gives the module are the parser's syntax declarations.
