# The Shim

The shim lets the compiler's [common objects](../../slang/compiler.md#concepts) work with the [remastered front end](../front-end/front-end.md).
The common objects were written against the [legacy front end](../../slang/compiler.md#concepts) and use its functions directly.
The [remastered library](../slang-remastered.md) links the common objects without the [legacy front-end objects](../../slang/compiler.md#concepts), so each function of the legacy front-end objects that the common objects use needs another definition, and the shim contains those definitions.

## Concepts

The common objects _use_ a function when they call it, when they store its address, or when a class of theirs inherits it as a virtual function.
The linker needs a definition of every function that the common objects use, whether or not the running compiler ever reaches the use.

The boundary between the common objects and a front end is drawn by the linker.
The common objects use a function by name, the [legacy library](../../slang/compiler.md#concepts) links the definition of that function from the legacy front-end objects, and the remastered library links the shim's definition.
Nothing in the running compiler selects a front end: the common objects call no interface that could lead to one front end or the other.

A definition in the shim is of one of two kinds:

- A definition that _provides the service_ of its function does for the remastered front end what the declaration of the function promises.
- A _stub_ does not provide the service of its function.
  When a stub is called, it raises an internal error whose message names its function.

The list of stubs is meant to be exactly the functions of the legacy front-end objects that the common objects use and whose service the shim does not provide, and two things keep it so:

- The build keeps the list complete.
  The linker cannot link the remastered library and its `slangc` when the common objects use a function that has no definition.
- Two rules for editing the list keep it free of stubs that nothing needs.
  The build reports one kind of unneeded stub: the linker rejects a second definition of a function that the common objects have come to define themselves.
  Nothing reports a stub whose last use has gone.
  The comment at the top of `slang-remastered-shim-stubs.cpp` states the rules.

## Dependencies

- The [remastered front end](../front-end/front-end.md) supplies the name by which the library reports its front end.
- [The compiler](../../slang/compiler.md) supplies the headers that declare the functions that the shim defines.
  Some of those headers belong to the directories of the legacy front-end objects.
  The shim includes such a header only for the declarations of the functions that it defines, and calls nothing that the header declares.

The shim is compiled with the same options as the common objects, and its definitions are in the `Slang` namespace, because they are definitions of functions that the compiler's headers declare.

## Definitions That Provide a Service

`source/slang/slang-front-end.h` declares the two functions that every library defines for the front end that it holds, and states the contract of each.
The shim's definitions of them provide their service:

- `getFrontEndDesc()`, in `slang-remastered-shim-front-end-desc.cpp`, describes the remastered front end: its name is `remastered`, and its two properties, `canCompileSource` and `hasBuiltinModules`, are false.
- `createBaseLanguageModuleInScope()`, in `slang-remastered-shim-base-language-module.cpp`, gives a global session a base-language module with no members.

The common objects check each of the two properties before they call a function that works only when the property is true:

- When `hasBuiltinModules` is false, the code that creates a global session loads no builtin module.
- When `canCompileSource` is false, `FrontEndCompileRequest::parseTranslationUnit()` reports the diagnostic `front-end-cannot-compile-source` and returns before it calls a function for compiling source code.

The two checks do not keep a program that calls the library away from every stub.
[What the Remastered Library Does](../slang-remastered.md#what-the-remastered-library-does) says which calls end in a stub.

## Stubs

`slang-remastered-shim-stubs.cpp` contains every stub, in the groups below.
Each group contains the stubs that one change to the compiler would make unnecessary, and the last paragraph of each group describes that change.
None of those changes has been made.

A stub is in a group by a judgment of which change removes it, and no rule about the function alone decides it.
A new stub goes into the group whose change would remove it, or into a new group when no described change would.

### Functions to Move into the Common Objects

The legacy front end's definition of each of these functions is expected to need nothing else from the legacy front-end objects, so that it can move into the common objects as it is.
One fact supports the expectation: no definition names the checker's `SemanticsVisitor` in its own body.
A helper that a definition calls can still call the checker.
The functions include the following kinds:

- Functions that inspect or build parts of the AST, such as declarations, types, witnesses, modifiers, scopes, and lookup results
- Functions that register builtin declarations
- Functions that describe or compose a checked program, such as the parts of `Module`, `EntryPoint`, and `ComponentType` that collect shader parameters and requirements
- `isDeclKeyword()`, which tests whether a string is a declaration keyword, and which the language server defines

A stub of this group is removed by moving the definition of its function into the common objects.
When a helper of the definition calls the checker, the remastered library does not link once the definition has moved, because the helper has no definition.
The function then belongs to the next group.

### Functions to Separate from the Checker

The legacy front end's definition of each of these functions can call the checker, in its own body or through a helper.
The group contains two functions at present.
Each of them answers a question about a declaration: its definition can have the checker check the declaration first, through an optional `SemanticsVisitor`, and the common objects ask the question without a visitor.

A stub of this group is removed by separating the part of the definition that the common objects need from the part that calls the checker, and moving the first part into the common objects.

### Compiling a Module from Source Code

These functions are the steps by which the legacy front end turns the source code of a translation unit into a checked module and its IR: preprocessing, parsing, checking, and lowering to IR.
The group includes three functions of the preprocessor that `FrontEndPreprocessorHandler`, a class of the common objects, uses.
The class derives from `PreprocessorHandler`, and so uses the two virtual functions of that class, `handleEndOfTranslationUnit()` and `handleFileDependency()`.
Its own `handleEndOfTranslationUnit()` calls `findMacroValue()` to read the values of macros when preprocessing ends.
`FrontEndCompileRequest::parseTranslationUnit()` rejects source code before the common objects call any function of this group.

The stubs are removed by replacing the uses of the separate steps with a call to one operation, which compiles a module from source code and which each library defines for its own front end.
The stub for `preprocessSource()` needs a second change as well, because the common objects also call that function when they parse a string for a user who composes a program.
That stub remains until the stubs for [checking during composition](#checking-during-composition) are removed.

### Assembling the Program of a Compile Request

These functions check the entry points of a compile request, and assemble a program from the modules and entry points that the request compiled.
A compile request calls them even when it has no translation unit, so the check in `parseTranslationUnit()` does not keep a compile request away from them.

The stubs are removed by a change to the compile-request API of the remastered library: either the library stops offering that API, or it gets its own definitions of these functions.

### Reading a Serialized AST

The reader of a serialized AST stores the address of `parseSimpleSyntax()` as the parser callback of every syntax declaration that it reads, and does not call the function.
The remastered library has no builtin modules, so it reads a serialized AST only when a user gives it a module that the legacy front end compiled.

The stub is removed by moving the reader of a serialized AST behind an operation that each library defines.
The remastered library's definition of that operation rejects a serialized module that a different front end compiled, so the remastered library no longer links the reader.

### Finding and Validating Entry Points

These functions look up a function of a checked module by name, and check that it can serve as an entry point for a pipeline stage.

The stubs are removed by giving the remastered library its own way to find and validate the entry points of a module that the remastered front end compiled.

### Checking During Composition

When a user of the API composes a program, the common objects parse and check small pieces of code: the name of a type or of a function that is given as a string, and the arguments that specialize a module, an entry point, or a generic.
These functions are the parser and checker operations that the common objects call in order to do so.
The common objects also call `preprocessSource()` for the same purpose, whose stub is in the group for compiling a module.

The stubs are removed in two steps, which together are the change of this group.
The code that calls the checker moves out of the common objects and into the legacy front-end objects, behind operations that each library defines.
The remastered library then gets its own definitions of the operations that it supports.

### Lowering During Composition

These functions lower to IR what a composed program has beyond its compiled modules: the arguments of a specialized component type, a type conformance, and the layout that a target gives the program's parameters.

The stubs are removed in the same two steps as the stubs for checking during composition.
