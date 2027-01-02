# The HIR

The HIR, for "high-level intermediate representation", is the form in which the [remastered front end](../front-end.md) holds a module once it has been checked.
At present the HIR has four families of objects:

- [The declarations](#the-shape-of-the-declarations) of a module, as scopes, bindings and contents.
  [The checker](../checker/checker.md) creates them from the [concrete syntax trees](../cst/cst.md) of the source units of the module.
- [Values](#values): what the front end knows about a program before the program runs, such as a type or a reference to a declaration.
- [Body nodes](#bodies): the checked expressions and statements of the bodies of functions and of the initial values of variables.
- [Facts](#analyses): what the checker has computed about each declaration, such as the type of a variable or the checked body of a function.

The HIR does not yet hold the tag type that a base of an enum names.
It holds a `where` clause only as a witness parameter, which a clause has when it states a conformance proposition and its declaration has a generic parameters clause, so it holds nothing for any other `where` clause.

## Concepts

The description of the declarations uses the following terms:

- A _binding_ is the identity of one declaration: its name, the scope that holds it, and the node of the syntax tree that it came from.
  Whatever refers to a declaration refers to its binding.
- A _content_ is what a binding introduces: a struct, a function, a field, and so on.
  A binding refers to one content, and a content belongs to one binding.
- A _content class_ says what a content is, as `Struct` and `Func` do.
  As with [node classes](../cst/cst.md#concepts), a content class is concrete or abstract, and an abstract class contains other classes.
- A _generic content_ is a content of the class `Generic`, which a declaration with a generic parameters clause has as the content of its binding.
  A generic content _wraps_ one other content, which says what the declaration is apart from being generic.
- The _leaf content_ of a binding is the content of the binding, or the content that it wraps when the content of the binding is a generic content.
- A _scope_ is the list of the bindings of the declarations that stand in one region of a module.
  A scope has a _parent_, which is the scope around it, and only the scope that holds the members of a module has none.
  That scope _imports_ the scope that holds the members of each module that the module imports.
- The _owner_ of a scope is the content that holds the scope.
  The scope of a [local variable](#bodies) is the one scope that no content holds, and its owner is the content of the callable whose body declares the variable.
  A content can hold two scopes: a _parameter scope_, for the generic parameters of a generic content, for the parameters of a function or of another declaration that takes parameters, and for the conforming type and the self witness parameter of an interface, and a _member scope_, for the members of a module or of a type and for the accessors of a property or of a subscript.
- A _callable_ is a declaration with a body that a call runs: a function, an entry point, or a constructor.
  A subscript has parameters as well, and its accessors hold its code, so it is no callable.
- A declaration is _overloadable_ when several declarations of its content class can share a name in one scope.
  Functions, constructors and subscripts are overloadable.
- A _nominal type declaration_ is a `struct` declaration or an `enum` declaration, and a _nominal type_ is the type that such a declaration declares.
  The term is narrower here than in the specification, whose nominal types are the references to every type declaration, an interface among them: the front end needs a term for the types whose declarations and extensions state conformances.
  The content class `NominalType` contains the classes `Struct` and `Enum`, so that a rule about the bases, the conformances or the members of such a declaration is stated once for both.
- The _conforming type_ of an interface is the parameter of the interface that stands for a type that conforms to it.
  The declarations of the interface describe that type, and the text of the interface names it `This`.
- A _conformance_ is the statement, in a declaration, that a type conforms to an interface.
- An _extension_ is a declaration that states conformances of a nominal type which another declaration declares.
  Its _extended type_ is [the fact of `ExtendedType`](#analyses) about it: the nominal type that the term before its bases clause names, in terms of the generic parameters of a generic extension.
  An extension without generic parameters _extends_ its extended type alone, and a generic extension extends each type that results from substituting generic arguments for its generic parameters in its extended type: `extension<T> Box<T> : I {}` extends `Box<Int>` and `Box<Float>`.
- A _stated conformance_ of a nominal type is a conformance that a base states for the type: a base of the nominal type declaration, or a base of an extension that [applies](../checker/checker.md#conformances-that-extensions-state) to the type.
  The _stating declaration_ of a stated conformance is the nominal type declaration or the extension that holds that base.
- A _requirement_ of an interface is something that a type provides in order to conform to the interface.
  Each member that the interface declares is a requirement, and a type _satisfies_ a requirement with what it provides for it.
- An _associated type_ is a requirement that a conforming type name a type, as `associatedtype Element;` is for an interface of containers.
  A type satisfies it with a type.
- A _conformance requirement_ is the requirement that a base of an interface, or a base of an associated type, states.
  A base of an interface requires that the conforming type conform to the interface of the base, and a base of an associated type requires that the type which satisfies the associated type conform to that interface.
  It is a requirement of the interface that no member declares.
- A _witness_ of a [proposition](#values) is a value that shows that the proposition holds.
  A witness that a type conforms to an interface says what the type provides for each requirement of the interface.
- A _witness parameter_ is a parameter that takes a witness, and that no clause declares as a parameter.
  There are two kinds:
  - A generic declaration has a witness parameter for each _constraint_ that it states.
    A type parameter states a constraint after its name, as in `T : I`, and a `where` clause states one when its proposition is a conformance proposition, as in `where T.A : J`.
    A reference to the generic declaration at generic arguments gives each witness parameter a witness: for those two constraints, that the argument for `T` conforms to `I`, and that the associated type `A` of that argument conforms to `J`.
  - An interface has a witness parameter that is called its _self witness parameter_, which takes a witness that the conforming type conforms to the interface.
    A reference to that parameter is the _self witness_ of the interface.
    What a requirement is depends on the type that conforms to the interface, so the declarations of the interface reach its requirements through the self witness.
- An _abstract witness_ is a witness whose root is a witness parameter: a path to a witness parameter, or a conformance requirement through an abstract witness.
  The _root_ of an abstract witness is the path to a witness parameter that the witness is, or that such references lead back to.
  What a requirement is through an abstract witness is not known before a use gives the witness parameter of the root a witness that is not abstract.
- An _implied conformance_ is the conformance of a nominal type to a base of an interface that the nominal type conforms to, when the nominal type has no stated conformance to that base.
  No declaration states an implied conformance, so its witness, an _implied witness_, is the conformance requirement of the base through the witness that the nominal type conforms to the interface: a path to a stated conformance of the nominal type, or another implied witness.
  The _root_ of an implied witness is the path to a stated conformance of the nominal type that such references lead back to, so an implied witness is no abstract witness.
  The _stating declaration_ of an implied conformance is, by convention, that of the stated conformance at the root of its implied witness.
- A _generic parameter_ is a parameter of a generic declaration, and is of one of two kinds:
  - A _declared parameter_, which the generic parameters clause declares: a type parameter, a value parameter or a pack parameter
  - The witness parameter of a constraint
- A _rate_ says when the value of a variable is known, or to which unit of execution its storage belongs.
  The source text states a rate with a modifier that names it after an `@`, as in `@Global`.
- The _category_ of a variable declaration is what its keyword and its rate make of it: a field, a global variable, a compile-time constant, and so on.
  Each category is a content class.
  The classes of the categories are the concrete classes that `Var` contains, apart from two: `Param`, the class of a parameter, and `ErrorVar`, the class of a variable declaration whose keyword and rate state no category.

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

The source text writes a variable declaration with one of three keywords, `let`, `var` and `param`, and tells the categories apart by a rate modifier.
A parameter of a function, or of another declaration that takes parameters, is written without a keyword, and has the content class `Param`.
The HIR tells them apart by content class, so that no code has to read a modifier to learn what a variable is.
[The schema of the content classes](#the-schema-of-the-content-classes) lists, for each rate and for a declaration without a rate modifier, the content class that each keyword leads to:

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
A _storage rate_ is one of the rates `@Strand`, `@Group` and `@Global`: it says which unit of execution the storage of a variable belongs to, which is a strand, a group of strands, or the whole program.
The rate `@Uniform` belongs to no category: it is the rate that a parameter of an entry point can have.
A parameter has the class `Param` whatever modifiers it carries.

A `let` or a `var` without a rate modifier is a `Field` wherever it stands.
Whether a field may stand there is a question of placement, which [the validation](../checker/checker.md#validation) answers.

### Interfaces, conformances and constraints

The conforming type of an interface and its self witness parameter are parameters of the interface that the source text does not write, and the content of the interface holds each as a declaration.
The parameter scope of a content of the class `Interface` holds two bindings: one whose content has the class `ConformingTypeParam`, and then one whose content has the class `WitnessParam`, for the self witness parameter.
Neither binding has a name, so no lookup finds one, and each names the body of the `interface` declaration as the node that it came from.
A reference to the first binding is a type, and stands for the conforming type wherever a declaration of the interface speaks of it; the checker gives the name `This` that meaning inside the interface.
A reference to the second is the self witness, a witness that the conforming type conforms to the interface, through which a declaration of the interface names a requirement: the name `A` of an associated type, in the type of a function of the interface, is the `DynamicMemberRef` of `A` through the self witness.

Each base of an interface, and each base of an associated type of an interface, states a conformance requirement, which has a binding of its own, whose content has the class `ConformanceRequirement`.
The conformance requirements of the bases of an interface are the first bindings of the member scope of the interface, in the order of the bases.
The conformance requirements of an associated type stand right after the associated type in that scope, in the order of its bases.
For `interface I : B { associatedtype A : J, K; func m(); }`, the member scope of `I` holds the binding of the conformance requirement of the base `B`, the binding of `A`, the bindings of the two conformance requirements of `A`, and then the binding of `m`.
The binding of a conformance requirement has no name, and it names the term of the base that states it as the node that it came from.
`isConformanceRequirementOfBaseOfInterface` says whether a base of the interface states a conformance requirement, and `getConformanceRequirementsOfBasesOfInterface` gives the conformance requirements that the bases of an interface state.
`getAssociatedTypeOfConformanceRequirement` gives the associated type whose base states a conformance requirement, and `getConformanceRequirementsOfAssociatedType` gives the conformance requirements that the bases of an associated type state.
An associated type outside an interface has no conformance requirement, and a `where` clause of an associated type states none yet.

Each base of the bases clause of a nominal type declaration or of an extension is a conformance, and has a binding of its own, whose content has the class `Conformance`.
For `struct S : I, J { var x: Int; }`, the member scope of `S` holds the bindings of two conformances, in the order of the bases, and then the binding of `x`.
The binding of a conformance has no name either, and it names the term of its base as the node that it came from.
The bases clause of an enum can also name the tag type of the enum, and the syntax of a base does not say which of the two it names, so the base that names the tag type has a binding of the class `Conformance` as well.
[The analysis `ConformanceTarget`](../checker/checker.md#the-analysis-conformancetarget) tells it from a conformance, and the checker reports it, so in a module for which the checker reports no error, every binding of the class `Conformance` has a proposition.
The member scope of an extension holds the bindings of its conformances before the bindings of the members that its body declares, as the member scope of a nominal type declaration does.

The witness parameter of a constraint of a generic declaration has a binding of its own as well, whose content has the class `WitnessParam`.
For `func f<T : I, U>() where U : J`, the parameter scope of the generic content holds the bindings of `T` and of `U`, then the binding of the witness parameter of `T : I`, and then that of the `where` clause.
The witness parameters stand after the declared parameters, which `getDeclaredParamsOfGeneric` gives: first those of the constraints that the type parameters state after their names, in the order of those type parameters, and then those of the `where` clauses, in the order of the clauses.
The binding of such a witness parameter has no name, and it names the clause that states the constraint as the node that it came from: the type ascription clause of the type parameter, or the `where` clause.
A `where` clause whose proposition is no conformance proposition has no binding, and neither has a `where` clause of a declaration without a generic parameters clause, because only a generic content holds witness parameters.

### Declarations without a binding

Three kinds of declaration node have no binding:

- A declaration of the head of a source unit (`module`, `implementing`, `include` or `import`) says what the module is or which other modules it uses.
  The binding of the module names a `module` declaration as the node that it came from, and it is the binding of the module, and not of that declaration.
- An erroneous declaration is a run of tokens that the parser could not read as a declaration.
- An accessor declaration that lacks its keyword is what the parser creates where the tokens of an accessor body begin no accessor.

A declaration that lacks its name has a binding with an empty name.

## Values

A _value_ is something that the front end knows before the program runs: a type, a proposition about types, a kind, a reference to a declaration, or a constant.
The description of values uses the following terms:

- The _value class_ of a value is its encoding: it says which operands and which payload the value has.
  Value classes are concrete or abstract, as content classes are.
- An _operand_ of a value is a value that it is made of, and its _payload_ is what it holds that is not a value: a binding, a number, a text, or a few flags.
- The _level_ of a value says what it is: 0 for an ordinary value, 1 for a type or a proposition, 2 for a kind.
  A type of the level 1 need not be a proper type: the type of modules and the classifier of a generic function have that level, and no value of a program has either as its type.
- A _universe_ is the collection of the values of one level: `Universe(n)` holds every value of the level `n`, and is itself a value of the level `n + 1`.
  The checker uses the word in another sense as well, for a scope of its checking, which [its description](../checker/checker.md#type-terms) defines.
- The _classifier_ of a value says what the value is an instance of, and it is a value one level above: the classifier of a constant is its type, and the classifier of a struct type is the kind of proper types.
- A _path_ is a value that refers to a declaration.
- A _proposition_ is a value of the level 1 that says something that can hold of types, such as that a type conforms to an interface.
  A proposition is no type that a variable can have: its instances are its witnesses.

Values are unique.
A `ValueTable`, which `slang-remastered-values.h` declares, holds the values of one compile, and gives the same value whenever it is asked for the same value class, operands and payload.
Two values are therefore equal in structure exactly when they are the same object, and a value is built only after its operands, so the operands of values form no cycle.
Nothing changes a value once it exists.

The schema `slang-remastered-value-defs.lua` lists the value classes:

| Value class                                          | Operands after the classifier                                                                                                                                        | Payload                             | Level                   | Meaning                                                                                   |
| ---------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------- | ----------------------- | ----------------------------------------------------------------------------------------- |
| `UniverseOfValues`                                   | None                                                                                                                                                                 | None                                | 1                       | `Universe(0)`, which holds every value of level 0                                         |
| `SuccessorUniverse`                                  | A universe                                                                                                                                                           | None                                | One above the operand's | `Universe(n + 1)`, which holds every value of level `n + 1`                               |
| `KindOfProperTypes`                                  | None                                                                                                                                                                 | None                                | 2                       | The kind of the types that a variable can have                                            |
| `KindOfPropositions`                                 | None                                                                                                                                                                 | None                                | 2                       | The kind of propositions                                                                  |
| `KindOfInterfaces`                                   | None                                                                                                                                                                 | None                                | 2                       | The kind of interfaces                                                                    |
| `KindOfContracts`                                    | None                                                                                                                                                                 | None                                | 2                       | The kind of contracts: interfaces and their conjunctions                                  |
| `TypeOfModules`                                      | None                                                                                                                                                                 | None                                | 1                       | The classifier of a reference to a module                                                 |
| `FuncType`                                           | The result type; the _error type_, which is the type of the thrown errors, when the payload says that there is one; a `FuncTypeParam` for each parameter             | A flag: whether the function throws | 1                       | The type of a function                                                                    |
| `FuncTypeParam`                                      | The type of a parameter                                                                                                                                              | The passing mode                    | 1                       | One parameter of a `FuncType`                                                             |
| `TupleType`                                          | The element types                                                                                                                                                    | None                                | 1                       | The type of a tuple; without elements, the result type of a function that returns nothing |
| `GenericClassifier`                                  | The path to a generic declaration                                                                                                                                    | None                                | One above the path's    | The classifier of a path to a generic declaration that states no generic arguments        |
| `ConformanceProposition`                             | The path to an interface; the type that conforms to it                                                                                                               | None                                | 1                       | The proposition that a type conforms to an interface                                      |
| `DirectDeclRef`                                      | None                                                                                                                                                                 | A binding                           | By the declaration      | A reference to a declaration by itself                                                    |
| `StaticMemberRef`                                    | The path to a container                                                                                                                                              | The binding of a member             | By the declaration      | A reference to a member of a module, a type or an extension                               |
| `DynamicMemberRef`                                   | A witness that a type conforms to an interface: an abstract witness, or, in an implied witness, a path to a conformance of a nominal type or another implied witness | The binding of a requirement        | By the declaration      | A reference to a requirement of the interface, as that type provides it                   |
| `SpecializedValue`                                   | The path to a generic declaration; a generic argument for each generic parameter of that declaration                                                                 | None                                | By the declaration      | A reference to what a generic declaration declares, at its generic arguments              |
| `IntValue`, `FloatValue`, `BoolValue`, `StringValue` | None                                                                                                                                                                 | The constant                        | 0                       | A constant of the type that is its classifier                                             |
| `CallValue`                                          | The path to a function; the value of each argument of a call of that function                                                                                        | None                                | 0                       | A _stuck call_: a call whose result the front end does not compute                        |
| `ErrorValue`                                         | None                                                                                                                                                                 | None                                | Any                     | Something that the checker has already reported                                           |

Where the classifier of a value comes from depends on its value class:

- Most classes _store_ their classifier, as the first operand of the value.
- The classifier of a universe is the next universe, the classifier of a `GenericClassifier` is the universe of its level, and the classifier of a path follows from facts about the declaration that it reaches, such as its type.
  None of them is stored, because each can be _derived_ from the value, and a path would otherwise hold a value that can hold the path in turn.
- A `FuncTypeParam` and the error value have no classifier.
  A `FuncTypeParam` is a part of the encoding of a function type and no value in its own right.
  The error value stands in for a value of any level, and the schema gives it the level "any".

A path has four forms:

- A `DirectDeclRef` names a declaration by itself, as the path to a module or to a declaration directly in a module does.
- A `StaticMemberRef` names a declaration that is nested in another through its container: for `struct S { struct T {} }`, the nested struct is the `StaticMemberRef` of `T` whose operand is the `DirectDeclRef` of `S`.
- A `SpecializedValue` names what a generic declaration declares, at one generic argument for each of its generic parameters: for `struct Box<T> { var v: T; }`, the type `Box<Int>` is the `SpecializedValue` whose operands are the `DirectDeclRef` of `Box` and the type `Int`.
- A `DynamicMemberRef` names a requirement of an interface as a type that conforms to the interface provides it, through a witness that the type conforms to the interface: in `func f<T : I>(a: T) { a.m(); }`, the callee of the call is the `DynamicMemberRef` of `m` whose operand is the `DirectDeclRef` of the witness parameter.
  The reference is _dynamic_ in that the member that it stands for depends on the witness, whereas a `StaticMemberRef` names one declaration.
  Its witness is an abstract witness, or, when the `DynamicMemberRef` is an implied witness, a witness whose root is a conformance of a nominal type.
  No other `DynamicMemberRef` goes through a conformance of a nominal type: any other requirement through such a conformance is what the nominal type provides for it, which a fact of `Satisfaction` states, and that value stands in the place of the reference.
  An implied witness is the `DynamicMemberRef` of the conformance requirement of a base of an interface whose witness is a path to a conformance of a nominal type or another implied witness: for `interface K : I` and `struct S : K`, the witness that `S` conforms to `I` is the conformance requirement of the base through the conformance of `S` to `K`.
  The `DynamicMemberRef` of an associated type is a type: `T.A` in `func f<T : I>(a: T.A)` is the associated type `A` of `I` through the witness parameter of `T`.
  The `DynamicMemberRef` of a conformance requirement is an abstract witness in turn: for `interface I { associatedtype A : J; }`, the conformance requirement through the witness parameter of `T : I` is the witness that `T.A` conforms to `J`, through which a term reaches the requirements of `J`.
  For `interface K : I`, the conformance requirement of the base through the witness parameter of `T : K` is the witness that `T` conforms to `I`.
  `isAbstractWitness` says whether a value is an abstract witness, and `isImpliedWitness` whether it is an implied witness.
  `appendValue` writes a `DynamicMemberRef` as the source text names the requirement, after the conforming type of the proposition of its witness:
  - `T.m`, through the witness parameter of the constraint that the type parameter `T` states after its name
  - `T.A.m`, through the witness parameter of a `where` clause with the subject `T.A`: the subject as the source text of the clause spells it, which can differ from the text of the same type that a value reaches in another way
  - `m`, through the self witness of an interface, as the declarations of the interface name it
  - `T.A.m`, through the conformance requirement of a base of the associated type `T.A`
  - `T.m`, through a witness that `T` conforms to a base of an interface: the conformance requirement of that base, through a witness that `T` conforms to the interface

  For a witness that leads back to a conformance that an extension states, `appendValue` writes the reference to the extension in place of the conforming type, because the extended type is a fact and no part of the value.
  An extension has no name, so the reference to one without generic parameters is written as `<Extension>`, and a requirement `m` that is reached through such a witness as `<Extension>.m`.

A path to a generic declaration without a `SpecializedValue` refers to the generic declaration itself, which is no type and no function.
Its classifier is the `GenericClassifier` of the path, which classifies that path alone.
`getContentOfPath` gives the content that a path reaches: the content that the generic content wraps for a `SpecializedValue`, and the content of the declaration for any other path, which is the generic content when the declaration is generic.
A member of a generic declaration is named through a `SpecializedValue`, as the field `Box<Int>.v` is, and `getStaticMemberRef` accepts no other base for such a member.
A path therefore holds the generic arguments of each generic declaration that it goes through.
The generic arguments of a `SpecializedValue` include an argument for each witness parameter, after the arguments of the declared parameters, and `appendValue` writes the arguments of the declared parameters alone.
The argument of a type parameter is a type, and the argument of a value parameter is a _compile-time value_, which is one of the following:

- An `IntValue`
- The path to an enum case
- The path to a generic value parameter, as in the type `Fixed<N>` inside `struct Fixed<let N : Int>`
- A stuck call, as in the type `Fixed<N + 1>` there

The path to a constant that a `@Compile let` declares is no compile-time value: the value of the constant stands in its place.
The path to a constant that a `@Link let` declares is no compile-time value yet, and the checker reports such a generic argument as not supported.
The argument of a witness parameter is a witness: the path to a stated conformance of a nominal type, which is a member of its stating declaration, an implied witness, or an abstract witness.
For `struct S : I {}` and `struct V<T : I> {}`, the type `V<S>` is the `SpecializedValue` whose operands are the `DirectDeclRef` of `V`, the type `S`, and the `StaticMemberRef` of the conformance of `S`.

The level of a path follows from the content class of the declaration that it reaches: the schema of the content classes marks the classes whose declarations declare a type.
A path to a generic declaration has the level that its leaf content gives, with or without generic arguments.
The level of a path therefore does not show that the path is a type that a variable can have: the path `Box` has the level of a type and is no type, and the content that `getContentOfPath` gives tells such a path from the type `Box<Int>`.

A value that is stated in terms of the generic parameters of a declaration, as the type `T` of the field `v` is, says what holds at any generic arguments.
`ValueTable::substituteArgumentsOfPath` gives what such a value is at the generic arguments of a path: it replaces each reference to a generic parameter by the argument that a `SpecializedValue` on the path gives that parameter, so the type `T` is `Int` at the path `Box<Int>.v`.
A reference to a generic parameter of a declaration that the path does not specialize stays as it is.
`ValueTable::substituteArgumentsOfWitness` does the same for a value that is stated in terms of the parameters of an interface, with a witness of a conformance proposition.
It replaces three kinds of reference:

- The conforming type of the proposition takes the place of the conforming type of the interface.
- The generic arguments of the path to the interface take the place of its generic parameters.
- The witness takes the place of each reference to the self witness parameter of the interface.

Either substitution can give the witness parameter of the root of the witness of a `DynamicMemberRef` a conformance of a nominal type, and the reference then becomes what the nominal type provides for the requirement: for `func f<T : I>(a: T.A)` and `struct S : I { typealias A = Int; }`, the type `T.A` is `Int` at the path `f<S>`.
A fact of `Satisfaction` states what a nominal type provides, and a table of values reads no facts, so the caller of a substitution passes a _requirement reducer_ (`RequirementReducer`), which says what a requirement is through a conformance.
A reference through a chain of conformance requirements asks the reducer once for each step: for `T.A.B`, the substitution asks first for the witness that satisfies the conformance requirement of `A`, and then for `B` through that witness.
A step for which the reducer gives the error value makes the whole reference the error value.
What a nominal type provides for the conformance requirement of a base to which the nominal type has no stated conformance is an implied witness, so the reducer can then give a `DynamicMemberRef` again.
It gives the first witness of the nominal type that proves the proposition of the base at the generic arguments of the conformance: the reference to the requirement through the conformance, unless an earlier witness of the nominal type proves that proposition.
A substitution into an implied witness asks the reducer in the same way, with the witness that the implied witness goes through at the new generic arguments.
A substitution can also give the witness of a `DynamicMemberRef` another abstract witness.
The reference to a conformance requirement through an abstract witness is an abstract witness itself, and another witness can prove the same proposition, so the substitution asks the reducer for the witness to use in the place of that reference.
A reducer gives one witness for every reference that proves one proposition, so that the values of a compile hold one witness for one proposition, or gives none, and the substitution then keeps the reference.
A reference to a generic declaration holds no generic argument with an error, so a substitution that gives an argument an error makes that whole reference the error value as well, and with it a member of the reference and a conformance proposition about it.

A _stuck call_ (`CallValue`) is a call of a function whose result the front end does not compute: an argument of the call is not known yet, or the operation of the function gives no value for the arguments.
In `N + 1` inside `struct Fixed<let N : Int>`, for example, the value of the generic value parameter `N` is not known.
Its operands, after its type, are the path to the function and the value of each argument of the call.
The function of a stuck call states a _known operation_: an operation whose result the front end can compute from constants.
A function states one with the attribute `[KnownSemantics("name")]`, which says that the front end knows the semantics of the function, and whose argument is the name of the operation.
`findKnownOperationOfFunction` reads the attribute from any function, and [the checker](../checker/checker.md#generic-arguments) takes it at its word only on a function of the core module, so a call of a function of another module has no compile-time value, whatever attribute the function carries.
The known operations are the sum, the difference, the product, the quotient, the remainder and the negation of integers of the type `Int`.
`ValueTable::getCallValue` gives the value of a call of such a function: the constant that the operation computes, when each argument is a constant and the operation gives a value for them, and the stuck call otherwise.
`tryComputeKnownOperation` computes a known operation with `MathIntOps`, the arithmetic with which the passes over the IR fold the same operations, so a sum, a difference, a product or a negation that the 32 bits of an `Int` do not hold wraps around.
An operation gives no value for a division or a remainder with a divisor of zero, nor for one of the least `Int` by -1, whose result depends on the target.
Such a call is a stuck call whose arguments are constants, which no generic argument changes, and the later stages of the compiler get the call as it is.
A substitution replaces the generic parameters in the arguments of a stuck call and gives the results to `getCallValue`, so `N + 1` is the constant `4` at the path `Fixed<3>`.
Two stuck calls are one value exactly when they call one function with the same arguments.
The value table knows no law of arithmetic, so `N + 1` and `1 + N` are two values.
`appendValue` writes a stuck call of an operator as the source text does, as in `(N + 1) * 2`, and any other stuck call as the name of its function before its arguments.

`KindOfPropositions` is the classifier of a proposition, and a proposition is the classifier of each of its witnesses.
The one class of propositions at present is `ConformanceProposition`: the proposition that a type conforms to an interface holds the path to the interface, with the generic arguments of a generic interface, and the type.

`appendValue` writes a value in a form for a person to read, which follows the source text where the source text has a form, as in `(S, inout S.T) -> ()`, and as in `S : I` for a conformance proposition.

Nothing but the unit tests uses the value of the class `KindOfContracts`, which the table creates, or creates a value of the class `StringValue` yet: no rule of the checker expects a contract, and the checker does not check a string literal.

### Typed References

A `const Value*` can point to a value of any sort, so a function that takes one cannot say in its signature which sort it requires.
A _typed reference_, which `slang-remastered-value-refs.h` declares, states the sort in its C++ type: a `ValueRef<C>` is a pointer to a value of the _semantic category_ `C`, or null.
A category is a C++ type without instances that states the test for its values, and names a parent category that contains them all.
There are three sorts of category:

- A _category of a value class_ holds the values of one value class, or of a class that it contains.
  The schema of the value classes gives each class a category with the name of the class, as `TupleType` and `Path`.
- A _category by classifier_ holds the values that one classifier classifies, and the error value, which stands in for a value of any classifier.
  `ProperType` holds the types that a variable can have, `Interface` holds the interfaces, and `Kind` holds the kinds.
- A _category of paths_ holds the paths that reach a content of one content class, or of a class that it contains.
  The schema of the content classes gives each class its category, as `StructDeclContent` for `Struct` and `GenericDeclContent` for `Generic`, and `DeclRef<D>` is another name for a `ValueRef<D>` of such a category.

`as<C>(value)` gives a reference to the value when the value belongs to `C`, and a null reference when it does not, so one test gives code both the answer and a reference that carries it.
`cast<C>(value)` gives a reference to a value that must belong to `C`.
A `ValueRef<C>` converts to a `const Value*`, and to the `ValueRef` of the parent of `C` and of each category that the chain of parents leads to.
It converts to no other category that holds the values of `C`: a reference to a path to a struct does not convert to a reference to a proper type.
A membership test reads the value alone: the classifier of a path to a variable or to a function follows from facts that an analysis computes, so no category is about such a classifier.
Most of the code that tests the class of a value was written before the typed references, and still tests with `isValueOfClass` and passes a `const Value*` on.

### Core Types

The core module declares its types in the language, as structs without fields, and the compiler knows what some of them stand for.
A _core type_ is a struct of the core module that the compiler knows by its name, and `slang-remastered-core-types.h` lists the core types as the enumeration `CoreType`:

- The _scalar core types_ are the struct `Bool` and the structs of numbers, each of which is a type.
  The structs of numbers are the following:

  - Signed integers: `Int8`, `Int16`, `Int32`, `Int`, `IntPtr` and `Int64`
  - Unsigned integers: `UInt8`, `UInt16`, `UInt32`, `UInt`, `UIntPtr` and `UInt64`
  - Floating-point numbers: `Float16`, `Float32` and `Float64`

  A value of `Int`, `UInt`, `IntPtr` or `UIntPtr` has at least 32 bits, and can have more on a target.

- The _generic core types_ are the generic structs `Array`, `Vector`, `RWStructuredBuffer`, `StructuredBuffer`, `ConstantBuffer` and `ParameterBlock`.
  A generic struct is no type, and a reference to it at generic arguments is one, as `Vector<Int, 3>` is.

- The _byte address buffer types_ are the structs `ByteAddressBuffer` and `RWByteAddressBuffer`, each of which is a type.
  A value of either is a buffer of bytes, in which a program reads a value of a type that it chooses at a location, and writes one there in an `RWByteAddressBuffer`.

A type is _of a core type_ when it is that core type, for a core type without generic parameters, or that generic core type at generic arguments.
`Array` and `Vector` take an element type and an element count.
`RWStructuredBuffer` and `StructuredBuffer` take an element type, and a type of either is a _buffer type_.
`ConstantBuffer` and `ParameterBlock` take an element type as well, and a type of either is a _parameter group type_.
A _parameter group_ is a value of such a type: it holds one value of the element type, its _element_, which a program can read and cannot write.
`tryGetCoreTypeOfType` finds the core type that a type is of, and `tryGetCoreTypeOfDeclaration` finds the core type that a declaration declares.
The checker, lowering, and the shim of the remastered library each give the core types a meaning, and each asks these functions which core type it has in hand.

## Bodies

A _body node_ is a checked expression, a checked statement, a case of a checked `switch` statement, or a clause of a checked `do`-`catch` statement.
The description of body nodes uses the following terms:

- An _expression_ is a body node that denotes something, and that records the _classifier_ of what it denotes.
  An expression of a body denotes a value or a place when the program runs.
  Its classifier is the _type_ of the expression: the type of that value, or of the value that the place holds, which is a proper type or the error value.
- A _place_ is somewhere that holds a value, such as a variable or a field of a variable.
  An expression that denotes a place does not denote the value that the place holds: a `Read` node gets that value, and a `Write` node replaces it.
  Such an expression holds the _accesses_ that the place allows: whether the value that the place holds can be read, replaced as a whole, and changed where it is.
- A _statement_ is a body node that the program runs for its effect.
- The _node class_ of a body node says what the node is, and which parts it has.
  Node classes are concrete or abstract, as content classes are, and the abstract classes are `Expr`, `Stmt`, and `Loop`, which `Stmt` contains.
  Two concrete classes are neither expressions nor statements: a `SwitchCase` is a part of a `Switch`, and a `CatchClause` is a part of a `DoCatch`.

A body node is a `BodyNode`, which `slang-remastered-bodies.h` declares, and the schema `slang-remastered-body-defs.lua` lists the node classes.
Nothing changes a body node once the analysis that created it has stored its result.
Every node names the node of the syntax tree that it came from.
While it checks a term, the checker also makes an expression for a term that denotes a type, an interface, a module or a generic declaration, as [the description of the checker](../checker/checker.md#type-terms) describes: a `ValueExpr` whose classifier is no proper type, which is a kind, the type of modules, or the classifier of the generic declaration.
No body holds such an expression, and the verifier rejects an expression of a body whose classifier is no proper type.

The node classes of expressions are the following:

| Node class              | Type                                                                                                            | Is it a place?                                 | Nodes beneath it                                                                                                                                                                                                | Meaning                                                                                                                                                                                      |
| ----------------------- | --------------------------------------------------------------------------------------------------------------- | ---------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `ValueExpr`             | The type of the constant, of the variable, of the enum case, of the generic value parameter, or of the function | When its value refers to a variable            | None                                                                                                                                                                                                            | Its value: a constant, a reference to a function, to an enum case, to a generic value parameter, or to a variable that is no field of an instance                                            |
| `ThisExpr`              | The type of the instance                                                                                        | Yes                                            | None                                                                                                                                                                                                            | The instance that a member of a type works on                                                                                                                                                |
| `Read`                  | The type of the place                                                                                           | No                                             | An expression that is a place                                                                                                                                                                                   | The value that a place holds                                                                                                                                                                 |
| `Call`                  | The result type of the callee                                                                                   | No                                             | The callee, and then a node for each parameter of its function type                                                                                                                                             | The result of a call                                                                                                                                                                         |
| `Try`                   | The type of its call                                                                                            | No                                             | A `Call` of a function that throws                                                                                                                                                                              | The result of a call that can end with a [thrown error](#thrown-errors) instead of a result                                                                                                  |
| `Member`                | The type of the field                                                                                           | When the expression beneath it is one          | An expression of the type of the field's owner                                                                                                                                                                  | A field of an instance; its value is the reference to the field                                                                                                                              |
| `Element`               | The element type of the array or of the vector                                                                  | When the array or the vector beneath it is one | An expression of an array type or of a vector type, and then an expression of an integer type that is no place                                                                                                  | An element of an array or of a vector: the one that the index chooses                                                                                                                        |
| `BufferElement`         | The element type of the buffer                                                                                  | For an `RWStructuredBuffer`, with every access | An expression of a buffer type that is no place, and then an expression of an integer type that is no place                                                                                                     | An element of a buffer: the one that the index chooses                                                                                                                                       |
| `ParameterGroupElement` | The element type of the parameter group                                                                         | Yes, with the access of reading alone          | An expression of a parameter group type that is no place                                                                                                                                                        | The element of a parameter group                                                                                                                                                             |
| `Swizzle`               | A vector type with the element type of the vector beneath it, and one element for each constant                 | No                                             | An expression that is no place, of a vector type whose element count is a constant, and then two to four `ValueExpr` nodes, each a constant of the type `Int` that is the position of an element of that vector | A vector of elements of the vector beneath it: the element at the position that each constant states, in the order of the constants                                                          |
| `MakeTuple`             | A tuple type                                                                                                    | No                                             | An expression for each element                                                                                                                                                                                  | A tuple of the values of its elements                                                                                                                                                        |
| `MakeArray`             | An array type whose element count is a constant                                                                 | No                                             | An expression for each element, of the element type, that is no place                                                                                                                                           | An array of the values of its elements                                                                                                                                                       |
| `MakeVector`            | A vector type whose element count is a constant                                                                 | No                                             | Expressions that are no places, each of the element type or of a vector type with that element type and a constant element count, which together state as many elements as the type has                         | A vector of the elements that its parts state in order: a part of the element type states one element, and a part that is a vector states its elements                                       |
| `MakeVectorFromScalar`  | A vector type                                                                                                   | No                                             | One expression of the element type that is no place                                                                                                                                                             | A vector whose elements all have the value of the expression                                                                                                                                 |
| `Conditional`           | The type of its two values                                                                                      | No                                             | A condition, the value when the condition holds, and the value when it does not                                                                                                                                 | One of two values: the code computes the condition, and then only the value that the condition chooses                                                                                       |
| `DefaultValue`          | The type of the parameter                                                                                       | No                                             | None                                                                                                                                                                                                            | The default value of a parameter, which a call passes where it leaves out the argument; its binding is the binding of the parameter, whose `Initializer` fact is the expression of the value |
| `ErrorExpr`             | The error value                                                                                                 | No, and it can stand where a place must        | None                                                                                                                                                                                                            | An expression that the checker has already reported                                                                                                                                          |

An argument of a `Call` for a parameter of the mode `out`, `inout` or `ref` is a place, and an argument for any other parameter is not.
The nodes after the callee of a `Call` are one for each parameter of the function type of the callee, in their order.
A `Call` of a function that is called on an instance therefore has the expression of the instance first, for the first parameter of the function type, then the arguments that the call states, and then a `DefaultValue` for each argument that the call leaves out.
A `Call` whose callee has a function type with an error type is a call of a _function that throws_, and the node that holds such a call is a `Try`.

The node classes of statements are the following:

| Node class             | Parts                                                                                   | Nodes beneath it                                                                                                                | Meaning                                                                                                                      |
| ---------------------- | --------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------- |
| `LocalLet`, `LocalVar` | The binding of a local variable, and its type                                           | The initial value of the variable, when it has one                                                                              | The declaration of a local variable                                                                                          |
| `Write`                | None                                                                                    | An expression that is a place, and then the expression of the new value                                                         | The replacement of the value that a place holds                                                                              |
| `ExprStmt`             | None                                                                                    | An expression                                                                                                                   | The evaluation of an expression for its effect                                                                               |
| `BlockStmt`            | None                                                                                    | Statements                                                                                                                      | The statements of a block, in their order                                                                                    |
| `If`                   | None                                                                                    | The condition, the statement to run when it holds, and then the statement to run when it does not, when the source text has one | A choice between statements                                                                                                  |
| `While`                | None                                                                                    | The condition, and then the statement to repeat                                                                                 | A loop that tests its condition before each run of its statement                                                             |
| `DoWhile`              | None                                                                                    | The condition, and then the statement to repeat                                                                                 | A loop that tests its condition after each run of its statement                                                              |
| `For`                  | None                                                                                    | The condition, the statement to repeat, and then the step, which is a statement, when the source text has one                   | A loop that tests its condition before each run of its statement, and runs its step after each run                           |
| `ForIn`                | The binding of a local variable, and its type                                           | The sequence, which is an expression, and then the statement to repeat                                                          | A loop that runs its statement once for each element of its sequence, in order, with the variable as that element            |
| `Switch`               | None                                                                                    | The subject, which is an expression, and then a `SwitchCase` for each case                                                      | A choice among statements by the value of the subject                                                                        |
| `Return`               | None                                                                                    | The expression of the result, when the statement has one                                                                        | A return from the function                                                                                                   |
| `Break`, `Continue`    | The loop or the `Switch` that a `Break` leaves, or the loop that a `Continue` continues | None                                                                                                                            | A jump out of a loop or of a `Switch`, or to the next iteration of a loop                                                    |
| `Throw`                | None                                                                                    | The expression of the thrown error                                                                                              | The end of the run of the code around it with a [thrown error](#thrown-errors)                                               |
| `DoCatch`              | None                                                                                    | A statement, and then a `CatchClause` for each clause                                                                           | The run of a statement, and of a clause when that statement ends with a [thrown error](#thrown-errors) that the clause takes |
| `Discard`              | None                                                                                    | None                                                                                                                            | The end of the run of a fragment shader, whose fragment the graphics system discards                                         |
| `Defer`                | None                                                                                    | The deferred statement                                                                                                          | The deferral of a statement until control leaves the scope of the `Defer`                                                    |
| `ErrorStmt`            | None                                                                                    | None                                                                                                                            | A statement that the checker or the parser has already reported                                                              |

`Loop` contains `While`, `DoWhile`, `For` and `ForIn`.
A `Continue` ends the run of the statement that its loop repeats, so the step of a `For` runs after it, and a `ForIn` goes on with its next element.
A label of the source text has no body node: a `Break` or a `Continue` refers to the node of its loop or of its `Switch`, whether the source text names that statement with a label or not.

A `For` is the loop of a _C-style `for` statement_, which has an initializer, a condition and a step between its parentheses, and "`for` statement" means that statement here.
A `for` statement without a condition gives a `For` whose condition is the constant `true`.
The initializer of a `for` statement is no part of its `For`: a `for` statement with an initializer gives a `BlockStmt` that holds the statement of the initializer and then the `For`, so that a variable that the initializer declares is in scope to the end of that block, as any local variable is.

A `ForIn` is the loop of a `for`-`in` statement.
Its sequence is the value of an array, which the program computes once, before the first run of the statement to repeat.
A change that the statement makes to a variable that the sequence was read from therefore does not change which elements the loop visits.
The variable of a `ForIn` has the element type of the array, cannot be changed, and is in scope in the statement to repeat alone.
Each run of that statement has a variable of its own, which holds one element.

A `SwitchCase` holds the values of a case, and then the `BlockStmt` of the statements of the case.
Each value is a _constant expression_ of the type of the subject: a `ValueExpr` that is no place, whose value is a constant of the value table or the path to an enum case.
A reference to a generic value parameter is no constant expression, because its value differs between the uses of the generic declaration.
The program runs the statements of the case that holds the value of the subject.
A `SwitchCase` without a value is the case of the label `default`, whose statements run when no case holds the value of the subject, and a `Switch` has at most one.
The values that the source text states beside a `default` label are not in the node, because they do not change when the case runs.
No value stands in two cases of one `Switch`.
The language does not allow a case whose statements can reach their end, and the checker does not report one yet.
Control that reaches the end of such a case leaves the `Switch`, and never goes on to the next case.
An `ErrorExpr` stands in the place of a value for a `case` label that the checker has reported, and for a `default` label that follows another `default` label of its `switch` statement.

A `Defer` holds its _deferred statement_, which the program does not run where the `Defer` stands.
The _scope_ of a `Defer` is the `BlockStmt` that holds it.
A `Defer` that no `BlockStmt` holds is the whole of a part of the statement that holds it, and it is a scope by itself.
That part is one of the following:

- A branch of an `If`
- The statement that a loop repeats
- The first statement of a `DoCatch`
- The statement of a `CatchClause`
- The deferred statement of another `Defer`

When control leaves a scope, the program runs the deferred statement of each `Defer` of that scope that control has passed, in the reverse of the order in which control passed them.
That holds however control leaves the scope: at the end of the scope, with a `Break` or a `Continue` whose statement is around the scope, with a `Return`, or with a thrown error.
A `Discard` ends the run of the program, and no deferred statement runs before it.
Control cannot jump or return out of a deferred statement: a `Break` or a `Continue` beneath a `Defer` leaves or continues a statement beneath that `Defer`, and no `Return` stands beneath a `Defer`.
No [thrown error](#thrown-errors) leaves a deferred statement either: a `DoCatch` beneath the `Defer` takes each thrown error that arises beneath it.
A thrown error whose type has an error is not held to that rule: the checker has reported the type, and does not decide where such a thrown error goes.

A local variable is a declaration, with a binding and a content of the class `LocalBinding`.
Its binding stands alone in a scope of its own, whose parent is the scope of the statements before it, so that a [lookup](../checker/checker.md#lookup) from a later statement of the block finds the variable, and a lookup from an earlier statement does not.
The declarations of the module hold neither that scope nor that binding: the body node of the declaration is what refers to the binding, and the type of the variable is a part of that node and no fact of an analysis.
A `ValueExpr` whose value is the direct reference to the binding denotes the variable.
The variable of a `CatchClause` is a local variable too, and a lookup from the statement of the clause finds it.

`appendBodyNode` writes a body node in a form for a person to read, as in `(Return (Call + (Read a) 1))`, and `verifyBodyNode` checks that a node, and each node beneath it, has the parts that the tables above give its class.

### Thrown Errors

A _thrown error_ is a value with which a piece of code ends in place of running to its end.
It is a value that the program computes when it runs, and has nothing to do with the error value, an `ErrorExpr`, an `ErrorStmt` or a type _with an error_, which stand for a mistake that the checker has reported.
The nodes of two classes give rise to a thrown error:

- A `Throw` gives rise to the value of its expression.
- A `Try` gives rise to the thrown error that its call ends with, when the call ends with one.
  The type of that thrown error is the error type of the function type of the callee.

A thrown error ends the run of each statement around the node that gave rise to it, from the innermost, until a `DoCatch` takes it or it leaves the function.
A `DoCatch` holds a statement, and then one `CatchClause` or more.
A `CatchClause` holds one statement, and it is of one of two forms:

- A clause with a type takes the thrown errors of that type.
  It has the binding of a local variable of that type, which holds the thrown error while the statement of the clause runs.
- A clause without a type takes the thrown errors of every type, and it has no binding.

A `DoCatch` takes a thrown error that arises beneath its first statement when one of its clauses takes the thrown errors of that type.
The program then runs the statement of the first such clause, and goes on after the `DoCatch`.
The clauses take the thrown errors of the first statement alone: one that arises beneath the statement of a clause goes on to the statements around the `DoCatch`.

A thrown error that no `DoCatch` takes leaves the function, which then ends with it.
The type of such a thrown error is the error type of the function type of the declaration.
A body node does not say which declaration it is the body of, so `verifyBodyNode` does not check that rule; the checker does.

## Analyses

The description of facts uses the following terms:

- An _analysis_ computes one kind of fact about a declaration.
- A _fact_ is the result of one analysis for one declaration, or, for the analysis `Satisfaction`, for one conformance of a nominal type and one requirement of the interface of that conformance.
  Its _key_ is the analysis and the binding of the declaration.
  The key of a fact of `Satisfaction` also holds the binding of the requirement.
  When the conformance is an implied conformance, the key holds its implied witness as well, and the binding of the key is that of the stated conformance of the nominal type at the root of the implied witness.
  A fact is a value or a body node, and the fact of some analyses about some declarations is nothing at all.
  A fact about a generic declaration is stated in terms of the generic parameters of the declaration.
- An _entry_ is what the analysis tables hold for one fact.
  An entry is absent until something asks for its fact, running while the analysis computes the fact, and complete from then on.
  A complete entry never changes.

The schema of the content classes lists the analyses, and says which content classes each analysis is about.
There are six analyses at present:

| Analysis            | Declaration                                                                                          | Fact                                                                                                                                                                                                                                                                                                                                          |
| ------------------- | ---------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `Signature`         | A variable of any category, a parameter, a variable without a category, or a property                | The type that the declaration states, or the type of its initial value when it states no type                                                                                                                                                                                                                                                 |
|                     | A function, an entry point, or a constructor                                                         | A function type                                                                                                                                                                                                                                                                                                                               |
|                     | A type alias                                                                                         | The type that the alias names                                                                                                                                                                                                                                                                                                                 |
|                     | An enum case                                                                                         | The type of the `enum` declaration that holds the case                                                                                                                                                                                                                                                                                        |
|                     | A subscript                                                                                          | The type of the elements, which the subscript states as its result type                                                                                                                                                                                                                                                                       |
|                     | A witness parameter                                                                                  | The proposition that a witness for the parameter proves, or the error value when the checker has reported its constraint                                                                                                                                                                                                                      |
|                     | A generic value parameter                                                                            | The type that the parameter states after its name, or the error value when the checker has reported it                                                                                                                                                                                                                                        |
|                     | A conformance requirement                                                                            | The proposition that its base states, about the conforming type of its interface or about its associated type, or the error value when the checker has reported the base                                                                                                                                                                      |
| `Initializer`       | A variable of any category, a parameter, or a variable without a category                            | The expression of the initial value of the variable or of the default value of the parameter, or nothing when it has none                                                                                                                                                                                                                     |
| `Body`              | A callable                                                                                           | The `BlockStmt` of the body of the declaration, or nothing when it has none, or when the instance that the body works on has a type with an error, or is an instance of the conforming type of an interface                                                                                                                                   |
| `ExtendedType`      | An extension                                                                                         | The nominal type that the term before the bases clause of the extension names, in terms of the generic parameters of a generic extension, or the error value when the checker has reported the extension                                                                                                                                      |
| `ConformanceTarget` | A conformance                                                                                        | The proposition that the conformance states, or the error value when the checker has reported its base, or, for a conformance that an extension states, has reported the extended type of the extension                                                                                                                                       |
| `Satisfaction`      | A stated conformance of a nominal type or an implied conformance, and a requirement of its interface | What the conforming type provides for the requirement: the path to the function that satisfies a requirement that is a function, the type that satisfies an associated type, or the witness that satisfies a conformance requirement. The error value when the type provides nothing for it, or when the checker cannot judge whether it does |

The function type of a function has one parameter for each parameter of the declaration, with the passing mode that the parameter states, and the type of each parameter is a fact of its own.
A function that states no result type has the tuple type without elements as its result type.
A constructor states no result type either, and the result type of its function type is the type of the instance that the constructor creates.
A function that is a member of a nominal type, of an interface or of an extension, and that does not carry the modifier `static`, is _called on an instance_.
Such a function takes the instance as the first parameter of its function type.
That parameter has the mode `inout` when the declaration of the function states the attribute `[mutating]`, which lets the function change the instance where it is, and the mode `in` otherwise: `getPassingModeOfInstanceOfFunction` gives the mode.
The type of the instance of a function of a nominal type is the nominal type, the type of the instance of a function of an extension is the extended type of the extension, and the type of the instance of a function of an interface is the conforming type of the interface.
`getInstanceSourceOfCallable` tells how a callable gets the instance that its body works on, and `getDeclaredParamsOfFuncType` gives the parameters of a function type that stand for the parameters of the declaration.

`AnalysisTables`, which `slang-remastered-analyses.h` declares, holds the entries, and computes nothing: [the checker](../checker/checker.md#checking-declarations) runs each analysis and stores its result.
A fact about a declaration with an error is still a value or a body node, in which the error value, an `ErrorExpr` or an `ErrorStmt` stands for each part that the error concerns.
The analysis `Body` gives nothing for a callable whose body works on an instance that has a type with an error: a function that is called on such an instance, or a constructor that returns one.
The checker reports a constructor of an interface as not supported yet, where it computes the function type.
It does not check the body of a function of an interface that is called on an instance yet: the analysis `Body` reports such a body as not supported, and gives nothing for the function.

The proposition that a conformance of a nominal type states holds the nominal type, and the interface that the base of the conformance names, at the generic arguments that the base gives it.
For `struct Box<T> : I<T> {}`, the proposition is `Box<T> : I<T>`.
For a conformance that an extension states, the nominal type is the extended type of the extension, so the proposition of the conformance of `extension<T> Box<T> : I<T> {}` is `Box<T> : I<T>` as well.

`Satisfaction` is the one analysis with several facts about a declaration.
It has one fact for each requirement of the interface in the proposition of a stated conformance of a nominal type, and none for a conformance whose fact of `ConformanceTarget` is the error value.
It also has one fact for each requirement of the interface of each implied conformance that follows from that conformance.
The _witness of a key_ of `Satisfaction` is the witness of the conformance that the key names, in terms of the generic parameters that the stating declaration can name: the implied witness that the key holds, or, when the key holds none, the path to the conformance of its binding from inside the stating declaration.
A fact of `Satisfaction` _introduces_ an implied witness when its value is the reference to the requirement of its key through the witness of its key.
Only the fact about the conformance requirement of a base to which the nominal type has no stated conformance can be such a reference.
The facts about the implied conformance of that implied witness have keys that hold the implied witness, beside the binding of the stated conformance of the nominal type and the binding of the requirement.
`appendKeysOfFacts` gives the keys of the facts of an analysis about a declaration.
It reads the keys of `Satisfaction` from three kinds of facts:

- The fact of `ConformanceTarget` about the stated conformance of the nominal type
- The facts of `Satisfaction` that introduce implied witnesses
- The fact of `Signature` about the conformance requirement of each implied witness, which states the interface of the implied conformance

It therefore gives no key while the tables do not hold the first of these facts, and gives more keys as the tables come to hold more of the others.
A fact of `Satisfaction` that is the error value does not say that the checker reported the requirement or the conformance.
As [the description of the analysis](../checker/checker.md#the-analysis-satisfaction) says, the diagnostic can be about any of the following:

- A member of the type that has the name of the requirement
- An earlier requirement with that name
- The declaration of the requirement itself
- An associated type that the type of a function requirement or the base of a conformance requirement names, and that the type does not satisfy
- The member that satisfies the associated type of a conformance requirement
- An earlier base of the bases clause that states a conformance requirement

Once the checker has checked a module, the tables hold a complete entry for each fact of each analysis about each declaration that the analysis is about.
`verifyAnalyses` checks that, and checks that each fact has the form that the table above gives it, with `verifyBodyNode` for a fact that is a body node.

## The Schema of the Content Classes

`slang-remastered-decl-defs.lua` is the schema of the declarations.
It lists the content classes, says which scopes a content of each class holds, whether a name can refer to a member of a declaration of the class, whether a declaration of the class is overloadable and whether it declares a type, gives each concrete class a description for diagnostics, lists the analyses and the classes that each is about, and holds the table of rates above.
[Text templates](../front-end.md#generated-code) generate the enumerations `DeclContentClass` and `Analysis`, and the tables behind `getDeclContentClassInfo`, `getNameOfAnalysis` and `findRateInfo`, from it.

A change that adds a content class adds a definition to the schema, and then teaches the collection to create a content of the class.
The class `LocalBinding` is the one class whose contents the collection does not create: the checking of a body creates the content of a local variable.
A change that adds a rate adds an entry to the table of rates of the schema, and a row to the table above.
A change that adds a category of variables adds a content class to the schema as well, and a rule of placement for the class to `../checker/slang-remastered-validation-defs.lua`, which allows a class nowhere until a rule names it.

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
  A content holds each of the two scopes, a parameter scope and a member scope, exactly when the schema gives its class that scope.
- **Scopes.**
  The owner of a scope is the content that holds it.
  Only the member scope of the module has no parent, and only that scope imports a scope.
  A scope holds its named bindings a second time, in the order of their names, for the lookup of a name.
- **Parameter scopes.**
  The parameter scope of an interface holds two bindings: its conforming type, and then its self witness parameter.
  In the parameter scope of a generic content, the witness parameters stand after the declared parameters.
  The first of them have each the type ascription clause of exactly one type parameter of the scope as their node, and after them stands one witness parameter for each `where` clause of the declaration that states a conformance proposition, in the order of those clauses.
- **Conformance requirements.**
  Each conformance requirement of an interface stands at a position that says which declaration states it.
  The requirements of the bases of the interface stand before every binding of another class in the member scope.
  The requirements of the bases of an associated type stand right after the associated type, one after another.

`verifyDeclarations`, which `slang-remastered-decl-verifier.h` declares, checks these properties.

## Tests and Tools

The unit tests of the declarations are in `../../front-end-unit-test/unit-test-declarations.cpp`, among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end).
They test the declarations through the checker that creates them.
The unit tests of values are in `unit-test-values.cpp`, in the same directory, and they build values directly.

`dumpDeclBinding`, which `slang-remastered-decl-dump.h` declares, renders a binding and everything beneath it as text.
The tests state the declarations that they expect in that form, and the dump tool writes the declarations of a file in it to standard output, and the diagnostics of the checker to standard error:

```bash
./build/remastered/Release/bin/slang-remastered-dump -decls file.slang
```

Given analysis tables, the dump writes each fact with the declaration that it is about, as in `(Field name:x Signature:{Float})`, and it writes a fact that is a body node as `appendBodyNode` does.
The mode `-hir` of the dump tool checks the declarations of a file, and shows them with their facts:

```bash
./build/remastered/Release/bin/slang-remastered-dump -hir file.slang
```

## Decomposition and Ownership

Beside this document, the directory holds the following files:

- `slang-remastered-decl-defs.lua` is the schema of the content classes, of the analyses and of the rates.
- `slang-remastered-decls.h` declares the content classes, the analyses, the structs `Scope`, `DeclBinding` and `DeclContent`, and what a program can ask about a class, an analysis or a rate. `slang-remastered-decls.cpp` holds the tables behind those questions, and the functions that answer a question about a scope or a binding.
- `slang-remastered-decl-dump.h` and `slang-remastered-decl-dump.cpp` hold the dump.
- `slang-remastered-decl-verifier.h` and `slang-remastered-decl-verifier.cpp` hold the verifier.
- `slang-remastered-value-defs.lua` is the schema of the value classes.
- `slang-remastered-values.h` and `slang-remastered-values.cpp` hold the struct `Value`, the `ValueTable`, the functions that read the parts of a value, and `appendValue`.
- `slang-remastered-value-refs.h` holds the typed references to values and their semantic categories.
  `slang-remastered-values.cpp` defines the membership tests of the categories by classifier and of the categories of paths.
- `slang-remastered-core-types.h` and `slang-remastered-core-types.cpp` hold the enumeration `CoreType` and the functions that find the core type of a declaration or of a type.
- `slang-remastered-body-defs.lua` is the schema of the node classes of body nodes.
- `slang-remastered-bodies.h` and `slang-remastered-bodies.cpp` hold the struct `BodyNode`, `appendBodyNode`, and `verifyBodyNode`.
- `slang-remastered-analyses.h` and `slang-remastered-analyses.cpp` hold the analysis tables and their verifier.
