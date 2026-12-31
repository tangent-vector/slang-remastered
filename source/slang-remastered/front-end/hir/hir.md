# The HIR

The HIR, for "high-level intermediate representation", is the form in which the [remastered front end](../front-end.md) holds a module once it has been checked.
At present the HIR holds one thing: the declarations of a module, as scopes, bindings and contents.
[The checker](../checker/checker.md) creates them from the [concrete syntax trees](../cst/cst.md) of the source units of the module.
The HIR does not hold the types, the bases, the requirements, the initial values or the bodies of declarations.

## Concepts

The description of the declarations uses the following terms:

- A _binding_ is the identity of one declaration: its name, the scope that holds it, and the node of the syntax tree that it came from.
  Whatever refers to a declaration refers to its binding.
- A _content_ is what a binding introduces: a struct, a function, a field, and so on.
  A binding has one content, and a content belongs to one binding.
- A _content class_ says what a content is, as `Struct` and `Func` do.
  Content classes are concrete or abstract, and one class contains another, in the sense in which [node classes](../cst/cst.md#concepts) are and do.
- A _generic content_ is a content of the class `Generic`, which a declaration with a generic parameters clause has as the content of its binding.
  A generic content _wraps_ one other content, which says what the declaration is apart from being generic.
- The _leaf content_ of a binding is the content of the binding, or the content that it wraps when the content of the binding is a generic content.
- A _scope_ is the list of the bindings of the declarations that stand in one region of a module.
  A scope has a _parent_, which is the scope around it, and only the scope that holds the members of a module has none.
  That scope _imports_ the member scope of each module that the module imports.
- The _owner_ of a scope is the content that holds the scope.
  A content can hold two scopes: a _parameter scope_, for the generic parameters of a generic content and for the parameters of a function or of another declaration that takes parameters, and a _member scope_, for the members of a module or of a type and for the accessors of a property or of a subscript.
- A declaration is _overloadable_ when several declarations of its content class can share a name in one scope.
  Functions, constructors and subscripts are overloadable.
- A _rate_ is what the name after the `@` of a rate modifier stands for, as in `@Global`.
  The rate of a variable says when its value is known, or to which unit of execution its storage belongs.
- The _category_ of a variable declaration is what its keyword and its rate make of it: a field, a global variable, a compile-time constant, and so on.
  Each category is a content class, and the classes of the categories are the concrete classes that `Var` contains.

## The Shape of the Declarations

A module is itself a declaration, with a binding that no scope holds and a content of the class `Module`.
The member scope of that content holds the bindings of the declarations of every source unit of the module, in the order of the source units, because the source units of a module share one scope.
Everything else is beneath it: a binding has a content, the content has scopes, and the scopes hold further bindings.

A generic declaration has two contents.
For `struct Pair<T> { let first: T; }`, the binding `Pair` has a generic content, whose parameter scope holds the binding of `T`, and which wraps a content of the class `Struct`, whose member scope holds the binding of `first`.
The two layers keep what is common to every generic declaration, which is its parameters, apart from what differs between a generic struct and a generic function.

The parent of a scope is the scope in which a lookup of a name goes on when it finds nothing:

- The parent of the parameter scope of a generic content is the scope that holds its binding.
- The parent of a scope of a leaf content is the parameter scope of the generic content that wraps it, or the scope that holds its binding when the declaration is not generic.
- One scope is an exception to the previous rule: the parent of the member scope of a subscript is the parameter scope of the subscript, so that an accessor can name a parameter of the subscript.

Nothing changes a scope, a binding or a content once the checker has created it.
A step of checking that learns a fact about a declaration, such as its type, therefore cannot record the fact in the declaration, and has to keep it in a table of its own.

### Variables

The source text writes every variable with one of three keywords, `let`, `var` and `param`, and tells the categories apart by a rate modifier.
The HIR tells them apart by content class, so that no code has to read a modifier to learn what a variable is.
The schema lists, for each rate and for a declaration without a rate modifier, the content class that each keyword leads to:

| Rate modifier | `let`                 | `var`            | `param`                  |
| ------------- | --------------------- | ---------------- | ------------------------ |
| none          | `Field`               | `Field`          | `ProgramParam`           |
| `@Compile`    | `CompileTimeConstant` |                  |                          |
| `@Link`       | `LinkTimeConstant`    |                  |                          |
| `@Strand`     | `StrandVar`           | `StrandVar`      |                          |
| `@Group`      | `GroupSharedVar`      | `GroupSharedVar` |                          |
| `@Global`     | `GlobalVar`           | `GlobalVar`      |                          |
| `@Specialize` |                       |                  | `SpecializationConstant` |
| `@Uniform`    |                       |                  |                          |

A declaration whose keyword and rate meet in an empty cell, or whose rate modifier names no rate, has the content class `ErrorVar`.
The rate `@Uniform` belongs to no category: it is the rate that a parameter of an entry point can have.
A parameter has the class `Param` whatever modifiers it carries.

A variable without a rate modifier is a `Field` wherever it stands.
Whether a field may stand there is a question of placement, which [the validation](../checker/checker.md#validation) answers.

### Declarations without a binding

Three kinds of declaration node have no binding:

- A declaration of the head of a source unit (`module`, `implementing`, `include` or `import`), which says what the module is or which other modules it uses
- An erroneous declaration, which is a run of tokens that the parser could not read as a declaration
- An accessor declaration that lacks its keyword, which the parser creates where the tokens of an accessor body begin no accessor

A declaration that lacks its name has a binding with an empty name.

## The Schema of the Content Classes

`slang-remastered-decl-defs.lua` is the schema of the declarations.
It lists the content classes, says which scopes a content of each class holds and whether a declaration of the class is overloadable, gives each concrete class a description for diagnostics, and holds the table of rates above.
[Text templates](../front-end.md#generated-code) generate the enumeration `DeclContentClass` and the tables behind `getDeclContentClassInfo` and `findRateInfo` from it.

A change that adds a content class adds a definition to the schema, and then teaches the collection to create a content of the class.
A change that adds a rate, or a category of variables, edits only the schema, unless the category needs a new content class.

## Properties of the Declarations

The declarations of every module have the following properties, whatever source text they came from:

- **Bindings.**
  The binding of the module has no scope, and its content has the class `Module`.
  Every other binding names the scope that holds it.
  A binding has a content, a syntax tree and a syntax node, and it has a name token exactly when its name is not empty.
- **Contents.**
  The class of a content is concrete.
  A content names the binding that it belongs to.
  A generic content wraps a content of another class, which names the same binding, and no other content wraps anything.
  A content holds a parameter scope and a member scope exactly when the schema gives its class one.
- **Scopes.**
  The owner of a scope is the content that holds it.
  Only the member scope of the module has no parent, and only that scope imports a scope.
  A scope holds its named bindings a second time, in the order of their names, for the lookup of a name.

`verifyDeclarations`, which `slang-remastered-decl-verifier.h` declares, checks these properties.

## Tests and Tools

The unit tests of the declarations are in `../../front-end-unit-test/unit-test-declarations.cpp`, among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end).
They test the declarations through the checker that creates them.

`dumpDeclBinding`, which `slang-remastered-decl-dump.h` declares, renders a binding and everything beneath it as text.
The tests state the declarations that they expect in that form, and the dump tool shows the declarations of a file in it, after the diagnostics of the checker:

```bash
./build/remastered/Release/bin/slang-remastered-dump -decls file.slang
```

## Decomposition and Ownership

Beside this document, the directory holds the following files:

- `slang-remastered-decl-defs.lua` is the schema of the content classes and of the rates.
- `slang-remastered-decls.h` declares the content classes, the structs `Scope`, `DeclBinding` and `DeclContent`, and what a program can ask about a class or a rate. `slang-remastered-decls.cpp` holds the tables behind those questions.
- `slang-remastered-decl-dump.h` and `slang-remastered-decl-dump.cpp` hold the dump.
- `slang-remastered-decl-verifier.h` and `slang-remastered-decl-verifier.cpp` hold the verifier.
