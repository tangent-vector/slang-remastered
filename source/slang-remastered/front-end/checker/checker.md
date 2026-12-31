# The Checker

The checker is the part of the [remastered front end](../front-end.md) that turns the [concrete syntax trees](../cst/cst.md) of a module into [the HIR](../hir/hir.md), and reports what the module gets wrong beyond its syntax.
At present it has three parts, which work on the declarations of a module:

- [Collection](#collection) creates the scopes, bindings and contents of the module from its syntax trees.
- [Validation](#validation) reports each declaration that stands where the language does not allow it, each modifier that a declaration may not carry, and each declaration with a part that it cannot have or without a part that it needs.
- [Lookup](#lookup) finds the declarations that a name can refer to from a scope.

Collection and validation are steps that run once for a module, in that order.
No step of the checker calls lookup yet, and the checker does not look at the types, the bases, the requirements, the initial values or the bodies of declarations.
[The description of the HIR](../hir/hir.md#concepts) defines the terms that this document uses for declarations: _binding_, _content_, _content class_, _leaf content_, _scope_, _owner_, _overloadable_, _rate_ and _category_.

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

## Tests and Tools

The unit tests of the checker are in `../../front-end-unit-test/unit-test-declarations.cpp`, among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end).

The dump tool runs both steps on a file, as a module of one source unit, and shows the declarations and the diagnostics:

```bash
./build/remastered/Release/bin/slang-remastered-dump -decls file.slang
```

The mode `-check-decls` of the tool runs both steps on every file that its paths name, and checks that the declarations of each file have [the properties that the declarations of every module have](../hir/hir.md#properties-of-the-declarations).
The CTest test `slang-remastered-checker-covers-source-files` runs that mode on every `.slang` file under `tests/` and `source/`.
Most of those files are written in the legacy language, so the test shows that the two steps finish on a syntax tree with many syntax errors, and it ignores every diagnostic.

## Decomposition and Ownership

Beside this document, the directory holds the following files:

- `slang-remastered-collection.h` and `slang-remastered-collection.cpp` hold the collection.
- `slang-remastered-validation-defs.lua` is the schema of the rules of placement and of modifiers.
- `slang-remastered-validation.h` and `slang-remastered-validation.cpp` hold the validation, and the tables that [text templates](../front-end.md#generated-code) generate from the schema.
- `slang-remastered-lookup.h` and `slang-remastered-lookup.cpp` hold the lookup.
