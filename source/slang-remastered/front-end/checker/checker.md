# The Checker

The checker is the part of the [remastered front end](../front-end.md) that turns the [concrete syntax trees](../cst/cst.md) of a module into [the HIR](../hir/hir.md), and reports what the module gets wrong beyond its syntax.
`checkModule` runs it on a module, as [the section on modules](#checking-a-module) describes.
At present it has four parts, which work on the declarations of a module:

- [Collection](#collection) creates the scopes, bindings and contents of the module from its syntax trees.
- [Validation](#validation) reports each declaration that stands where the language does not allow it, each modifier that a declaration may not carry, and each declaration with a part that it cannot have or without a part that it needs.
- [Lookup](#lookup) finds the declarations that a name can refer to from a scope.
- [Checking declarations](#checking-declarations) computes the facts of the analyses, such as the type of each variable and of each function, and checks the type terms that state them.

Collection, validation and the checking of declarations are steps that run once for a module, in that order.
The checker does not look at the bases, the requirements, the initial values or the bodies of declarations.
[The description of the HIR](../hir/hir.md#concepts) defines the terms that this document uses for declarations: _binding_, _content_, _content class_, _leaf content_, _scope_, _owner_, _overloadable_, _rate_ and _category_.

## Checking a Module

`checkModule`, which `slang-remastered-module.h` declares, takes the source units of a module and returns the binding of the module.
It runs [the lexer](../lexer/lexer.md) and [the parser](../parser/parser.md) on each source unit, and then the three steps of the checker.

The _compile scope_ of a module, which `slang-remastered-compile-scope.h` declares, is the owner of every object that the check creates: the memory arena, the lexemes, the syntax of the module, the table of values, and the analysis tables.
Those objects refer to each other by address, and they are valid for as long as the compile scope exists.

The _core module_ is the module of the declarations that every module can use without an import, such as the types `Int`, `Float` and `Bool` and the operators on them.
It is written in the language, and `slang-remastered-core-module.cpp` holds its text.
`checkModule` checks the core module from that text, with the same steps and in the same compile scope, before the first module that it checks there, and makes each module import the result.
A declaration of a module therefore hides a declaration of the core module with the same name, as [lookup](#lookup) says for any imported module.
A function of the core module has no body: what it computes is for the later stages of the compiler to know.

The front end cannot find the module that an `import` declaration names yet, and `checkModule` reports each such declaration as not supported.

## Collection

`collectDeclarations`, which `slang-remastered-collection.h` declares, takes the syntax trees of the source units of a module, and returns the binding of the module.
It is one walk over the declarations of each tree.
For each declaration node, the walk creates a binding and a content, and then walks the declarations that the node holds, each group into a scope of the content: generic parameters, parameters, members, and accessors.

`collectDeclarations` also takes the bindings of the modules that the module imports, and makes the member scope of the module import the member scope of each.

The class of a node decides the class of its content, with one exception: the content class of a variable declaration is its [category](../hir/hir.md#variables), which `getVariableCategory` reads from the keyword and the first rate modifier of the declaration.

The collection judges nothing and reports nothing.
It creates a binding for a declaration that stands where the language does not allow it, such as a function in an enum, in the scope in which the source text puts it, so that the validation can report the declaration and the rest of the checker can still find it.

## Validation

The grammar of the language is liberal: it takes any modifier on any declaration, and any declaration in any body.
`validateDeclarations`, which `slang-remastered-validation.h` declares, reports what is not allowed.
Its rules are data, in the schema `slang-remastered-validation-defs.lua`, and they deny by default.

A _placement rule_ names a content class, the content class of an owner, the modifier classes that are allowed, and the modifier classes that are required.
A rule _applies to_ a declaration when its content class is, or contains, the class of the leaf content of the declaration, and its owner class is, or contains, the class of the owner of the scope that holds the declaration.
The validation judges each binding by the one placement rule that applies to its declaration:

- When no rule applies, the declaration may not stand in that scope.
  The validation reports the declaration, and says nothing about its modifiers.
- A modifier of a class that the rule does not allow is reported, and takes no further part.
- Two modifiers that the rule allows _exclude_ each other when the innermost node class that contains the classes of both is one that the schema lists as _exclusive_.
  The schema lists the classes of rate, visibility, fixity and `static` modifiers, so a declaration can carry one modifier of each.
  The validation reports the later of two such modifiers.
- A declaration that lacks a modifier of a class that the rule requires is reported.
  The one such requirement at present is `static` on a variable with a storage rate inside a type.

The declarations of the head of a source unit have no binding, so the schema has a second list of rules for them, by node class, which the validation applies to the declarations that stand directly in a source unit.

A rule can only speak of the class of a modifier.
Two rules of the language speak of the rate that a rate modifier names, and the validation checks them in code:

- A variable declaration whose keyword and rate state no category has the content class `ErrorVar`.
  The validation reports why its rate modifier states none, and applies no placement rule to it.
- A parameter of an entry point may carry a rate modifier, and its rate must be one that the schema of the HIR marks as a rate of such parameters.

The validation judges no attribute: what an attribute means is up to its declaration, which the checker cannot look up.

A name belongs to one declaration of a scope, unless every declaration of the scope with that name is overloadable.
The validation reports each declaration that takes a name after the first one that has it.

The grammar is liberal about the parts of a declaration as well, and the validation checks the rules about them in code, in `validateForm`, for a declaration that stands where a placement rule allows it:

- An entry point has no result type and no effect clause, and its name is an identifier.
- A function has a fixity modifier exactly when it is an operator function with one parameter.
- A constructor has no result type, and a subscript has one.
- A field has a type.
- An extension has a bases clause.
- A parameter has no external label.

A change to the language that moves where a declaration may stand, or which modifiers it takes, edits only the schema.
The schema checks its own rules when a text template loads it: each name must be the name of a class, a required modifier must be an allowed one, and no two placement rules may apply to the same declaration.

## Lookup

`lookUpName`, which `slang-remastered-lookup.h` declares, takes a name and a starting scope, and returns the declarations that the name can refer to there.
The description of lookup uses the following terms:

- An _item_ is one declaration that the name can refer to, with every lookup path by which the lookup reached it.
- A _lookup path_ is the sequence of steps that leads from the starting scope to the scope that holds a declaration.
- A _step_ goes from a scope to its parent, or from a scope to a scope that it imports.
- An item A _shadows_ an item B when A is not overloadable, and each path to B begins with all the steps of a path to A and has at least one step more.

A lookup gathers the items of the starting scope, of each scope around it, and of each scope that one of those imports, and then removes each item that another item shadows.
A declaration of an inner scope therefore hides a declaration of an outer scope with the same name, and a declaration of a module hides one of an imported module, unless the inner one is overloadable.
An overloadable declaration shadows nothing, so that a function of an inner scope adds to the functions of the outer scopes with its name.

The result says what the remaining items amount to:

| Remaining items                           | Result                                                   |
| ----------------------------------------- | -------------------------------------------------------- |
| None                                      | The name is not found                                    |
| One                                       | The item is the meaning of the name                      |
| Several, each of them overloadable        | The items are an overload set, for a call to choose from |
| Several, one of which is not overloadable | The name is ambiguous                                    |

A lookup reports nothing, and it does not consider whether a declaration that it finds can be used where the name stands: an item is visible, which does not make it accessible.
A lookup does not reach the members that a type has through its bases.

## Checking Declarations

`checkDeclarations`, which `slang-remastered-checker.h` declares, computes [the facts of the analyses](../hir/hir.md#analyses) about the declarations of a module, and stores them in the analysis tables of the compile scope.
The description of the step uses the following terms:

- A _run_ is the computation of one fact by its analysis.
- The _requester_ of a run is the run that asked for its fact, when a run did.
- A _check context_ holds what varies while the checker checks a piece of syntax: the run that the checking is part of, the scope from which names are looked up, and the syntax tree that holds the syntax.

### How the analyses run

A fact about one declaration can need facts about other declarations, and a declaration can be used before the place at which the source text writes it.
The checker therefore computes a fact when something first asks for it.
`Checker::require` is the one way to get a fact: it returns the fact when its entry is complete, and otherwise runs the analysis at once, stores the result, and returns it.
`checkDeclarations` asks for every fact of every declaration, in the order of the declarations in the source text, so the tables are complete when it returns.

A request for a fact whose analysis is running means that the fact _depends on itself_: the runs that have begun and not ended form a chain in which each asked for the next, and the request closes the chain into a cycle.
The checker reports the cycle once, with a note for each request of the chain, and the request returns the error value.
The type aliases `typealias A = B;` and `typealias B = A;` form such a cycle.
A use of a declaration that needs no fact about it is no cycle: a struct can hold a field of its own type, because the type of the field is a reference to the struct and not a fact about it.

The code of the checker keeps to four rules, so that another way of ordering the runs can replace this one without a change to an analysis:

- An analysis gets a fact through `require`, and in no other way.
- An analysis stores nothing but its own result, which `require` writes to the tables when the run ends.
- An analysis reads nothing that another run has computed and not yet stored.
- A run reports its diagnostics to a buffer of its own, and `require` passes them on to the sink when the run ends.

### The analysis `Signature`

`Signature` checks the type terms of a declaration: the type of a variable, the types of the parameters and the result type of a function, the type that a type alias names.
The names in those terms are looked up from the scope around the declaration, so the generic parameters of a declaration are in scope in its signature, and the parameters of a function are not.

A parameter states its passing mode with a keyword before its type, as in `a: inout Float`, and a parameter without one has the mode `in`.
The mode is not part of the type of the parameter: it is part of the function type of the function.

A variable other than a field can leave out its type when it has an initial value.
The checker does not take a type from an initial value yet, and reports a variable that needs it to.

### Type terms

The grammar has one syntax for expressions and for types, so a term that must name a type is checked like any other term, and then tested for being a type.
The checker handles the terms that name a type without the help of a generic:

| Term                              | Value                                                              |
| --------------------------------- | ------------------------------------------------------------------ |
| A name                            | The reference to the declaration that the lookup of the name finds |
| A member of a module or of a type | The reference to the member with that name                         |
| A tuple of types                  | A tuple type                                                       |
| A function type                   | A function type                                                    |
| A term between parentheses        | The value of the term                                              |

The checker builds one [value](../hir/hir.md#values) for one declaration, however a term reaches it.
A declaration directly in the scope of a module, and a parameter of any kind, has a direct reference.
Any other declaration is a member of a declaration, and its reference goes through the reference to that declaration.
A reference to a type alias is the type that the alias names.

A term names a _proper type_, which a variable can have, when its value is a struct, an enum, an associated type, a generic type parameter, a tuple type or a function type.
The checker reports any other term with what the term denotes, as in "expected a type, got function 'f'".

The checker reports each form that it does not handle yet as not supported: a generic argument list, a member of a generic declaration, and the forms of type that need a generic of the core module, such as an array.

Each mistake in the source text gives one diagnostic: a term with an error has the error value as its value, and the checker reports nothing about a term whose part is the error value.

## Tests and Tools

The unit tests of the checker are in `../../front-end-unit-test/`, among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end): `unit-test-declarations.cpp` tests collection, validation and lookup, and `unit-test-checker.cpp` tests `checkModule`, and through it the checking of declarations and the core module.

The dump tool runs the steps on a file, as a module of one source unit, and shows the declarations and the diagnostics.
The mode `-decls` collects and validates the declarations of the file alone, and the mode `-hir` runs `checkModule` and shows each fact with its declaration:

```bash
./build/remastered/Release/bin/slang-remastered-dump -decls file.slang
./build/remastered/Release/bin/slang-remastered-dump -hir file.slang
```

The mode `-check-hir` of the tool runs `checkModule` on every file that its paths name, and checks that the declarations of each file have [the properties that the declarations of every module have](../hir/hir.md#properties-of-the-declarations), and that the analysis tables hold [a fact of the right form](../hir/hir.md#analyses) for each declaration.
The mode `-check-decls` collects and validates the declarations of each file alone, and checks the first of those two things.
The CTest test `slang-remastered-checker-covers-source-files` runs the mode `-check-hir` on every `.slang` file under `tests/` and `source/`.
Most of those files are written in the legacy language, so the test shows that the steps finish on a syntax tree with many syntax errors, and it ignores every diagnostic.

## Decomposition and Ownership

Beside this document, the directory holds the following files:

- `slang-remastered-collection.h` and `slang-remastered-collection.cpp` hold the collection.
- `slang-remastered-validation-defs.lua` is the schema of the rules of placement and of modifiers.
- `slang-remastered-validation.h` and `slang-remastered-validation.cpp` hold the validation, and the tables that [text templates](../front-end.md#generated-code) generate from the schema.
- `slang-remastered-lookup.h` and `slang-remastered-lookup.cpp` hold the lookup.
- `slang-remastered-module.h` and `slang-remastered-module.cpp` hold `checkModule`, and `slang-remastered-core-module.cpp` holds the text of the core module.
- `slang-remastered-compile-scope.h` and `slang-remastered-compile-scope.cpp` hold the compile scope.
- `slang-remastered-checker.h` declares the checking of declarations. `slang-remastered-checker-internal.h` declares the class `Checker`, which the files below implement, and no other file includes it.
- `slang-remastered-checker.cpp` runs the analyses, and reports a fact that depends on itself.
- `slang-remastered-signatures.cpp` holds the analysis `Signature`.
- `slang-remastered-term-checking.cpp` checks type terms.
