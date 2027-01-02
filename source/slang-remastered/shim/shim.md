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

The _program layer_ is the part of the common objects that assembles a program from modules, lays out its parameters, and describes it to a user.
The program layer reads the declarations of a module from the AST.

## Dependencies

- The [remastered front end](../front-end/front-end.md) supplies the name by which the library reports its front end and the check of a module.
  It also supplies what the shim reads of a checked module: the declarations and their types, the [core types](../front-end/hir/hir.md#core-types) among those types, the stage attributes of an entry point, and the system value and the rate of a parameter.
- [Lowering](../lowering/lowering.md) supplies the IR of a checked module.
- [The compiler](../../slang/compiler.md) supplies the headers that declare the functions that the shim defines.
  Some of those headers belong to the directories of the legacy front-end objects.
  The shim includes such a header for the declarations of the functions that it defines and of functions that the common objects define, and calls no function that only the legacy front-end objects define.
- The compiler also supplies the parts of the common objects that the shim uses to connect a checked module to the rest of the compiler: the builders of the AST and of the IR, the mangled names of the declarations of the AST, the per-module IR pipeline, the lowering of a program layout to IR, and the classes that represent a program, such as `Module` and `EntryPoint`.

The shim is compiled with the same options as the common objects, and its definitions are in the `Slang` namespace, because they are definitions of functions that the compiler's headers declare.

## Definitions That Provide a Service

`source/slang/slang-front-end.h` declares the two functions that every library defines for the front end that it holds, and states the contract of each.
The shim's definitions of them provide their service:

- `getFrontEndDesc()`, in `slang-remastered-shim-front-end-desc.cpp`, describes the remastered front end: its name is `remastered`, it reads the source files of a translation unit itself when it checks the translation unit, and it has no builtin modules.
- `createBaseLanguageModuleInScope()`, in `slang-remastered-shim-base-language-module.cpp`, gives a global session a base-language module that declares the base types of the AST, such as `void` and `int`, and the types of the AST that the shim describes a type of the remastered front end with:
  - The array and the vector
  - The two structured buffers
  - The constant buffer, with the type that names its default layout rules
  - The parameter block
  - The two byte address buffers
    The AST builder finds such a type through its declaration, whenever the common objects or the shim ask it for the type.
    The shim asks for the result type of an entry point and for the type of a parameter.

The common objects read two properties of the description before they call a function that works only for some front ends:

- When `hasBuiltinModules` is false, the code that creates a global session loads no builtin module.
- When `readsSourceWhenChecking` is true, `FrontEndCompileRequest::parseTranslationUnit()` returns before it calls a function of the preprocessor or of the parser, and a compile request that asks for the result of preprocessing fails with a diagnostic.

The two properties do not keep a program that calls the library away from every stub.
[What the Remastered Library Does](../slang-remastered.md#what-the-remastered-library-does) says which calls end in a stub.

### Compiling a Module

`slang-remastered-shim-compile.cpp` defines the functions through which the common objects have a front end compile a translation unit, find the entry points of its module, and assemble the program of a compile request:

| Function                                               | What the shim's definition does                                                                                                                                                                                                                     |
| ------------------------------------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `checkTranslationUnit()`                               | Runs `checkModule` of the remastered front end on the source files of the translation unit, and declares the program parameters and the entry points of the module in the AST.                                                                      |
| `generateIRForTranslationUnit()`                       | Runs `lowerModule` on the checked module, and then the per-module IR pipeline, which the legacy front end runs on its modules as well.                                                                                                              |
| `findAndValidateEntryPoint()`                          | Finds an entry point of a module by its name, among the declarations that `checkTranslationUnit()` added, and reconciles the stage that the request names with the stage that the entry point states.                                               |
| `validateEntryPoint()`                                 | Reports nothing, which is less than its declaration promises. `checkTranslationUnit()` has reported each entry point that the shim cannot describe, and the shim judges nothing else about an entry point.                                          |
| `createSpecializedGlobalComponentType()`               | Returns the unspecialized program of the global scope, reports a global specialization argument as not supported, and gives a request that names no entry point an entry for each entry point that the front end found.                             |
| `createSpecializedGlobalAndEntryPointsComponentType()` | Composes the program of the global scope with the entry points, as they are, and reports a specialization argument for an entry point as not supported.                                                                                             |
| `TargetProgram::createIRModuleForLayout()`             | Builds the IR module that holds the layout of a program, with `lowerProgramLayoutToIR()` of the common objects. For each declaration that the layout names, it gives that function an instruction that imports the mangled name of the declaration. |

The shim does not judge whether the stage of an entry point has the system value that a parameter names, because the remastered front end declares no system values that it could look the name up among.
The back end reports a system value that it does not know when it generates code for a target, and that report has no location in the source code.

The program layer reads the declarations of a module from the AST, which the remastered front end does not produce.
`checkTranslationUnit()` therefore _describes_ to the program layer each declaration of the module that the program layer has to see: it adds to the module declaration a declaration of the AST that stands for the declaration of the module.
Those declarations are the program parameters and the entry points:

- Each program parameter becomes a variable declaration of module scope, which the program layer takes as a shader parameter of the module.
  The declaration has the modifier that the legacy parser gives a `param` declaration, without which the program layer warns about a shader parameter.
- Each entry point becomes a function declaration with the result type `void`, and with a parameter declaration for each parameter of the entry point.

The declaration of an entry point carries the stage that the `[shader(...)]` attribute of the entry point names and, when the entry point has a `[numthreads(...)]` attribute, its thread group size.
A compute entry point without a `[numthreads(...)]` attribute gets no thread group size from the shim, and the back end then gives it one thread along each axis.
The declaration of a parameter carries what the program layer reads from a parameter of the legacy language: the modifier `uniform` for a parameter with the rate modifier `@Uniform`, and a semantic for a parameter with the attribute `[SystemValue(...)]`.
The name of the semantic is `SV_`, then the name of the system value, and then the index when the attribute states one.

The program layer lays out a parameter by its type, so the declaration of each parameter, of a program or of an entry point, has a type of the AST.
`tryGetASTTypeOfType()` gives the type of the AST that describes a type of the remastered front end, and the shim can describe the following types:

- A scalar [core type](../front-end/hir/hir.md#core-types)
- An array type or a vector type whose element count is a constant, and whose element type the shim can describe; the element type of a vector type must be a scalar core type
- A structured buffer type or a parameter group type whose element type the shim can describe
- A byte address buffer type
- A struct of module scope of the module, without generic parameters, when the shim can describe the type of each of its fields, and no such type leads back to the struct itself

For such a struct, the shim adds a struct declaration to the module declaration, with a variable declaration for each field.

The shim reports a program parameter whose type it cannot describe as not supported yet, and the report names the part of the type that the shim cannot describe.
It declares no function for an entry point that it cannot describe, and reports these kinds of entry point as not supported yet:

- An entry point that has no `[shader(...)]` attribute
- An entry point of the geometry stage or of the mesh stage
- An entry point that has generic parameters
- An entry point with a parameter that the shim cannot describe

The shim reports each parameter of an entry point that it cannot describe, and it cannot describe these kinds of parameter:

- A parameter of another passing mode than `in`
- A parameter whose type the shim cannot describe
- A parameter that has both the rate modifier `@Uniform` and the attribute `[SystemValue(...)]`
- A parameter whose type holds a structured buffer, a byte address buffer or a parameter group, and that has no rate modifier `@Uniform`
- A parameter of a compute entry point that has neither the rate modifier `@Uniform` nor the attribute `[SystemValue(...)]`

A parameter of an entry point is a uniform parameter, or a varying input of the stage: a system value, or an input that the program defines, which the program layer lays out by its type alone.
The compute stage has no varying input that a program defines, so a parameter of a compute entry point with neither the rate modifier nor the attribute could be nothing but a uniform parameter, which the legacy language makes of it.
The remastered language states no such rule, so the shim reports the parameter.

Two more kinds of entry point get no declaration, and each has a diagnostic of its own.
The shim reports a `[shader(...)]` attribute that names no stage with the `unknown-stage-name` diagnostic.
The functions of the remastered front end that read the attributes of an entry point and of its parameters report an attribute whose arguments they cannot read, and the shim reports nothing more about the entry point or the parameter that has the attribute.

`checkTranslationUnit()` also reports a literate source file as not supported yet, because the remastered front end does not extract the code from such a file.

A `Module` keeps what the check produced, which is the compile scope and the checked module, as the state that it holds for its front end.
`generateIRForTranslationUnit()` and the search for an entry point read that state.
A module that the library loaded from its serialized form has no such state, and the search for an entry point reports such a module as not supported.

`generateIRForTranslationUnit()` gives lowering a record for each entry point of the translation unit.
Those are the entry points that the compile request names or, for a request that names none, all the entry points that `checkTranslationUnit()` declared.
The record holds what lowering puts in the decorations of the IR function of the entry point:

- The name under which the IR exports the function, which is the mangled name of the function declaration that stands for the entry point
- The profile and the name of the entry point
- The name of the module
- The thread group size, when the entry point states one

IR linking finds the function of an entry point by the exported name.
Lowering exports no function for an entry point that has no record, so a request that names one entry point of a module cannot link another.

`generateIRForTranslationUnit()` also gives lowering a record for each program parameter, and for each field of a struct that the shim described.
The record holds the name under which the IR exports the global parameter, or the key of the field: the mangled name of the variable declaration that stands for the parameter or for the field in the AST.
The IR module of the layout imports the same name for the instruction that carries the layout of the declaration, so IR linking gives that layout to the instruction that lowering made.

## Stubs

`slang-remastered-shim-stubs.cpp` contains every stub, in the groups below.
Each group contains the stubs that one change to the compiler would make unnecessary, and the last paragraph of each group describes that change.

A stub is in a group by a judgment of which change removes it, and no rule about the function alone decides it.
A new stub goes into the group whose change would remove it, or into a new group when no described change would.

### Functions to Move into the Common Objects

The legacy front end's definition of each of these functions is expected to need nothing else from the legacy front-end objects, so that it can move into the common objects as it is.
One fact supports the expectation: no definition names the checker's `SemanticsVisitor` in its own body.
A helper that a definition calls can still call the checker.
The functions include the following kinds:

- Functions that inspect or build parts of the AST, such as declarations, types, witnesses, modifiers, scopes, and lookup results
- Functions that register builtin declarations
- Functions that find the location at which a diagnostic reports a declaration, such as `_getTypeNestingDiagnosticPosForDecl()`

A stub of this group is removed by moving the definition of its function into the common objects.
When a helper of the definition calls the checker, the remastered library does not link once the definition has moved, because the helper has no definition.
The function then belongs to the next group.

### Functions to Separate from the Checker

The legacy front end's definition of each of these functions can call the checker, in its own body or through a helper.
The group contains two functions at present.
Each of them answers a question about a declaration: its definition can have the checker check the declaration first, through an optional `SemanticsVisitor`, and the common objects ask the question without a visitor.

A stub of this group is removed by separating the part of the definition that the common objects need from the part that calls the checker, and moving the first part into the common objects.

### Preprocessing and Parsing

These functions are the steps by which the common objects turn the source code of a translation unit into the syntax that the legacy front end checks: preprocessing and parsing.
The group includes three functions of the preprocessor that `FrontEndPreprocessorHandler`, a class of the common objects, uses.
The class derives from `PreprocessorHandler`, and so uses the two virtual functions of that class, `handleEndOfTranslationUnit()` and `handleFileDependency()`.
Its own `handleEndOfTranslationUnit()` calls `findMacroValue()` to read the values of macros when preprocessing ends.
`FrontEndCompileRequest::parseTranslationUnit()` returns before the common objects call any function of this group for a translation unit, because the description of the remastered front end says that it reads the source files itself.

The stubs are removed by replacing the uses of the separate steps with a call to one operation, which compiles a module from source code and which each library defines for its own front end.
The stub for `preprocessSource()` needs a second change as well, because the common objects also call that function when they parse a string for a user who composes a program.
That stub remains until the stubs for [checking during composition](#checking-during-composition) are removed.

### Reading a Serialized AST

The reader of a serialized AST stores the address of `parseSimpleSyntax()` as the parser callback of every syntax declaration that it reads, and does not call the function.
The remastered library has no builtin modules, so it reads a serialized AST only when a user gives it a module that the legacy front end compiled.

The stub is removed by moving the reader of a serialized AST behind an operation that each library defines.
The remastered library's definition of that operation rejects a serialized module that a different front end compiled, so the remastered library no longer links the reader.

### Checking During Composition

When a user of the API composes a program, the common objects parse and check small pieces of code: the name of a type or of a function that is given as a string, and the arguments that specialize a module, an entry point, or a generic.
These functions are the parser and checker operations that the common objects call in order to do so.
The common objects also call `preprocessSource()` for the same purpose, whose stub is in the group for preprocessing and parsing.

The stubs are removed in two steps, which together are the change of this group.
The code that calls the checker moves out of the common objects and into the legacy front-end objects, behind operations that each library defines.
The remastered library then gets its own definitions of the operations that it supports.

### Lowering During Composition

These functions lower to IR what a composed program has beyond its compiled modules: the arguments of a specialized component type, and a type conformance.

The stubs are removed in the same two steps as the stubs for checking during composition.
