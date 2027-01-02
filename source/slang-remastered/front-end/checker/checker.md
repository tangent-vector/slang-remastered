# The Checker

The checker is the part of the [remastered front end](../front-end.md) that turns the [concrete syntax trees](../cst/cst.md) of a module into [the HIR](../hir/hir.md), and reports what the module gets wrong beyond its syntax.
`checkModule` runs it on a module, as [the section on modules](#checking-a-module) describes.
At present it has four parts, which work on the declarations of a module:

- [Collection](#collection) creates the scopes, bindings and contents of the module from its syntax trees.
- [Validation](#validation) reports each declaration that stands where the language does not allow it, each modifier that a declaration may not carry, and each declaration with a part that it cannot have or without a part that it needs.
- [Lookup](#lookup) finds the declarations that a name can refer to from a scope.
- [Checking declarations](#checking-declarations) computes the facts of the analyses:
  - The type of each variable and of each function, with the type terms that state them
  - The proposition that each constraint of a generic declaration states, and that each base of an interface or of an associated type states
  - The checked form of each initial value and of each function body, with their [expressions](#expressions) and [statements](#statements)
  - The type that each [extension](#the-analysis-extendedtype) extends
  - The proposition that each [conformance](#the-analysis-conformancetarget) states
  - What a nominal type provides to [satisfy](#the-analysis-satisfaction) each requirement of an interface that the nominal type conforms to

Collection, validation and the checking of declarations are steps that run once for a module, in that order.
A _nominal type_ is a struct or an enum, and a `struct` declaration and an `enum` declaration are the two _nominal type declarations_.
What this document says about the bases, the conformances and the members of a nominal type holds for a struct and for an enum alike.
The checker reads each base of a nominal type declaration or of an extension as a conformance, and each base of an interface or of an associated type as a conformance requirement.
A base of a nominal type declaration states a conformance of the type that the declaration declares, and a base of an extension states a conformance of each type that the extension [applies to](#conformances-that-extensions-state).
What this document says about a stated conformance of a nominal type holds for both, unless it names one of the two.
It reads each constraint of a generic declaration as a witness parameter: the constraint that a generic type parameter states after its name, and the constraint of a `where` clause that states a conformance proposition.
It does not look at a `where` clause with any other proposition, or at a `where` clause of a declaration without a generic parameters clause, such as an associated type, or a function without generic parameters inside a generic nominal type.
[The description of the HIR](../hir/hir.md#concepts) defines the terms that this document uses for declarations: _binding_, _content_, _content class_, _leaf content_, _scope_, _owner_, _callable_, _overloadable_, _conforming type_, _conformance_, _extension_, _stated conformance_, _stating declaration_, _requirement_, _associated type_, _conformance requirement_, _witness_, _abstract witness_, _generic parameter_, _declared parameter_, _witness parameter_, _self witness parameter_, _self witness_, _rate_ and _category_.

The specification under `spec/` does not yet state the rules that the checker implements.
Its passages about lookup, rates and modifiers describe the Slang project's language, and differ from what the checker does.
It also uses the term _nominal type_ for a reference to any type declaration, where this document means a struct or an enum alone.
Until the specification states the rules of the new language, this document and the schemas that it names are their only statement.

## Checking a Module

`checkModule`, which `slang-remastered-module.h` declares, takes the source units of a module, the compile scope that is to own the result, and a sink for diagnostics, and returns the checked module: its binding and its syntax.
It runs [the lexer](../lexer/lexer.md) and [the parser](../parser/parser.md) on each source unit, and then the three steps of the checker.

The _compile scope_ of a module, which `slang-remastered-compile-scope.h` declares, is the owner of every object that the check creates: the memory arena, the lexemes, the syntax of the module, the table of values, and the analysis tables.
Those objects refer to each other by address, and they are valid for as long as the compile scope exists.
A caller of `checkModule` creates a compile scope for each module that it checks.
A compile scope is no scope of declarations, as [the HIR](../hir/hir.md#concepts) defines one: the term says how far the objects of one check reach.

The _core module_ is the module of the declarations that every module can use without an import, such as the types `Int`, `UInt`, `Float32` and `Bool` and the operators on them.
It declares six generic structs as well: `Array`, `Vector`, `RWStructuredBuffer`, `StructuredBuffer`, `ConstantBuffer` and `ParameterBlock`.
It declares the two byte address buffer types, `ByteAddressBuffer` and `RWByteAddressBuffer`.
A function of either type loads a value from a location of the buffer: a `UInt`, a vector of `UInt`, or a value of a type that the call states as a generic argument.
`RWByteAddressBuffer` also declares the functions that store a value at a location, and `ByteAddressBuffer` declares none.
The compiler knows some of the types of the core module by their names, and [the HIR](../hir/hir.md#core-types) calls such a type a _core type_.
The core module also declares aliases of its types under the names that the legacy language gives them, such as `int`, `uint`, `float`, `bool` and `float3`, so that a source file can name the types in a way that both front ends accept.
`Float`, `Half` and `Double` are aliases of `Float32`, `Float16` and `Float64`.
The core module is written in the language, and `slang-remastered-core-module.cpp` holds its text.
`checkModule` checks the core module from that text, with the same steps and in the same compile scope, before the module, and makes the module import the result.
A declaration of a module that is not overloadable therefore hides a declaration of the core module with the same name, and a function of a module adds to the functions of the core module with its name, as [lookup](#lookup) says for any imported module.
This core module is not the builtin module of the same name that the global session of the legacy library holds, and no global session knows of it.
A function of the core module has no body: what it computes is for the later stages of the compiler to know.
A function that carries the attribute `[KnownSemantics(...)]`, as each arithmetic operator of the scalar types does, is the exception: the attribute names the operation of the function for the checker, which [evaluates](#generic-arguments) a call of such a function when the call is at the type `Int` and its arguments are constants.
Each operator of the scalar types of numbers is one generic function, whose type parameter takes each of those types that has the operator, and `Bool` has the comparisons `==` and `!=` as two functions of its own.
The constraint of that parameter is one of two interfaces without requirements: `__BuiltinArithmeticType`, to which each scalar type of numbers conforms, and `__BuiltinIntegerType`, to which each integer type conforms.
`__BuiltinIntegerType` states `__BuiltinArithmeticType` as its base, so a value whose type has the first constraint is an operand of an operator whose type parameter has the second.
A shift, `<<` or `>>`, and its compound assignment have a second type parameter with the constraint `__BuiltinIntegerType`, for the type of the number of bits: that number has any integer type, and the value of a shift has the type of its first operand.
Both interfaces state the attribute `[sealed]`: only a declaration of the module of such an interface can state a conformance to it or state it as a base of an interface, and the checker reports any other declaration that does.
An operator of vectors is generic in the element type, with the same constraint, and in the element count.
Each scalar type of numbers declares two constructors without a body, and a call of one, as in `Float(count)`, converts its argument:

- `init<T : __BuiltinArithmeticType>(value: T)` is generic in the type of its argument, and takes a value of each scalar type of numbers.
- `init(value: Bool)` gives 1 for `true` and 0 for `false`.

`Bool` declares the generic constructor, which gives `true` for every number but zero.
A function of a byte address buffer type has a generic parameter with the constraint `__BuiltinIntegerType` for the type of its location, so that it takes a location of any integer type, with the one exception that this paragraph ends with.
The functions `Load`, `LoadAligned`, `Store` and `StoreAligned` have the type of the value as their first generic parameter.
The `Load` that loads a `UInt` has no generic parameter, and is declared for a location of the type `Int` and for one of the type `UInt` instead: with a generic parameter for the type of its location, the `UInt` of `b.Load<UInt>(0)` could be a generic argument of either `Load`.
The checker therefore reports a call of that `Load` whose location has another integer type, and a program writes `b.Load<UInt>(i)` or `b.Load(UInt(i))` for such a location.

The front end cannot find the module that an `import` declaration names yet, and `checkModule` reports each such declaration as not supported.

## Collection

`collectDeclarations`, which `slang-remastered-collection.h` declares, takes the syntax trees of the source units of a module, and returns the binding of the module.
It is one walk over the declarations of each tree.
The walk creates no binding for three kinds of declaration node, which [the description of the HIR](../hir/hir.md#declarations-without-a-binding) lists: a declaration of the head of a source unit, an erroneous declaration, and an accessor declaration that lacks its keyword.
For every other declaration node, the walk creates a binding and a content, and then walks the declarations that the node holds, each group into a scope of the content: generic parameters, parameters, members, and accessors.

The walk creates six kinds of binding that no declaration node stands for, which [the description of the HIR](../hir/hir.md#interfaces-conformances-and-constraints) describes:

- The binding of a witness parameter, for each constraint of a generic declaration, in the scope of the generic parameters and after the bindings of the declared parameters: first one for each generic type parameter that states a constraint after its name, and then one for each `where` clause that states a conformance proposition
- The binding of the conforming type of an interface, which is the first binding of the parameter scope of the interface
- The binding of the self witness parameter of an interface, which is the second binding of that scope
- The binding of a conformance requirement, for each base of an interface, in the member scope of the interface and before the bindings of the declarations of its body
- The binding of a conformance requirement, for each base of an associated type of an interface, in the member scope of the interface and right after the binding of the associated type
- The binding of a conformance, for each base of a nominal type declaration or of an extension, in the member scope of the stating declaration and before the bindings of the declarations of its body

`collectDeclarations` also takes the bindings of the modules that the module imports, and makes the member scope of the module import the member scope of each.

A declaration with generic parameters gets a second content, of the class `Generic`, which its binding holds and which wraps the content of the declaration itself.
The class of a node decides the class of the content of the declaration itself, with one exception: the content class of a variable declaration is its [category](../hir/hir.md#variables), which `classifyVariable` reads from the keyword and the first rate modifier of the declaration.

The collection judges nothing and reports nothing.
It creates a binding for a declaration that stands where the language does not allow it, such as a field in an enum, in the scope in which the source text puts it, so that the validation can report the declaration and the rest of the checker can still find it.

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
- Two modifiers that the rule allows _exclude_ each other when a node class that the schema lists as _exclusive_ is, or contains, the classes of both.
  The schema lists the classes of rate, visibility, fixity and `static` modifiers, so a declaration can carry one modifier of each.
  The validation reports the later of two such modifiers.
- A declaration that lacks a modifier of a class that the rule requires is reported.
  The one such requirement at present is `static` on a variable with a storage rate inside a type.

A rule that names the class `NominalType` as its owner covers a struct and an enum, so an enum may hold every declaration that a struct may hold, with one exception: only a struct holds fields.
Only an enum holds cases.

The declarations of the head of a source unit have no binding, so the schema has a second list of rules for them, by node class, which the validation applies to the declarations that stand directly in a source unit.

A rule can only speak of the class of a modifier.
Two rules of the language speak of the rate that a rate modifier names, and the validation checks them in code:

- A variable declaration whose keyword and rate state no category has the content class `ErrorVar`.
  The validation reports why its rate modifier states none, and applies no placement rule to it.
- A parameter of an entry point may carry a rate modifier, and its rate must be one that the schema of the HIR marks as a rate of such parameters.

The validation judges no attribute: what an attribute means is up to its declaration, which the checker cannot look up.
The check reads three attributes by name all the same:

- `[KnownSemantics(...)]` on a function of the core module names the [known operation](#generic-arguments) that the function performs.
- `[DiscardableResult]` on a function says that [a statement can drop](#statements) the result of a call of the function.
- `[mutating]` on a function that is called on an instance says that the function [changes the instance](#the-analyses-initializer-and-body) where it is.
  The attribute says nothing about a function that is called on no instance.

The front end also reads two attributes of an entry point by name, in a function that is no step of the check, because the rest of the compiler needs what they state in order to emit code for the entry point.
`readStageAttributes`, which `slang-remastered-stage-attributes.h` declares, reads the _stage attributes_ of an entry point from its syntax tree: `[shader("...")]`, which names the pipeline stage, and `[numthreads(x, y, z)]`, which gives the thread group size of a compute entry point.
A caller of the front end that compiles an entry point calls the function after the check.
The function reports an attribute of one of those names that it cannot read, and a second attribute of the same name, as not supported yet.
It requires neither attribute: it tells its caller which of the two the entry point has, and the caller decides what an entry point without one of them means.

The same header declares two functions that read what the declaration of a parameter of an entry point says.
A caller calls them after the check as well, and they read the syntax tree of the parameter:

- `readSystemValueAttribute` reads the attribute `[SystemValue("...")]`, which names the _system value_ that the parameter stands for: a value that the pipeline gives to a stage or takes from it, such as the identifier of the thread that runs a compute entry point. The attribute can state an index after the name.
  The function reports an attribute of that name that it cannot read, and a second attribute of that name, as not supported yet.
- `hasUniformRate` says whether the parameter has the rate modifier `@Uniform`, which makes it a _uniform parameter_.
  The application that runs a program supplies the value of a uniform parameter as it supplies the value of a program parameter, and a uniform parameter is no input and no output of a pipeline stage.
  The function reports nothing.

A name belongs to one declaration of a scope, unless every declaration of the scope with that name is overloadable.
Where a name has a declaration that is not overloadable, the validation reports each declaration that takes the name after the first one that has it.

The grammar is liberal about the parts of a declaration as well, and the validation checks the rules about them in code, in `validateForm`, for a declaration that stands where a placement rule allows it:

- An entry point has no result type and no effect clause, and its name is an identifier.
- A function has a fixity modifier exactly when it is an operator function with one parameter.
- A constructor has no result type, and a subscript has one.
- A field has a type.
- A variable of the rate `@Group` has no initial value, because each strand of a group would write that value to the one variable that the strands share.
- An extension has a bases clause.
- A parameter has no external label.

A change to the language that moves where a declaration may stand, or which modifiers it takes, edits only the schema, with two exceptions.
Whether a function takes a fixity modifier is the rule of form above, which `validateForm` decides, because the schema allows a fixity modifier on every function.
Which rates a variable or a parameter takes is stated by the table of rates in the schema of the HIR.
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

A lookup reports nothing.
It finds each declaration that is _visible_ from where the name stands, which is each declaration that the walk above reaches, whatever its visibility modifier says.
Whether a declaration that is visible is also _accessible_ there, so that the code may use it, is a separate question, which the lookup does not consider and the checker does not ask yet.
A lookup does not reach the members that a type has through its bases.

`lookUpNameInsideExtension` looks a name up for code that stands in the body of an extension.
Such code names a member of the extended type by its name alone, as the code of the type itself does, and the member scope of the extended type is no scope around that code.
The lookup therefore takes a step of one more kind: from the member scope of the extension to the member scope of the extended type, and from there to the scope around the members of the extension.
A member of the extended type is then farther from the name than a member of the extension, and nearer than a declaration around the extension, such as a generic parameter of the extension or a declaration of the module.
It shadows a declaration around the extension with the same name, as a declaration of any inner scope shadows one of an outer scope.

`Checker::lookUpNameFromCode` looks a name up for a term, and chooses between the two lookups.
For a term inside an extension, it asks for the fact of [`ExtendedType`](#the-analysis-extendedtype) about the innermost extension around the term, and gives `lookUpNameInsideExtension` the member scope of that type.
The lookup reaches no member of an extended type that is the error value, which a diagnostic has reported.
A name that a scope around the code declares keeps that meaning then, although a member of the extended type could have shadowed it, so that the checker still reports the other mistakes of the body.
A name that no declaration has gets no report then, because it could be a member of the type that the extension was meant to extend.

## Checking Declarations

`checkDeclarations`, which `slang-remastered-checker.h` declares, computes [the facts of the analyses](../hir/hir.md#analyses) about the declarations of a module, and stores them in the analysis tables of the compile scope.
The description of the step uses the following terms:

- A _run_ is the computation of one fact by its analysis.
- The _requester_ of a run is the run that asked for its fact, when a run did.
- A _check context_ holds what varies while the checker checks a piece of syntax: the run that the checking is part of, the scope from which names are looked up, the syntax tree that holds the syntax, and the body context when the syntax is part of a body or of an initial value.
- A _body context_ holds what the checker knows about the code that it is checking, which is the body of a callable or the initial value of a variable:
  - The type that a `return` statement returns
  - The error type of the callable, when it throws
  - The type of the instance that `this` denotes, and the accesses that it allows
  - The jump targets: the loops, the `switch` statements and the statements with labels around the statement that the checker is at
  - The `do`-`catch` statements whose `do` statement holds that statement, with the thrown errors that their clauses take
  - The innermost `defer` statement around that statement, and the jump targets and the `do`-`catch` statements that stand around it
  - The type and the accesses of each local variable

  An initial value has none of these, and its body context says so.

### How the analyses run

A fact about one declaration can need facts about other declarations, and a declaration can be used before the place at which the source text writes it.
The checker therefore computes a fact when something first asks for it.
`Checker::requireFact` is the one way to get a fact: it returns the fact when its entry is complete, and otherwise runs the analysis at once, stores the result, and returns it.
`checkDeclarations` asks for every fact of every declaration, in the order of the declarations in the source text, so the tables are complete when it returns.

A request for a fact whose analysis is running means that the fact _depends on itself_: the runs that have begun and not ended form a chain in which each asked for the next, and the request closes the chain into a cycle.
The checker reports the cycle once, and the request returns the error value.
When the chain has more than one run, the diagnostic has a note for each request of the chain.
The type aliases `typealias A = B;` and `typealias B = A;` form such a cycle.
A use of a declaration that needs no fact about it is no cycle: a struct can hold a field of its own type, because the type of the field is a reference to the struct and not a fact about it.

The code of the checker keeps to four rules, so that another way of ordering the runs can replace this one without a change to an analysis:

- An analysis gets a fact through `requireFact`, and in no other way.
- An analysis stores nothing but its own result, which `requireFact` writes to the tables when the run ends.
- An analysis reads nothing that another run has computed and not yet stored.
- A run reports its diagnostics to its current [universe](#type-terms), and `requireFact` passes the diagnostics that the outermost universe of the run holds on to the sink when the run ends.

The following state of the checker is an exception to the second and the third rule, because it holds something that a run has computed and that is no fact:

- While `Signature` computes the proposition of a `where` clause, the checker holds the conforming type of the clause, from the time when the subject is evaluated until the run ends.
  A lookup that runs while the term of the interface of the clause is evaluated reads it, to tell whether the clause could be about a type.
- While the checker states the proposition of an abstract witness or of an implied witness by a substitution, it holds that witness, so that a search among the witnesses of a type inside the substitution does not ask for the same proposition again.
- While the checker looks for the first witness of a nominal type in the place of a witness that a substitution has built, it holds that witness, so that a substitution inside the search lets the same witness stand and does not start the search again.
- While the checker [reduces a requirement through a conformance](#members-through-a-witness), it holds that reduction, so that it finds a reduction that needs itself, and it holds each reduction that it has reported, so that it reports the reduction once.
- While an [extension application](#conformances-that-extensions-state) is in progress, the checker holds that application, so that a search inside it that asks for its answer does not begin it again, and it holds each extension application that a diagnostic has reported as one that it cannot decide, so that it reports the application once.
- While an extension application is in progress, the checker holds answers of extension applications that have ended, so that a chain of applications does not compute one answer many times.
  With each answer, it holds how many of the applications in progress the answer depends on, and it drops the answer when one of those ends with an extension that applies.
- While an extension application is in progress, the checker holds the number of extension applications that have begun since the outermost one did, so that it can report a number above its limit, and it holds from then on that it has made that report.

An entry for a computation in progress says that a computation further up the chain of requests is in progress, as the state of a fact that is being computed does, and the checker removes the entry when that computation ends.
The checker drops the answers of extension applications when no extension application is in progress.
The record of a report lies in the universe of the report until the run ends, and the checker keeps the records of the outermost universe of a run that has ended for as long as it checks the module.

Two results of the checker do depend on the order of the runs: whether a fact and an extension application [need each other](#conformances-that-extensions-state), and whether a program reaches one of the limits on extension applications, because a fact that the checker has computed earlier begins no extension application again.
Another way of ordering the runs can give a program with such a pair, or one near such a limit, another report, or none.
A way of ordering the runs that sets a run aside and takes it up again would have to keep each entry with the chain of requests that it belongs to.

### The analysis `Signature`

`Signature` checks the type terms of a declaration: the type of a variable or of a property, the types of the parameters and the result type of a function, the element type of a subscript, the type that a type alias names, the type of a generic value parameter.
The fact about an enum case is the type of the `enum` declaration that holds the case.
The fact about a generic value parameter is the type that the parameter states after its name, and [Generic arguments](#generic-arguments) says which types the checker accepts there.
The names in those terms are looked up from the scope around the declaration, so the generic parameters of a declaration are in scope in its signature, and the parameters of a function are not.

A parameter states its passing mode with a keyword before its type, as in `a: inout Float`, and a parameter without one has the mode `in`.
The mode is not part of the type of the parameter: it is part of the function type of the function.

A variable other than a field can leave out its type when it has an initial value.
The type of such a variable is the type of the expression that [the analysis `Initializer`](#the-analyses-initializer-and-body) computes as its initial value, and the checker reports a variable that has neither a type nor an initial value.

The fact about a witness parameter is the proposition that a witness for the parameter proves.
For a constraint that a type parameter states after its name, the proposition is that the type parameter conforms to the interface that the constraint names.
For the constraint of a `where` clause, it is that the type which the subject of the clause names conforms to the interface that the clause names.
For the self witness parameter of an interface, the proposition is that the conforming type conforms to the interface, at the generic parameters of a generic interface, and no term states it.
`Signature` evaluates the terms of a constraint in the scope of the generic parameters, so the constraint can name another generic parameter, as `B : IBox<E>` does.

The subject of a `where` clause that the checker supports is the name of a generic type parameter, or a member access on such a name that names an associated type, as `T.A` and `T.A.B` are.
The type parameter can be one of a declaration around the declaration that states the clause, and inside an interface the name `This` can stand in the place of the name of a type parameter, as in `This.A`.
The checker reports a clause with any other subject as not supported, and the fact is then the error value: a clause about a nominal type, a subject that states generic arguments, and a subject that names its type through a type alias.
[The search for a witness](#generic-arguments) says why the subject has to have that form.

The fact about a conformance requirement is the proposition that its base states.
For a base of an interface, the proposition is that the conforming type of the interface conforms to the interface that the base names.
For a base of an associated type, it is that the associated type, which the interface names through its self witness, conforms to the interface that the base names.
`Signature` evaluates the term of a base of an interface in the scope around the interface, in which the generic parameters of a generic interface are in scope, as `ConformanceTarget` does for the base of a nominal type.
A base of an interface therefore cannot name a member of the interface.
`Signature` evaluates the term of a base of an associated type in the member scope of the interface, so that base can name another associated type of the interface, as `A : J<B>` does.
It reports a constraint or a base that names anything other than an interface, and the fact is then the error value.

An interface cannot be a base of itself, directly or by way of other interfaces.
When the interface that a base names reaches the interface that states the base, through the bases of the interfaces on the way, the checker reports that what the base states depends on itself, and the fact is the error value: for `interface A : B {}` and `interface B : A {}` it reports a base of `A`.
The rule is about the declarations of the interfaces, whatever their generic arguments are, so `interface I<T> : I<W<T>> {}` breaks it as well.
A walk over the bases of an interface therefore ends, because it does not go on from a base whose fact is the error value.

### Type terms

The grammar has one syntax for expressions and for types, so a term of which a type is expected can be a term of any form.
The checker reads such a term as it reads every other term, in the two steps that [Expressions](#expressions) describes: `prepareTerm` prepares the term, and `checkPreparedTerm` checks the prepared term against the classifier that is expected of it.
`checkTerm` does both steps for a term of the syntax tree.

A _classifier_ classifies what a term denotes:

- The classifier of a _proper value_ is its type, which is a proper type.
- The classifier of a type is a kind: the kind of proper types for a type that a variable can have, and the kind of interfaces for an interface.
- The classifier of a module is the type of modules.
- The classifier of a generic declaration that a term names without generic arguments is the `GenericClassifier` of the path to the declaration, a [value](../hir/hir.md#values) that classifies that path alone.

The _expected classifier_ of a term is the classifier that the code around the term requires of what the term denotes.
Where the code states the type of a variable, the expected classifier of the term is the kind of proper types.
Where the code states the initial value of a variable of the type `Int`, the expected classifier of the term is `Int`.

The result of the check is a _checked term_: an expression of the HIR that records the classifier of what it denotes.
A checked term that denotes a type is a `ValueExpr` that holds the type, as a checked literal is a `ValueExpr` that holds its constant.
A tuple is the tuple type of its elements where the kind of proper types is expected, and each of its elements is then checked against that kind.
No tuple is an interface, so the checker reports a tuple as a whole where the kind of interfaces is expected, and checks none of its elements.
The checked term of a term that names a generic declaration without generic arguments is a `ValueExpr` as well, which holds the path to the declaration.
No position expects the classifier of a generic declaration, so the checker reports such a term wherever a classifier is expected.
Such a term is of use only before generic arguments, or as the container of a member.
An _error term_ is a checked term whose classifier is the error value, and stands for a term with a mistake that a diagnostic has reported.

A term whose classifier does not depend on what is expected of it checks against a classifier by the _subsumption rule_, which `coerceCheckedTerm` implements.
An _implicit conversion_ is a way in which the language lets a value of one classifier stand where a value of another is expected.
The function finds the implicit conversion from the classifier of the term to the expected classifier, and applies that conversion to the value of the term.
A term that denotes a place is read first, because a conversion works on a value.
The front end has two implicit conversions so far:

- The identity, from a classifier to itself
- The conversion from a [parameter group](#expressions) to its element, after which the element converts to the expected classifier

A term whose classifier does not depend on what is expected of it therefore checks against its own classifier, and a parameter group checks against each classifier that its element checks against as well.

Some code has to know whether a term checks against a classifier before it can say what the code around the term means: which candidate of a call takes an argument, which declaration takes a generic argument, whether a tuple before brackets is a tuple type, and whether an index is an `Int`.
The checker asks by checking the term in a _universe_ of its own.
This sense of the word is the checker's own: it has nothing to do with the [universes of values](../hir/hir.md#values) of the HIR, which are the collections of the values of one level.
A universe holds what a stretch of checking produces beside its result: the diagnostics that the checking reports, and a record of each of those diagnostics that the checker reports once for many requests, such as the key of a fact whose cycle it has reported.
The user therefore sees what checking in a universe reports only when the universe is committed, and a report that is discarded with its universe leaves no record that would keep a later request from reporting.
The code that entered the universe then decides what becomes of it: to _commit_ a universe is to pass what it holds to the universe around it, as if the checking had run there, and to _discard_ a universe is to drop what it holds.
The code can also leave a universe and keep what it holds, in order to commit or to discard it later: [a call](#calls) keeps what the check of each of its candidates has reported until it knows which candidate the code means.
A check whose universe holds no error has succeeded.
A warning is no failure: its universe holds it like any other diagnostic, and the user sees it when the universe is committed.
`tryCheckPreparedTerm` checks a prepared term in a universe, and commits the universe and gives the checked term only when the check has succeeded.
The rules of a check are therefore stated once, in the functions that check, and the question has no rules of its own.
An analysis that a check asks for in a universe is [a run of its own](#how-the-analyses-run), whose diagnostics are about another declaration, so they are no part of the universe.

A _rate_ says when a value is known.
The checker tells two rates apart, in the order of time: a value of the rate `Compile` is known when the compiler checks the module that states the term, and a value of the rate `Link` is known when the modules of the program are linked.
A value that is known at a rate is known at each later rate as well.
The program computes every other value while it runs, and no position requires a value by a rate of that time.

`getValueOfTerm` gives the value that a checked term denotes, when that value is known at a given rate or earlier.
It is the only way from a term to a value: the value of a checked term that denotes a type is that type, and the value of any other expression is what `evaluateExpr` computes, as [Generic arguments](#generic-arguments) describes.
The function returns the error value in four cases, and reports the first three:

- The value of the term is known only later than the rate.
- The term divides by a constant that is zero.
- The term is one that the checker does not evaluate yet.
- The term is an `ErrorExpr` or holds one, which a diagnostic has already reported.

A position that expects a type or an interface uses a function that combines the check and the value:

- `checkAndGetValueOfProperTypeTerm` checks a term against the kind of proper types, as for the type of a variable, and gives the type.
- `checkAndGetValueOfInterfaceTerm` checks a term against the kind of interfaces, as for a constraint and for a base of a struct, of an extension, of an interface or of an associated type, and gives the interface.
- `checkAndGetValueOfFunctionTypeTerm` checks the parts of a function type term, and gives the function type.

Three positions need the value of a term and call the functions of the two steps themselves:

- A `case` label of a `switch` statement is checked against the type of the subject, and [Statements](#statements) describes what the checker does with its value.
- A generic argument is judged without a report, as [Generic arguments](#generic-arguments) describes.
- A base of an enum can name an interface or the tag type of the enum, so no one classifier is expected of it.
  `checkTermOfAnyClassifier` checks the term, and [the check of the base](#the-analysis-conformancetarget) tests the value that `getValueOfTerm` gives for it.

The checker reports a term that does not check against its expected classifier, and says what the term denotes:

| Expected classifier                    | Term                                                  | Report                                                                 |
| -------------------------------------- | ----------------------------------------------------- | ---------------------------------------------------------------------- |
| The kind of proper types               | Anything but a proper type                            | "expected a type", as in "expected a type, got an expression"          |
| The kind of interfaces                 | Anything but an interface                             | "expected an interface", as in "expected an interface, got struct 'S'" |
| A type, which classifies proper values | A type, an interface, a module, a generic declaration | "expected a value", as in "expected a value, got struct 'S'"           |
| A type, which classifies proper values | A name of functions that is no callee of a call       | Not supported                                                          |
| A type, which classifies proper values | A value of another type                               | The expected type and the type of the value                            |

A classifier with an error, which a diagnostic has reported, does not say what converts to it or from it.
A term that is checked against such a classifier, or whose own classifier has an error, gets no report about the two classifiers, and its checked term is an error term.
The one exception is a term that is checked against its own classifier, which stands there whatever the classifier is.
The checker still reports a mistake inside the term itself.

A term can name a member of a generic type parameter or a requirement of an interface, which [Members through a witness](#members-through-a-witness) describes.

The following forms of term denote a type, an interface, a module or a generic declaration:

| Term                                                                            | What the term denotes                                                  |
| ------------------------------------------------------------------------------- | ---------------------------------------------------------------------- |
| A name of a type, of an interface, of a module or of a generic declaration      | The reference to the declaration that the lookup of the name finds     |
| The name `This`, inside a struct, an enum, an interface or an extension         | The type that the name denotes there, as the paragraphs below describe |
| A member of a module or of a type that is one of those four                     | The reference to the member with that name                             |
| A name or a member with [generic arguments](#generic-arguments)                 | The reference to what the generic declaration is at those arguments    |
| A tuple of types, where a type is expected, and as the base of a subscript term | A tuple type                                                           |
| A function type                                                                 | A function type                                                        |
| A subscript term whose base is a type                                           | An array type, as the paragraphs below describe                        |
| One of these terms between parentheses                                          | What the term between the parentheses denotes                          |

The checker builds one [value](../hir/hir.md#values) for one declaration, however a term reaches it.
A declaration directly in the scope of a module, a parameter of any kind, and a local variable have a direct reference.
Any other declaration is a member of a declaration, and its reference goes through the reference to that declaration.
A reference to a type alias is the type that the alias names, and a reference to a generic type alias with its generic arguments is that type at the arguments.

The name `This` denotes the type that the innermost struct, enum, interface or extension around the term declares or extends, as the code of that declaration sees it.
Inside a struct or an enum, that type is the [self reference](#generic-arguments) of the declaration: the type of its instances, at the generic parameters of a generic declaration.
Inside an interface, it is the conforming type of the interface.
Inside an extension, it is the extended type of the extension, which is the fact of [`ExtendedType`](#the-analysis-extendedtype) about the extension.
No declaration declares that meaning, so [the lookup](#lookup) does not find it, and `findTypeThatNameThisDenotes` gives the name its meaning in a type term and in an expression.
A declaration with the name `This` that stands inside that struct, enum, interface or extension takes the place of the meaning, and the lookup finds it: a member of the type, a generic parameter of a member, or a variable of a body.
Outside a struct, an enum, an interface and an extension, the name has no meaning of its own.
The terms that a declaration states before its body are outside it in this sense: its generic parameters clause, its bases clause, its `where` clauses, and the term of the extended type of an extension.
In the bases clause of `struct S : I<This> {}`, the name is therefore undefined, and in that of a struct inside another struct it denotes the outer struct.

The type `T[N]` is the type of the arrays of `N` elements of the type `T`.
It is the struct `Array` of the core module at the generic arguments `T` and `N`, so `Int[3]` and `Array<Int, 3>` are one type.
`getArrayTypeOfSubscriptTerm` builds the type from a subscript term whose base denotes a type.
The base and the element count are the generic arguments of `Array`, and the checker checks them by the rule for the [generic arguments](#generic-arguments) of every generic declaration: the base against the kind of proper types, and the element count against the type `Int`, with a value that is known at link time.
The brackets of a subscript term follow its base, so the element type of `Float[2][3]` is `Float[2]`: the type is an array of three elements, each of which is an array of two `Float` values.
The checker reports an array type with more than one element count with the diagnostic of the language for a multi-dimensional array.
`Int[0]` is a type, whose arrays have no elements.
The language requires that an element count is not negative, and the checker does not enforce that yet: `Int[-1]` is the type `Array<Int, -1>`.
`Array` is a generic struct of the core module like any other, so the checker gives its generic arguments no rule of their own, and the core module has no type of the integers that are not negative, with which the declaration of `Array` could state the requirement.
Nothing after the checker enforces the requirement either.
The pass `checkForOutOfBoundAccess` over the IR reports an index into an array of such a type only when the index is a constant, and the compiler runs that pass only when its options ask for non-essential validation.
A subscript term whose base has an error does not say whether it is an array type or [an element of an array](#expressions), so the checker judges nothing about the terms between its brackets, and reports only a mistake that it finds in one of those terms by itself, such as an undefined name.
A tuple before the brackets is a tuple type when each of its elements denotes a proper type, which the checker finds out by checking the tuple against the kind of proper types in a [universe](#type-terms) that it commits only when the check has succeeded, and a tuple of values otherwise.
The checker decides that from the tuple alone, before it knows what the position of the subscript term expects, so it reports `(Int, 3)[2]` as a tuple of values with an element that is a type, even where a type is expected.

A term names a _proper type_, which a variable can have, when its value is a struct, an enum, an associated type, a generic type parameter, the conforming type of an interface, a tuple type or a function type.
The checker reports any other term with what the term denotes, as in "expected a type, got function 'f'".

The checker reports each form that it does not handle yet as not supported: the forms of term that need a declaration that the core module does not have yet, such as a pointer type, and the array type `T[]`, which states no element count, anywhere but as [the callee of a call](#calls).

Each mistake in the source text gives one diagnostic: a term with an error has the error value as its value, and the checker reports nothing about a term whose part is the error value.

### Generic arguments

A term can state generic arguments after a name or after the name of a member, as in `Box<Int>`, `id<Int>(1)` and `p.swap<Float>(1.5)`.
Such a term names a generic declaration _at_ those arguments, and its value is the [`SpecializedValue`](../hir/hir.md#values) of the reference to the generic declaration and of the arguments.
A reference to a generic declaration without arguments is no type: the checker reports `Box` alone, where a type is needed, as no type.
A term leaves a generic function _partially specialized_ when it states a generic argument for fewer declared parameters than the function has: for none of them, as a name alone does, or for the first of them, as `convert<Int>` does for `func convert<To, From>(value: From) -> To`.
The stated arguments stand for the first declared parameters of the function, in their order.
[A call](#calls) whose callee term leaves a function partially specialized calls the function at the generic arguments that the term states, and at those that the checker [infers](#inference-of-generic-arguments) for the other declared parameters from the arguments of the call and from the type that is expected of it.
The checker leaves only a function partially specialized: where it takes generic arguments for any other generic declaration, the term must state all of them, and a call of a generic nominal type without its generic arguments is not supported yet.

The checker _takes_ generic arguments for a generic declaration when all of the following hold:

- The arguments are as many as the declared parameters, or fewer for a function, which they leave partially specialized.
- The declaration has no pack parameter.
- Each `where` clause of the declaration states a conformance proposition.

A declared parameter _accepts_ a generic argument that checks against the classifier of the parameter, which a later paragraph of this section defines.
The checker reports the arguments that it does not take, an argument that its declared parameter does not accept, and the generic arguments of a term that names no generic declaration.
When several rows of the following table apply to one term, the checker gives the report of the first of them:

| Term                                                                                                                                                                                                           | Report                                                                                                      |
| -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| Generic arguments after a term that names no generic declaration                                                                                                                                               | That generic arguments need a generic declaration, with what the term names instead                         |
| Arguments in a number that the declaration does not allow: more arguments than declared parameters, or, for a declaration that is no function, fewer when a parameter without an argument has no default value | The number of the declared parameters and the number of the arguments                                       |
| Arguments for a declaration with a pack parameter                                                                                                                                                              | Not supported                                                                                               |
| Arguments for a declaration that states a `where` clause whose proposition is no conformance                                                                                                                   | Not supported                                                                                               |
| Fewer arguments than declared parameters for a declaration that is no function, when each parameter without an argument has a default value                                                                    | Not supported                                                                                               |
| An argument that is no proper type, for a type parameter                                                                                                                                                       | That a type is expected, with what the argument is instead                                                  |
| An argument that is no expression, for a value parameter                                                                                                                                                       | That a value is expected, with what the argument is instead                                                 |
| An argument that is an expression of another type than its value parameter has                                                                                                                                 | The type of the parameter and the type of the argument                                                      |
| An argument for a value parameter whose value is known only later than at link time                                                                                                                            | That the value of the term must be known at link time                                                       |
| An argument for a value parameter that divides by a constant that is zero                                                                                                                                      | That the argument divides by zero                                                                           |
| An argument for a value parameter that is known at link time and that the checker does not evaluate yet                                                                                                        | Not supported                                                                                               |
| A type argument for which a constraint that a type parameter states after its name does not hold                                                                                                               | The type argument, its generic parameter, and the interface of the constraint                               |
| Generic arguments for which the constraint of a `where` clause does not hold                                                                                                                                   | The type that does not conform, the interface of the constraint, and the declaration that states the clause |

A pack parameter can have any number of arguments, so a declaration that has one allows every number of arguments that leaves an argument for each of its other parameters without a default value.

Every declared parameter that is no pack parameter has a _classifier_, which says what a generic argument for the parameter has to be: the kind of proper types for a type parameter, and the type that the parameter states for a value parameter.
The check of a generic argument tells the two apart by the classifier alone, and `getClassifierOfDeclaredParam` gives the classifier of either.
The term of an argument does not say what the argument is for, because a name can denote a type or a value.
`prepareGenericArguments` therefore prepares each argument as it prepares any other term, and `judgeGenericArgument` judges the prepared term against the classifier of the declared parameter that takes it.
A judgment does not report that a declared parameter does not accept its argument, or that the argument has no value, because another declaration with the same name can accept an argument that one declaration does not.
It therefore takes two steps:

1. `tryCheckGenericArgument` checks the term against the classifier in a [universe](#type-terms), as the checker checks every other term.
   An argument whose check reports a diagnostic does not check against the classifier.
   The argument keeps the result of the check for each classifier, with what a check that it does not pass has reported, so the declarations that state one classifier share one check.
2. `evaluateExpr` gives the value of the checked term at the rate `Link`, and says what keeps the term from having one, without a report.

`reportGenericArgumentWithoutValue` reports an argument that does not check by committing what its check has reported.

What an argument must be in order to check depends on the classifier of its parameter:

- Against a kind, the argument must denote a type of that kind, and a tuple is the tuple type of its elements.
  A type is known at every rate.
- Against a type, the argument must be an expression of that type, as an argument of a call is for a parameter of the type, and its value must be _known at link time_.
  Every generic parameter takes its argument at the rate `Link`, so no part of the argument may read something that the program computes later: a variable of a function, a field, a global variable, or `this`.
  A constant such as `1`, an enum case, a generic value parameter, and a variable that a `let` with the rate `Compile` or `Link` declares outside a function body are known at link time.
  The checker takes the result of a call to be known at link time when the arguments of the call and its instance are: a function states no rate yet, so nothing says whether its body reads something that the program computes later.
  The default value of a parameter is the argument of a call that leaves that argument out.
  A variable that a statement of a function body declares is not, whatever its initial value is: the checker infers no rate, and it does not read the modifiers of a statement yet, so a `@Compile let` in a function body is as any other `let` there.

The value of an argument that checks against a type is a _compile-time value_: a constant, a reference to an enum case, a reference to a generic value parameter, or a _stuck call_, which [the description of the HIR](../hir/hir.md#values) defines.
`evaluateExpr` gives the compile-time value of the checked expression of such an argument:

- A literal is its constant, and a reference to an enum case or to a generic value parameter is that reference.
- A reference to a constant that a `@Compile let` declares is the value of the initial value of the constant, at the generic arguments that the reference states for the declarations around the constant.
- A call has a value when its callee is a function of the core module that states a _known operation_ with the attribute `[KnownSemantics(...)]`, at the type `Int`: an arithmetic operator whose operands are values of that type.
  Its value is what `ValueTable::getCallValue` gives for the values of its arguments: the constant that the operation computes from constants, and a stuck call when an argument is not known yet, as `N + 1` is inside a declaration with the value parameter `N`.

A call that divides by a constant that is zero has no value, whatever it divides, and the checker reports it where the expression of a generic argument states such a call.
A stuck call whose divisor becomes zero only by a substitution, as `10 / N` does at the generic argument 0, stays a stuck call, and the passes over the IR report the division.
The checker reports every other argument that is known at link time as not supported:

- A call of any other function
- A reference to a constant that a `@Link let` declares
- A reference to a constant that a `@Compile let` declares without an initial value
- An expression of any other form, such as a conditional expression

The checker knows no law of arithmetic, so the stuck calls `N + 1` and `1 + N` are two values, and `Fixed<N + 1>` and `Fixed<1 + N>` are two types.
The evaluation follows a constant to its initial value each time that a generic argument names the constant, and evaluates that initial value once for one argument, however many expressions name the constant.
Constants that are defined through each other are a cycle of facts, which the checker reports where a term closes the cycle.
That term is an error term, so the initial value of a constant on the cycle has an error, and the evaluation ends there.
An expression with an error, which a diagnostic has reported, rules nothing out: it counts as known at link time, and an expression that holds one and that the checker does not evaluate gets no report of its own.

For a term that names several generic functions, the checker checks one argument against the type of a value parameter of each, and `PreparedGenericArgument` keeps the result of the check of the argument against each such type, so that the functions that state one type share one check.
Parentheses around an argument change nothing.

The table above gives the report about each argument that does not check against its classifier.
The checker reports nothing about an argument that has an error, nor about an argument for a declared parameter whose classifier is the error value, because a diagnostic has reported that error.
The term is an error term in each of those cases.
`judgeGenericArguments` judges the arguments of a term against the declared parameters of one declaration, so the value of an argument belongs to the declaration whose parameter takes it.
For an overloaded name, a function with a declared parameter that does not accept its argument is no candidate of the term, and the report is about the first such function when none is left.
A function for which the checker does not support an argument, or for which an error keeps it from judging one, makes the term an error term whatever the other functions are, because the language could choose that function.

The type of a generic value parameter is the fact of `Signature` about it: the type that it states after its name.
The language allows an integer type or an enum type there.
Of the integer types of the core module, the checker allows `Int` there, and reports each other one as not supported yet.
The checker reports a value parameter of any other type that is no enum type with the diagnostic of the language for a type that a value parameter cannot have.
It reports the type of an enum that is generic, or that a generic declaration holds, as not supported: such a type states generic arguments, which can name a generic parameter that the declaration declares before the value parameter, and the check of a generic argument does not yet compute the classifier at the arguments before it.
The fact is the error value in both cases.
A reference to a value parameter in an expression is a `ValueExpr` of that type.
The checker judges the arguments only for a declaration for which it takes generic arguments, so that the report about any other declaration is the only one.

A function that the arguments leave partially specialized is a candidate of the term with the values of its stated arguments beside it, and the code that resolves a call tests its constraints once the call has inferred its other generic arguments.

A declaration that states a constraint needs a witness for the constraint at each choice of generic arguments.
The source text does not write that witness: `specializeGenericAtArguments` finds it, and the `SpecializedValue` holds it as the generic argument of the witness parameter.
The proposition that needs a witness is the proposition of the witness parameter at the generic arguments of the declared parameters, and at the witnesses of the other constraints that it mentions.
For `struct V<A : I>` and `func f<T : I, U : J<V<T>>>()`, the type `V<T>` in the second constraint holds the witness of the first.
`specializeGenericAtArguments` therefore finds the witness of a constraint once it has found each witness that the constraint mentions, in whatever order the declaration states the constraints.
A reference to a generic declaration at its own declared parameters is the exception: it is the self reference of the declaration, which a later paragraph of this section defines, and in which each witness parameter is its own argument.
A search could give another witness there, because two constraints of one declaration can state one proposition, and the first witness of that proposition is then the witness parameter of the earlier of the two.
`findWitness` finds a witness of a proposition as follows:

- For a nominal type as the conforming type, the witness is the reference to the first stated conformance of the nominal type that states the proposition at the generic arguments of the type, in [the order of the stated conformances](#conformances-that-extensions-state): those of the nominal type declaration, and then those of the extensions that apply to the type.
  When the nominal type has no such stated conformance, the witness is an implied witness that proves the proposition: the reference to the conformance requirement of a base of an interface through a witness that the nominal type conforms to that interface.
- For a generic type parameter as the conforming type, the witness is the reference to the witness parameter of the constraint that the type parameter states after its name, when that constraint states the proposition.
- For an associated type through an abstract witness as the conforming type, the witness is the reference, through that same witness, to the conformance requirement of the associated type whose proposition, at that witness, is the one that the search looks for.
- For either of those two kinds of type, the witness can also be the reference to the witness parameter of a `where` clause that states the proposition, among the `where` clauses of the declarations around the term.
  The comparison of two candidates of a call adds the `where` clauses of one more declaration: where it asks whether a candidate would be applicable to the parameter types of the other, the clauses of that other candidate count as well.
- For either of those two kinds of type, the witness can also be the reference to the conformance requirement of a base of an interface, through a witness that the type conforms to that interface.
  A type that conforms to an interface conforms to each base of the interface, and to the bases of those in turn: for `interface J : I` and `T : J`, the witness of `T : I` is the conformance requirement of the base `I` through the witness parameter of `T`.
- When the conforming type of the proposition is the conforming type of an interface, which the code of the interface names `This`, the witness is the self witness of the interface when the proposition is that of the self witness parameter.
  It can also be the reference to the conformance requirement of a base of an interface, as for a generic type parameter.
- The search gives no other type a witness.

A proposition about a generic type parameter, about an associated type or about the conforming type of an interface can have several of these witnesses: a `where` clause can state what a constraint or a base states already, and two bases of an interface can state one base.
A reference to a requirement holds the witness that it goes through, so an associated type through each of two witnesses would be two types.
The checker therefore gives each proposition one witness, its _first witness_, which is the first witness of the conforming type that proves it, in the following order:

1. The witnesses that the declaration of the type gives it: the constraint that a type parameter states after its name, the conformance requirements of an associated type, or the self witness of an interface
2. The witnesses of the bases of the interfaces of those witnesses, and of the bases of those in turn
3. For each generic declaration around the term, from the outermost inward, the witness parameters of its `where` clauses about the type, and then the witnesses of the bases of their interfaces
4. The same for the other candidate, in the comparison of two candidates of a call

A proposition about a nominal type can have several witnesses too: a stated conformance of the nominal type, and an implied witness through each conformance of the nominal type to an interface `J` that reaches the interface of the proposition through bases.
Its first witness is the first stated conformance of the nominal type that proves it, in [the order of the stated conformances](#conformances-that-extensions-state): those of the nominal type declaration, in the order of its bases clause, and then those of the extensions that apply to the type.
When no stated conformance proves it, it is the first implied witness that proves it, in the order of a breadth-first walk over bases, which `appendStatedAndImpliedWitnessesOfNominalType` carries out.
The walk starts from the stated conformances of the nominal type, in that order, and adds, for each witness that it visits, the implied witness of each base of the interface of that witness, in the order of those bases.

Two bases of a generic nominal type can state two propositions inside the nominal type and one proposition at some generic arguments.
For `interface J<T> : I<T>`, `interface K : I<Int>` and `struct S<T> : J<T>, K`, the implied witnesses through the two bases prove `S<T> : I<T>` and `S<T> : I<Int>`, and both prove `S<Int> : I<Int>` at the type `S<Int>`.
The first witness of a proposition about a nominal type at generic arguments is the first witness, in the order above, whose proposition at those generic arguments is that proposition.
The requirement reducer therefore searches again when a path to a conformance states other generic arguments than the generic parameters that the stating declaration can name: `findFirstWitnessOfNominalTypeInPlaceOf` gives the first witness in the place of what the nominal type provides for a conformance requirement.
The checker does not search again for a path to a stated conformance of a nominal type, when a substitution gives that path new generic arguments.
For `struct S<T> : I<T>, I<Int>`, a type that holds the witness of `S<T> : I<Int>` keeps the second conformance at `S<Int>`, where a search finds the first, so the checker reports the two types as different.

The search finds the first witness and no other.
Code inside a declaration sees the witnesses of the code around it, in the same order, before those of its own `where` clauses, so a proposition has the same first witness wherever code can name that witness.
A substitution can build a reference to a conformance requirement through any witness, and the [requirement reducer](../hir/hir.md#values) of the checker then gives the first witness of the proposition of that reference in its place.

The search looks only at the `where` clauses whose subject has the _depth_ of the conforming type.
The depth of a generic type parameter is 0, and the depth of an associated type is one more than the depth of the type that it is an associated type of.
The conforming type of an interface stands where a type parameter does, so an associated type of it has the depth 1.
A subject that the checker supports names a type of the depth `n` as a name with `n` member accesses, so the term of a subject tells the depth of its type before the checker evaluates it.
The subject of a clause can need another clause: the subject of `where C.Element : I` needs `where C : Container`, which gives `C` its member `Element`, in whichever order the two stand.
The evaluation of a subject therefore asks which clauses are about a type of a smaller depth, and that question must not compute the proposition of a clause about a type of a greater depth, which in turn needs the subject that is being evaluated.

Among the clauses of the depth of the type, the search first asks the declarations alone whether a clause can matter, before it asks for the proposition of the clause.
The name at the start of the term of an interface says which interface is declared there, and the bases of that declaration say which interfaces it reaches, all without the evaluation of a generic argument.
The search for a witness leaves out a clause whose interface does not reach the declaration of the interface of the proposition, and the lookup of a member leaves out a clause whose interface, with the interfaces that it reaches, requires no member of the name.
With `where T.A : J where T : K<T.A.B> where T : C`, the subject `T.A` therefore needs only the clause `T : C`, which gives `T` its member `A`, and not the clause `T : K<T.A.B>`, which needs the first clause in turn.

The search passes over a witness whose proposition the checker is computing, because the term of that base or constraint is what needs the witness.
The witness parameter of a `where` clause whose proposition the checker is computing is such a witness of a type when the subject of the clause names the type, and also while that subject is still being evaluated, when its term has the depth of the type.
For `struct S : J<V<S>>, I {}`, the first base needs a witness of `S : I`, and the second base gives it, and the same holds for the bases of `associatedtype A : J<V<A>>, I`.
Only when no other witness states the proposition does the search ask for the proposition of a witness that it passed over, and the checker then reports that the fact depends on itself, as it does for `struct S : J<V<S>> {}`.

For a nominal type, the walk over bases cannot visit the implied witnesses through a conformance whose proposition the checker is computing.
An implied witness that the search finds is therefore the first witness only when the witness that implies it stands, in the order of the walk, before every such conformance.
Otherwise an implied witness through the conformance that the search passed over could come first once its proposition is known, so the search asks for that proposition, and the checker reports that the fact depends on itself.
For `interface K : I`, `interface J<T> : I` and `struct S : J<V<S>>, K {}`, the first base needs a witness of `S : I`, which only the two bases imply, and the checker reports the first base.
It accepts `struct S : K, J<V<S>> {}`, in which the conformance to `K` stands first, and `struct S : J<V<S>>, I {}`, because a stated conformance of the nominal type comes before every implied witness.

Two propositions are the same when they are the same value, so a nominal type conforms to an interface at the generic arguments that a base states for it, and at no others.
A base or a constraint with a diagnostic of its own keeps the checker from telling whether a type conforms, so a term whose witness could come from one is an error term without a report of its own.
A `where` clause that the checker reads and that has a diagnostic of its own could be about any generic type parameter or associated type of the depth of its subject.
A `where` clause whose subject the checker does not read could be about any type that its code can name, so while such a clause stands around a term, a search that finds no witness, and a lookup that finds no member, reports nothing more about such a type.

The checker does not read every statement that a type conforms to an interface.
When the search finds no witness and a statement that the checker does not read could state the proposition, the checker reports the term as not supported, and does not say that the constraint does not hold.
It does so when a declaration around the term states a `where` clause that the checker does not read, and the conforming type is one that the clause can name.
A generic type parameter of another declaration, such as that of a candidate of a call, is none, and neither is an associated type of such a type parameter.

Generic arguments after a name that finds several functions choose among them before a call does: the generic functions that allow the number of the arguments, and whose declared parameters accept them, stay candidates of the call, each at the arguments.
When the checker does not take the arguments for one of the functions that allow their number, it reports the term as not supported, even when it takes them for another: the language can choose the function that the checker cannot judge.
A function whose constraint does not hold for the arguments is no candidate, and the checker reports the constraint of the first such function when no candidate is left.

Code inside a generic declaration reaches the members of the declaration without stating arguments.
The _self reference_ of a declaration is the reference to what the declaration declares, with each generic parameter of the declaration as its own generic argument: `Box<T>` for `struct Box<T>`, and the reference to the declaration itself for a declaration that is not generic.
The reference to a member that a name finds from inside the declaration goes through the self reference: the name `v` in a function of `struct Box<T> { var v: T; }` is `Box<T>.v`.
The self reference is also the type of the instances of a generic nominal type for the code of its declaration, so it is the type of `this` there, and the result type of a constructor.
The name of a generic declaration needs its arguments inside the declaration as it does outside: a function of `struct Box<T>` that returns its instance states the result type `Box<T>` or `This`, and the checker reports the result type `Box`.

[A fact](../hir/hir.md#analyses) about a declaration is stated in terms of the generic parameters around the declaration.
The type of what a reference names is the `Signature` fact about its declaration, with each generic parameter replaced by the argument that the reference gives it: the field `v` above has the type `T`, and the term `b.v` has the type `Int` for a `b` of the type `Box<Int>`.
Two references with different arguments are different values, so `Box<Int>` and `Box<Float>` are different types.

### Members through a witness

A generic type parameter, an associated type and the conforming type of an interface have no member scope.
The members of each are requirements of interfaces, which a term reaches through a witness.
This section describes the members of a type parameter, the members of an associated type and of the conforming type of an interface, the members that the bases of an interface give each of them, what such a member is when a reference gives the witness a conformance, and a name inside an interface that finds a requirement.

The members of a generic type parameter are the requirements of the interface that a constraint about it names, and a term reaches them through the witness parameter of the constraint.
For a value `a` of the type parameter `T : I`, `prepareTerm` gives the term `a.m` the functions with the name `m` that `I` requires and that are called on an instance, as the [candidates](#calls) of a call, and it gives the term `T.m` those that are called on none.
The reference to such a candidate is a `DynamicMemberRef` to the requirement through the witness parameter, and its type is the function type of the requirement with `T` in the place of the conforming type and the generic arguments of the constraint in the place of the generic parameters of the interface.
An associated type `A` of `I` is a member of `T` as well: in a type term and in an expression, the term `T.A` names the type that is the `DynamicMemberRef` to `A` through the witness parameter.
Where the type of a requirement names an associated type, the type of the reference names the associated type of `T`: for `interface I { associatedtype A; func m() -> A; }`, the term `a.m` has the type `(T) -> T.A`.
The associated types of two type parameters are two types.
The checker reports, as not supported, a term that names in this way a requirement that it does not [judge](#the-analysis-satisfaction).
A function that a type term names through a type parameter is a value that is no type, so the checker reports that the term names no type.

An associated type through a witness has members in the same way: the requirements of the interface of each base that its declaration states, which a term reaches through the conformance requirement of that base.
For `interface I { associatedtype A : J; func m() -> A; }` and a value `a` of `T : I`, the term `a.m().n` names the requirement `n` of `J` through the witness that `T.A` conforms to `J`, which is the `DynamicMemberRef` to the conformance requirement through the witness parameter of `T`.
The same holds along a chain of bases, as in `T.A.B`, and inside the interface, where `A.B` reaches `B` through the conformance requirement of `A` through the self witness.
An associated type without a base, and without a `where` clause about it, has no members.
The conforming type of an interface has the requirements of the interface as members, through the self witness of the interface.
Inside `interface I { associatedtype A; }`, the term `This.A` names what the name `A` alone names: the `DynamicMemberRef` to `A` through the self witness.

A type parameter, an associated type and the conforming type of an interface also have the requirements of each base of the interfaces of their witnesses, and of the bases of those in turn.
A term reaches such a requirement through the conformance requirement of the base through the witness: for `interface J : I` and a value `a` of `T : J`, the term `a.m` names the requirement `m` of `I` through the `DynamicMemberRef` to the conformance requirement of the base `I` through the witness parameter of `T`.
Two witnesses of a type can lead to one base, as those of `T : J` and `T : K` do when `I` is a base of `J` and of `K`.
The two witnesses of `T : I` prove one proposition, so `appendAbstractWitnessesOfType` keeps its [first witness](#generic-arguments) alone, and the name of a requirement of `I` finds that requirement once.

`findMembersThroughWitnesses` finds the members with a name that a type has through its witnesses.
When the interfaces of two witnesses of one type each require a member of the name, as those of two bases of an associated type can, the members of both are what the name finds.
The checker does not gather members through more than one witness yet, and reports such a term as not supported.
The lookup passes over a witness whose proposition the checker is computing, as the search for a witness does: for `associatedtype A : J<A.B>, K`, the base `K` gives `A` the member `B` that the first base names.

When a reference gives a witness parameter a conformance of a nominal type, an associated type through that witness parameter is the type with which the nominal type satisfies it, which the fact of `Satisfaction` states.
For `struct S : I` with `typealias A = Int;`, a call `g(s)` of `func g<T : I>(a: T) -> T.A` therefore has the type `Int`.
A requirement that a term reaches through a conformance requirement through that witness parameter is what the type that satisfies the associated type provides: the substitution asks first for the witness that satisfies the conformance requirement, and then for the requirement through that witness.
`Checker::substituteArgumentsOfPath` and `Checker::substituteArgumentsOfWitness` make such a substitution: each calls the function of the same name of the table of values, with a [requirement reducer](../hir/hir.md#values) that reads those facts.
The inference calls the functions of the table itself, with a reducer of the same kind.

What a nominal type provides for a requirement can itself name a requirement through a conformance, so one _reduction_ of a requirement through a conformance can need another.
Nothing in the language keeps a reduction from needing itself.
With `interface I { associatedtype A : I; }`, `struct P<T : I> : I { typealias A = T.A.A; }` and `struct S : I { typealias A = P<S>; }`, the type `P<S>.A` is `S.A.A`, which is `P<S>.A` again.
The checker reports such a reduction as a fact that depends on itself, and the term that needs it is an error term.
A chain of reductions can also go on without one of them coming up again, so the checker follows a chain of at most 64 reductions, each of which needs the next, and reports a longer chain.
It reports a reduction once, however many terms need it.

A type parameter has these members through the constraint that it states after its name, and a type parameter and an associated type each have them through the `where` clauses about them that [the search for a witness](#generic-arguments) looks at.
A `where` clause of a declaration without a generic parameters clause has no witness parameter, and the checker reports a member that a type has through such a clause as no member of the type.

What a term that names a requirement denotes depends on the conforming type, so such a term needs a witness.
Inside the interface, the witness is the self witness of the interface.
A name that finds one associated type that the checker judges names the `DynamicMemberRef` to that requirement through the self witness, as the name of an associated type does in the type of a function of the interface.
The lookup of a name finds the requirements that the interface declares, and the interface has the requirements of its bases as well.
A requirement of a base is nearer to a term inside the interface than a declaration around the interface, so the checker looks for a name that no declaration up to the body of the interface has among the members that the conforming type has through its witnesses, before the lookup goes on to the scopes around the interface.
Inside `interface J : I`, the name `A` therefore names the associated type `A` of `I` through the conformance requirement of the base through the self witness, as the term `This.A` does, even when a declaration around `J` has the name `A`.
The checker reports, as not supported, each other term that names a requirement without a witness:

- A member of an interface that the term reaches through the interface, as in `I.make()`
- A name that finds, from inside the interface, a function that the interface or one of its bases requires
- A name that finds, from inside the interface, several requirements or a requirement that the checker does not judge

### The analyses `Initializer` and `Body`

`Initializer` checks the initial value of a variable, or the default value of a parameter, as an [expression](#expressions).
The expression must have the type that the variable states, and a variable that states no type takes the type of the expression.
The names of the expression are looked up from the scope of the variable, and for a parameter from the scope around its function.

`Body` checks the block of a function, of an entry point or of a constructor, as a [statement](#statements).
The names of the block are looked up from the parameters of the declaration outward.
What `this` denotes in a body depends on the declaration:

| Declaration                                                          | Instance                                                              |
| -------------------------------------------------------------------- | --------------------------------------------------------------------- |
| A constructor                                                        | The instance that the constructor fills in, which allows every access |
| A function of a nominal type or of an extension that is not `static` | The instance that the function is called on                           |
| A function or an entry point of a module, or a `static` function     | None                                                                  |

The body of a function that is called on an instance can read the instance.
The body of a function that states the attribute `[mutating]` can also write the instance and modify it, and a call of such a function changes the instance on which the function is called.
A field that the keyword `let` declares allows reading alone in either body.

A body with an instance can name a field of the type of the instance by its name alone.
The body of a constructor returns nothing, because the instance is its result.
The type of the instance of a function is the type of the first parameter of its function type, which `Signature` computes.
That parameter has the mode `inout` for a function that states `[mutating]`, and the mode `in` for any other function.
A function that is not `static` and that is a member of an extension works on an instance of the extended type of the extension, and a constructor of an extension creates one.
When the fact of `ExtendedType` about the extension is the error value, that type is the error value in the function type, and the fact of `Body` about the function or the constructor has no body node.
`Signature` reports a constructor of an interface as not supported: the result type of its function type is the error value, and the fact of `Body` about the constructor has no body node.

A function that is not `static` and that is a member of an interface works on an instance of the conforming type of the interface, and `Signature` gives the instance parameter of its function type that type.
The body of such a function is what a type that conforms to the interface uses when it has no function of its own for the requirement.
An expression cannot name a requirement of the interface by its name alone yet, and a nominal type cannot use such a body in place of a function of its own yet, so `Body` reports the body of such a function as not supported, and its fact about the function has no body node.
A function of an interface without a body gets no report.

### The analysis `ExtendedType`

`ExtendedType` computes the _extended type_ of an extension: the nominal type that the term before the bases clause of the extension names.
It evaluates the term in the scope around the members of the extension, in which the generic parameters of a generic extension are in scope, so the fact about a generic extension is stated in terms of those parameters.
For `extension<T> Box<T> : I {}`, the fact is `Box<T>`.
The term can name the nominal type through a type alias.

The checker reports each of the following extensions as not supported, and the fact about such an extension is the error value:

- An extension of a type that is no nominal type, such as a tuple type or a generic type parameter
- A generic extension with a pack parameter
- A generic extension that states a `where` clause whose proposition is no conformance proposition
- An extension without generic parameters that states a `where` clause, which the checker does not read
- A generic extension with a declared parameter that the extended type does not _determine_: one for which a type that the extension extends implies no generic argument, as `U` in `extension<T, U> Box<T> : I {}`

The fact is also the error value when the term has a diagnostic of its own, such as a term that names no type.
[Validation](#validation) reports an extension without a bases clause, and an extension that does not stand in the scope of a module.

The members of an extension are there to satisfy the requirements of the interfaces of its conformances, as [the analysis `Satisfaction`](#the-analysis-satisfaction) describes.
That an extension adds no member to its extended type is a rule of the language, and not something that the checker has yet to do.
The lookup of a member of a type therefore does not look at the members of an extension, so a term outside the extension cannot name one, and the checker reports such a term as it reports any name that is no member of the type.
Code inside an extension finds a member of the extension by its name alone, and not through an instance or through the type: `this.m()` finds no member `m` that the extension declares.
It reaches a member of the extended type by its name alone, as the code of the type itself does, and through an instance or through the type, as in `this.x`.
[The lookup](#lookup) of a name inside an extension reaches the member scope of the extended type after the member scope of the extension.
A declaration with the name that stands in the body of the extension is therefore nearer to the term than a member of the extended type, and the lookup finds it instead: a member of the extension, a parameter of a member, or a variable of a body.
A member of the extended type is in turn nearer than a generic parameter of the extension, which stands around the members of the extension, so the name denotes the member where both have it.

### Conformances that extensions state

An extension without generic parameters _extends_ its extended type alone.
A generic extension extends each type that results from substituting generic arguments for its generic parameters in its extended type, as `extension<T> Box<T> : I {}` extends `Box<Int>`, and its constraints say for which generic arguments it states its conformances.
An extension _applies_ to a type when it extends the type at generic arguments for which each of its constraints holds.
A nominal type conforms to the interface of each conformance of its declaration, and of each conformance of an extension that applies to it.

Code sees the extensions of its own module and of each module that its module imports.
`appendStatedWitnessesOfNominalType` gives the witnesses of the stated conformances of a nominal type in the following order, which is the order in which [the first witness](#generic-arguments) of a proposition about a nominal type is chosen:

1. The conformances of the nominal type declaration, in the order of its bases clause
2. The conformances of each extension of the module of the code that applies to the type, in the order of the extensions in the module, and for each extension in the order of its bases clause
3. The conformances of each extension of an imported module that applies to the type, in the order of the imports

The witness of a conformance that an extension states is the path to the conformance through the extension, at the generic arguments at which the extension applies to the type and with a witness for each constraint of the extension.
Code in two modules can see different extensions of one type, and so different first witnesses of one proposition.
The checker does not report two stated conformances with one proposition yet.

For a generic extension, the search matches the type with the extended type, as [the inference of generic arguments](#inference-of-generic-arguments) matches the type of an argument with the declared type of a parameter.
The match gives a generic argument for each declared parameter of the extension.
The search then looks for a witness of each constraint of the extension at those generic arguments, as it does for a generic declaration that a term gives generic arguments.
The extension applies when each constraint has a witness, and the extended type at the generic arguments is the type.

A search asks for the fact of `ExtendedType` about an extension only when the term of the extended type could name the type.
A term that is a name, with or without generic arguments, cannot name the type when the name differs from that of the nominal type declaration and a lookup of the name finds nominal type declarations alone.
Any other term could name the type: a type alias can name any type, a generic type parameter stands for every type, and a term that names no type makes the fact the error value.
When the fact of `ExtendedType` that a search asks for is the error value, a diagnostic has reported the extension, so a search that finds no witness then reports nothing more, and the term that needs the witness is an error term.
A search looks at the extensions in the scope of a module, and for a nominal type alone.
A term that needs a conformance which only an extension in another place states therefore still gets the report that the type does not conform, after the report of validation about the place of the extension, and so does a term that needs a conformance of a type that is no nominal type.

A search can meet an extension whose fact of `ExtendedType` is being computed.
When the computation of that fact itself makes the search, the search passes over the extension: the computation needs the answer of the search, so an answer that used the extension would make the extended type depend on a conformance that the extension itself states.
When the search belongs to another fact that the computation asked for, that fact and the extended type need each other, and the checker reports [a fact that depends on itself](#how-the-analyses-run).

An _extension application_ is the computation that decides whether one generic extension applies to one type, for code that looks up its names from one scope.
A constraint of a generic extension can be about a type that the extension itself has to apply to, so an extension application can need its own answer.
With `interface IHasA { associatedtype A; }`, `struct Box<T> {}`, `extension<T : IHasA> Box<T> : I where T.A : I {}` and `struct S : IHasA { typealias A = Box<S>; }`, the extension applies to `Box<S>` when `S.A`, which is `Box<S>`, conforms to `I`.
No finite chain of statements shows that the extension applies to `Box<S>`, so it does not: a search that an extension application makes for its own answer passes over the extension, and reports nothing.

A fact that the checker computes inside an extension application can need the answer of that application as well, as the proposition of a base of `S` would if the base named a type that takes a witness that `Box<S>` conforms to `I`.
The fact stays for the whole compile, and what a search finds when it passes over the extension holds only while the application is in progress.
The checker therefore reports a cyclic dependency between the fact and the application, in the form of its report about [a fact that depends on itself](#how-the-analyses-run), and the answer of the application is _blocked by an error_ from then on: the checker cannot tell whether the extension applies.
Whether a program has such a pair depends on which of the two the checker begins first, and so on the order of the declarations: a fact that the checker has computed before the application begins needs nothing of the application.
The checker does not yet give a program one result whichever of the two it begins first, so it can report a program and accept the same program with its declarations in another order.
A request for the same extension and the same type from the code of another scope is another extension application, which the checker carries out while the first one is in progress, and in which no search passes over the extension on account of the first one.

A chain of extension applications can also go on without one of them coming up again, so the checker follows a chain of at most 64 extension applications, each of which needs the next, and reports a longer chain once for the application that began it.
The report is about the application that began the chain, whose answer is blocked by an error from then on.
A search that meets an extension application whose answer is blocked by an error reports nothing more, and the term that needs the witness is an error term.
The report names the extension and the type, so it covers the extension applications of that extension and that type for the code of every scope.

One extension application can come up many times while another is in progress, so the checker keeps the answers of the extension applications that have ended, for as long as an application is in progress.
An answer can depend on a computation in progress, which a search passed over while the checker found the answer, and it then holds only while that computation is in progress.
For an answer that depends on extension applications in progress, the checker records how many of them have to be in progress for the answer to hold.
When the last of those ends, the checker drops the answer, unless that application has found that its extension does not apply, which is what a search that passed over the extension took to be the case.
It keeps no answer that depends on another kind of computation in progress.

The kept answers do not bound the work for every program.
Where several extensions state one conformance of a type, with constraints that lead to one another, the checker finds an answer again after an application that a search passed over has ended with an extension that applies, and the number of extension applications can grow with the number of paths through those extensions.
The checker therefore counts the extension applications that begin while one is in progress, and reports a count above 4096 once, about the outermost application.
The answer of every extension application is blocked by an error after that report.

### The analysis `ConformanceTarget`

`ConformanceTarget` computes the proposition that a stated conformance of a nominal type states: that the nominal type conforms to the interface that the base names.
For a conformance that an extension states, the nominal type is the fact of [`ExtendedType`](#the-analysis-extendedtype) about the extension, and the fact about the conformance is the error value when that fact is.
It checks the term of the base in the scope around the members of the stating declaration, in which the generic parameters of a generic nominal type declaration or of a generic extension are in scope.
A base of a struct or of an extension states a conformance and nothing else, so the checker checks its term against the kind of interfaces, as it checks the term of a constraint: the term names an interface, or a generic interface with its generic arguments.
The checker reports a base that names anything else, such as a struct, a function, or a generic interface without generic arguments, as "expected an interface", and the fact about the conformance of such a base is the error value.
A base whose term has a diagnostic of its own, such as a name that no declaration has, gets no second one.
An interface whose declaration states the attribute `[sealed]` takes a conformance only from a declaration of its own module, and the checker reports a conformance that a declaration of another module states to it.
It reports an interface of another module that states such an interface as a base as well, because each type that conforms to an interface conforms to its bases.

A base of an enum that names a type which is no interface names the _tag type_ of the enum: the type whose values stand for the cases.
The syntax of a base does not say which of the two a base names, so collection gives such a base the binding of a conformance as well, and `ConformanceTarget` tells the two apart.
No one classifier is expected of a base of an enum, so `checkTermOfAnyClassifier` checks its term.
That function reports a term that is no checked term, which is a name of functions, as "expected a type".
The checker does not read a tag type yet, so an enum that it accepts has the tag type `Int`, which is the tag type of an enum that states none.
It reports a base of an enum that names no interface, with the first row of the following table that applies, and the fact about such a base is the error value:

| Base                                                                                             | Report                                                    |
| ------------------------------------------------------------------------------------------------ | --------------------------------------------------------- |
| A base that names no type, such as a constant or a generic declaration without generic arguments | That the base is neither an interface nor an integer type |
| A type that is not the first base of the enum                                                    | That the tag type of an enum is the first of its bases    |
| A type that is neither an integer type nor `Bool`                                                | That the type is no tag type                              |
| An integer type or `Bool`                                                                        | Not supported                                             |

The language allows an integer type and `Bool` as a tag type, and the integer types are the scalar types of integers that the core module declares, such as `Int`, `UInt8` and `Int64`.

Each base is judged alone, so a nominal type with one base that names no interface still conforms to the interfaces of its other bases.

The analysis `Satisfaction` uses the proposition of a conformance, and so does [the search for a witness](#generic-arguments) of a constraint.
A lookup does not reach a member of the interface through the conformance.

### The analysis `Satisfaction`

`Satisfaction` computes what a nominal type provides for one requirement of an interface that the nominal type conforms to.
It has a fact for each conformance whose fact of `ConformanceTarget` is a proposition and each requirement of the interface of that proposition.
It also has a fact for each implied conformance that follows from such a conformance and each requirement of the interface of the implied conformance, as the end of this section describes.
The _witness of the conformance_ is the path to a stated conformance of the nominal type, from inside the stating declaration, or the implied witness of an implied conformance, and its proposition gives the interface and the generic arguments of the interface.
The fact is the reference to the function that satisfies a function, the type that satisfies an associated type, or the witness that satisfies a conformance requirement.
It is the error value when the nominal type provides nothing for the requirement, or when the checker cannot judge whether it does.

The _available members_ of a conformance are the members among which the checker looks for what satisfies a requirement with a name: the members of the stating declaration of the conformance, and, for a conformance that an extension states, then the members of the extended type of the extension.
A member of the extension stands before a member of the extended type, so a requirement that both could satisfy is satisfied by the member of the extension.
The type of a member of a generic nominal type is stated in terms of the generic parameters of its declaration, and a conformance that an extension states takes the member at the generic arguments of the extended type.

An available member satisfies a requirement that is an associated type when it has the name of the associated type and is a struct, an enum or a type alias without generic parameters.
The fact is the type that the member declares, or the type that the type alias names.

A witness satisfies a conformance requirement when it proves the _required proposition_ of the conformance requirement: the proposition that the base states, with three replacements.

- The conforming type of the conformance takes the place of the conforming type of the interface.
- The generic arguments of the interface in the proposition of the witness of the conformance take the place of the generic parameters of the interface.
  For a stated conformance of the nominal type, they are the generic arguments that the base of the stating declaration states.
- The witness of the conformance takes the place of the self witness.

For a base of the interface, the required proposition is therefore that the nominal type conforms to the interface of the base.
For a base of an associated type, it is that the type with which the nominal type satisfies the associated type conforms to the interface of the base.
[The search for a witness](#generic-arguments) finds the witness, and the fact is that witness: the reference to a conformance of a nominal type, an implied witness, or an abstract witness that the stating declaration can name, such as the witness parameter of a constraint of a generic nominal type declaration or of a generic extension.

A nominal type that conforms to an interface conforms to each base of the interface as well, whether or not a base states that conformance for it.
When the nominal type has a stated conformance to the base, as `struct S : J, I` has for `interface J : I`, the search finds that conformance, and the fact is the reference to it.
Otherwise the conformance of the nominal type to the base is an [implied conformance](../hir/hir.md#concepts), and the fact is an implied witness: the reference to the conformance requirement of the base through the witness of the conformance that implies it, or an earlier witness of the nominal type that proves the same proposition.
A fact _introduces_ an implied witness when its value is the reference to the requirement of its key through the witness of its key, as [the description of the facts](../hir/hir.md#analyses) defines both.
The nominal type must then provide something for each requirement of the interface of the base as well, and `Satisfaction` computes a fact for each of them, whose key holds the implied witness beside the stated conformance of the nominal type.
A report about such a fact points at the base of the stated conformance, as a report about that conformance does.
`findImpliedWitnessThatFactIntroduces`, which `slang-remastered-analyses.h` declares, says whether a fact introduces an implied witness, and `checkDeclaration` asks for the keys of the facts about a conformance until the facts that it has asked for add none.

A requirement is stated in terms of the parameters of its interface: the conforming type, the self witness parameter, and the generic parameters of a generic interface.
The _required type_ of a requirement that is a function is its function type with the arguments of the proposition in the place of the conforming type and of the generic parameters, and with the conformance in the place of the self witness.
For `interface IBox<T> { func get() -> T; }` and `struct IntBox : IBox<Int>`, the required type of `get` is `(IntBox) -> Int`.
An associated type in the type of a requirement is therefore the type with which the nominal type satisfies it: for `interface I { associatedtype A; func m() -> A; }` and `struct S : I` with `typealias A = Int;`, the required type of `m` is `(S) -> Int`.
The required type has an error when it names an associated type that the nominal type does not satisfy, and the checker then reports nothing more about the function.

An available member satisfies a requirement that is a function when the member meets three conditions:

- It is a function without generic parameters that has the name of the requirement.
- It is called on an instance exactly when the requirement is.
- Its function type is the required type.

The third condition asks for the same type, and not for a type that converts to the required type: the fact of the requirement is the reference to the member itself, and the checker makes no function that converts the arguments of a requirement to those of a member.
The function type of a function says whether the function changes its instance, so a member that states `[mutating]` satisfies only a requirement that states it, and a member that does not state it satisfies only a requirement that does not.
A function with another passing mode on a parameter, another result type or another error type therefore does not satisfy the requirement.

When no available member satisfies a requirement that is a function, what the checker reports depends on the available members and on the requirement, and the first row of the following table that applies decides:

| Case                                                                                                                                     | Report                                                                                                                                  |
| ---------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------- |
| No available member satisfies an earlier requirement of the interface that has the same name                                             | Nothing, because the report about that requirement stands for every requirement of the name                                             |
| An available function with the name of the requirement has a type with an error                                                          | Nothing, because a diagnostic has reported that type                                                                                    |
| An available member is a generic function with the name of the requirement that is called on an instance exactly when the requirement is | The first such function, as not supported: it could satisfy the requirement at generic arguments, which the checker does not infer here |
| The requirement has a body                                                                                                               | The conformance, as not supported, with the name of the requirement: the nominal type uses that body, which the checker does not check  |
| An available member with the name of the requirement satisfies no requirement of that name                                               | The first such member, as one that does not match the requirement                                                                       |
| Any other case: no available member has the name of the requirement, or each such member satisfies another requirement with that name    | The conformance, with the name of the requirement that the nominal type lacks                                                           |

Several requirements of an interface can share a name, as overloaded functions do, and one report then stands for all of them that no available member satisfies.

When no available member satisfies a requirement that is an associated type, the checker reports the first available member with the name of the associated type as one that does not match the requirement.
When no available member has the name, it reports the conformance, with the name of the associated type that the nominal type lacks.
It reports nothing when no available member satisfies an earlier requirement of the interface that has the same name.

When the search finds no witness for the conformance requirement of a base of an associated type, the checker reports the available member that satisfies the associated type as one that does not match the requirement.
The report names the member and not the base, so one report stands for all the conformance requirements of an associated type for which the search finds no witness: the first of them gets it.
A base with a diagnostic of its own does not take the report from a later base.
The checker reports nothing about a conformance requirement when the nominal type does not satisfy the associated type, or when a diagnostic has reported the base of the conformance requirement.
When a statement that the checker does not read could state the proposition, it reports the conformance as not supported instead.

The checker _judges_ four kinds of requirement:

- A function without generic parameters
- An associated type that states no `where` clause
- A conformance requirement that a base of such an associated type states
- A conformance requirement that a base of the interface states

It reports a conformance to an interface with any other requirement, such as a property, a generic function or an associated type with a `where` clause, as not supported, once for each such conformance, and the fact about each such requirement is the error value.
A requirement whose own type has an error, which a diagnostic has reported, gets no report at a conformance, and neither does a requirement that lacks its name, which the parser has reported.

### Expressions

What a term means can depend on where it stands: the literal `1` is an `Int` where no other type is expected of it, and a `Float32` where a `Float32` is expected.
The checker therefore checks a term in two steps, and the description of the steps uses the following terms:

- The _expected classifier_ of a term is the classifier that the code around the term requires of what the term denotes, as [Type terms](#type-terms) defines it.
- The _expected type_ of a term is its expected classifier when the code around the term needs a proper value of one type.
- The _default type_ of a term is the type that the term has when no type is expected of it.
- To _prepare_ a term is to work out everything about it that does not depend on its expected classifier.
  The result is a _prepared term_, whose kind says what is left to decide.
- To _check_ a prepared term against a classifier is to decide what is left with that classifier as the expected one, and to report a term that cannot have the classifier.
  The result is a checked term.
- To _settle_ a prepared term is to decide what is left where no classifier is expected, so that each part of the term has its default type.
  The result is a checked term as well.
  `findDefaultType` finds the default type of a term by settling the term in a [universe](#type-terms): a term whose settling reports a diagnostic has no default type, and the checker discards the universe.

A prepared term has one of the following kinds:

| Kind         | What the term is                                                                                                                                                                                                                                                                    | What checking or settling it does                                                                                                                                                                                                                          |
| ------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Checked      | A term whose classifier does not depend on what is expected of it, which preparing has therefore settled as a checked term: a proper value, a place with the accesses that it allows, a term that denotes a type, an interface, a module or a generic declaration, or an error term | Settling gives the checked term itself. Checking coerces it to the expected classifier: the checker finds the implicit conversion from its classifier to the expected one, reads a place, and applies the conversion, or reports that there is none        |
| Overload set | The functions that a name finds, among which only a call can choose                                                                                                                                                                                                                 | Reports it: with what the name denotes where a type or an interface is expected, and as not supported where a value is expected, because the checker does not handle a function as a value                                                                 |
| Literal      | A numeric literal whose suffix does not state its type                                                                                                                                                                                                                              | Gives it its expected type when it can have that type, or its default type                                                                                                                                                                                 |
| Tuple        | A tuple of prepared terms                                                                                                                                                                                                                                                           | Makes the tuple of the values of its elements: each element is checked against the corresponding element type of an expected tuple type with as many elements, and settled otherwise. Where a type is expected, the term is the tuple type of its elements |
| Pending call | A call whose arguments leave several [candidates](#calls) to choose among, or leave a generic argument of its one candidate to their default types                                                                                                                                  | Chooses the callee, as [the section on calls](#calls) describes                                                                                                                                                                                            |

The default type of a decimal integer literal without a suffix is the first of `Int`, `Int64` and `UInt64` that holds its integer on every target.
The default type of such a literal that is not decimal is the first of `Int`, `UInt`, `Int64` and `UInt64` that does.
An integer literal without a suffix can have each integer type of the core module that holds its integer on every target, and each floating-point type.
The default type of a floating-point literal without a suffix is `Float32`, and such a literal can have each floating-point type.
The checker tests the number of a floating-point literal against the range of the type that the literal takes, which is its default type or the type that is expected of it.
It warns about a number that the type cannot hold, and the literal is then the infinity of the type, or zero for a number that is too small.
A literal whose digits state a number above zero that no floating-point type holds gets that warning when it is prepared, once.
A literal with a suffix has a type that no expected type changes: it is a constant of that type, and a prepared term of the kind Checked.
The suffixes are those of the legacy language:

- In the suffix of an integer literal, `u` states that the integer is unsigned, `ll` states a type of 64 bits, and `z` states a type of the width of a pointer.
  The letter `l` alone changes no type: it states the width that an integer literal has without it.
  An integer literal with a suffix has the first type that holds its integer on every target, among the types that the table below gives for the suffix.
- The suffix `f` of a floating-point literal states `Float32`, each of `h`, `hf` and `fh` states `Float16`, and each of `l`, `lf` and `fl` states `Float64`.

| Suffix of an integer literal | Types, in order                     |
| ---------------------------- | ----------------------------------- |
| `l`                          | Those of a literal without a suffix |
| `u` or `ul`                  | `UInt`, `UInt64`                    |
| `ll`                         | `Int64`, `UInt64`                   |
| `ull`                        | `UInt64`                            |
| `z`                          | `IntPtr`                            |
| `uz`                         | `UIntPtr`                           |

The letters of a suffix stand in either case, and the letter `u` stands before or after the letters of a width.
The checker reports a literal with any other suffix, and an integer literal that is too large for every type that its suffix allows.
It reports a hexadecimal floating-point literal as not supported.
The checker finds the types of literals, and the type `Bool` of the literals `true` and `false` and of a condition, as the declarations with those names in the core module.

The accesses of a place are reading, writing, which replaces the value that the place holds, and modifying, which changes that value where it is.
The declaration of a variable decides which accesses the variable allows, and a field of an instance is a variable that is reached through the instance:

| Variable                                              | Accesses                                                              |
| ----------------------------------------------------- | --------------------------------------------------------------------- |
| A variable that the keyword `var` declares            | Every access                                                          |
| A variable that the keyword `let` or `param` declares | Reading                                                               |
| A parameter of the mode `in` or `borrow`              | Reading                                                               |
| A parameter of the mode `out`, `inout` or `ref`       | Every access                                                          |
| `this` in a constructor                               | Every access                                                          |
| `this` in a function that states `[mutating]`         | Every access                                                          |
| `this` in any other function                          | Reading                                                               |
| A field of `this` in a constructor                    | Every access, because the constructor gives each field its value      |
| A field that is reached through any other instance    | The accesses that both the instance and the field's own keyword allow |
| An element of an array                                | The accesses that the array allows                                    |
| An element of a vector                                | The accesses that the vector allows                                   |
| An element of an `RWStructuredBuffer`                 | Every access, whatever the expression of the buffer allows            |
| The element of a parameter group                      | Reading, whatever the expression of the parameter group allows        |

The checker handles the following terms as expressions:

| Term                                                                                                                                                           | Expression                                                                                                                                                                                       |
| -------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| A name                                                                                                                                                         | What the lookup of the name finds: a variable, an enum case, a generic value parameter, the functions with the name, a type                                                                      |
| `true`, `false`, a numeric literal                                                                                                                             | A constant                                                                                                                                                                                       |
| `this`                                                                                                                                                         | The instance of the body                                                                                                                                                                         |
| The name `This`, inside a struct, an enum, an interface or an extension                                                                                        | The type that the name denotes there, as [Type terms](#type-terms) describes                                                                                                                     |
| A term between parentheses                                                                                                                                     | The term                                                                                                                                                                                         |
| A tuple                                                                                                                                                        | A `MakeTuple` of the values of its elements, where a value is expected                                                                                                                           |
| A function type                                                                                                                                                | The function type                                                                                                                                                                                |
| A member of a module or of a type                                                                                                                              | What the member with that name is                                                                                                                                                                |
| A member of an expression                                                                                                                                      | The field with that name of the type of the expression, or its functions with that name, when each of them is called on an instance                                                              |
| A member of a generic type parameter, of an associated type through a witness or of the conforming type of an interface, or of an expression whose type is one | The requirements with that name that the type has through a witness, as [Members through a witness](#members-through-a-witness) describes                                                        |
| A call                                                                                                                                                         | A `Call` of the function that [the call chooses](#calls)                                                                                                                                         |
| A call whose callee is an array type                                                                                                                           | A `MakeArray` of the values of the arguments, as [Calls](#calls) describes                                                                                                                       |
| A call whose callee is a vector type                                                                                                                           | A `MakeVector` or a `MakeVectorFromScalar` of the values of the arguments, as [Calls](#calls) describes                                                                                          |
| A subscript term whose base is a type                                                                                                                          | The array type, as [Type terms](#type-terms) describes                                                                                                                                           |
| A subscript term whose base is an expression of an array type or of a vector type                                                                              | An `Element` of the array or the vector and of the index, which must have an integer type                                                                                                        |
| A subscript term whose base is an expression of a structured buffer type                                                                                       | A `BufferElement` of the buffer and of the index, which must have an integer type                                                                                                                |
| A member term or a subscript term whose base is an expression of a parameter group type                                                                        | The member or the element that the term names in the `ParameterGroupElement` of the parameter group, which the checker takes as the base in place of the group, as the paragraphs below describe |
| A member term whose base is an expression of a vector type                                                                                                     | An `Element` or a `Swizzle` of the vector, as the paragraphs below describe                                                                                                                      |
| An application of an operator other than `&&` and `\|\|`                                                                                                       | A call of the functions with the name of the operator                                                                                                                                            |
| A `try` term                                                                                                                                                   | A `Try` of the call that is its operand, as [Error handling](#error-handling) describes                                                                                                          |
| A conditional, as in `c ? a : b`                                                                                                                               | A `Conditional` of the condition and of the two values                                                                                                                                           |
| An application of `&&` or of `\|\|`                                                                                                                            | A `Conditional` on the first operand, in which the second operand is one value and a constant is the other                                                                                       |

A `throw` term is no expression.
The checker handles it where it is a statement of its own, as [Error handling](#error-handling) describes, and reports it anywhere else as not supported.

An element of an array is a part of the array, as a field is a part of an instance: the `Element` is a place when the array is a place, and a value otherwise.
An array takes one index, and the checker reports a subscript term that states more than one index for an array with the diagnostic of the language for a multi-dimensional array.
The checker does not compare an index that is a constant with the element count of the array.
An index is a value of any integer type.
The checker first checks the term of an index against `Int`, which is the default type of an integer literal and decides a term that waits for the type that is expected of it.
A term that does not check against `Int` is an index when it settles, with no type expected of it, as a value of another integer type, and the checker otherwise reports it as a term that is no `Int`.
A vector has elements as an array has, and a subscript term with one index names one of them: the `Element` is a place when the vector is a place, and a value otherwise.
The checker reports a subscript term that states more than one index for a vector or for a structured buffer as not supported.

A _structured buffer type_ is the struct `RWStructuredBuffer` or the struct `StructuredBuffer` of the core module at an element type.
A subscript term whose base is an expression of a structured buffer type is a `BufferElement`.
A program can read and write the elements of an `RWStructuredBuffer`, so its `BufferElement` is a place with every access, whether or not the expression of the buffer is a place.
A program can only read the elements of a `StructuredBuffer`, so its `BufferElement` is a value.
The checker knows the two structs by their names, and does not yet call a subscript that a type declares.

A _parameter group type_ is the struct `ConstantBuffer` or the struct `ParameterBlock` of the core module at an element type, and a _parameter group_ is a value of such a type.
A parameter group holds one value of its element type, its _element_, which a program can read and cannot write.
The element is a `ParameterGroupElement`: a place that allows reading alone, whether or not the expression of the parameter group is a place.
The two structs declare no member, and the checker knows them by their names: it handles no declaration that states an implicit conversion yet, so the core module cannot state on the two structs what the rest of this passage describes.
A parameter group stands where its element does, which the checker brings about in five ways:

- A member term whose base is a parameter group names a member of the element of the group.
  A subscript term whose base is a parameter group applies to that element as well, because an index does not choose among parts of a parameter group itself.
  When that element is a parameter group in turn, the term goes into its element as well, and so on.
  `getTermInsideParameterGroups` gives the base that such a term then has.
- Where the checker chooses by the type of a value what the source text around a term means, and expects no type of the term, it chooses by the type of the element of a term that is a parameter group.
  `settleTermAsProperValueInsideParameterGroups` settles such a term, and `getTypeInsideParameterGroupTypes` gives the type for code that has a type alone.
  The following terms are the terms of this sort:
  - The index of a subscript term
  - The subject of a `switch` statement
  - The sequence of a `for`-`in` statement
  - The operand of a `throw` term
  - The value that decides the type of a [conditional](#conditionals)
  - An argument of a [call of a vector type](#calls), whose type says how many elements the argument states
- A parameter group converts implicitly to whatever its element converts to, by the subsumption rule.
  The converted value is a `Read` of the `ParameterGroupElement`.
- A parameter that takes a place takes the place of the element of an argument that is a parameter group.
  That place allows reading alone, so the checker reports it for a passing mode that needs another access.
- [Inference](#inference-of-generic-arguments) matches the declared type of a parameter with the type of an argument that is a parameter group, or with the type of an element inside it.

Everywhere else, a parameter group is a value of its own type.
A variable without a stated type whose initial value is a parameter group has the parameter group type, as the `e` of `let e = c;` has for a parameter group `c`, and a parameter whose type is a parameter group type takes the parameter group itself.
A term whose base is a parameter group type names no member: the type is no parameter group, its struct declares nothing, and [an extension adds no member to its extended type](#the-analysis-extendedtype).

A member term whose base is an expression of a vector type names elements of the vector, and no member that the struct `Vector` declares.
The name is one to four letters, all of the set `xyzw` or all of the set `rgba`, and the letter at a position of either set names the element of the vector at that position.
`prepareElementsOfVectorByName` checks such a term:

- One letter names one element, and the term is an `Element` of the vector with a constant index, which is a place when the vector is a place.
- Two to four letters name a vector of those elements in the order of the letters, and the term is a `Swizzle` of the value of the vector. A `Swizzle` is a value, so a program cannot assign to several elements of a vector through one name yet.

The checker reports any other name, and a name with a letter for an element that the vector does not have, with one diagnostic, which says that the name names no elements of the vector.
It reports a member term of a vector whose element count is no constant as not supported, because it cannot tell which elements such a vector has.

Two types are the same type exactly when they are the same value, and the checker converts a value from one type to another implicitly only when the value is a parameter group.
An expression that has another type than its expected type, and that does not convert to it, is reported with both types.
A type with an error, which a diagnostic has reported, is compared with no other type, so one mistake gives one diagnostic.

The checker reports each form that it does not handle yet as not supported:

- A member of an expression that is neither a field nor a function
- A `static` function that is named through an expression, as in `s.f()`, and with it every other function of that name: a call chooses among all the functions with a name, so the callee that the language chooses could be the one that the checker cannot call yet
- A function that is used as a value
- A property or an entry point that is used as a value
- A subscript term whose base is an expression of another type than an array type, a vector type or a structured buffer type, and is no parameter group that holds a value of such a type, because the checker does not handle the subscripts that a type declares
- A subscript term that states no index, and a subscript term that states more than one index for a vector or for a structured buffer
- A member term of a vector whose element count is no constant
- The keywords `none` and `nullptr`
- A requirement of an interface that the checker does not judge, or that a term names without a witness, as [Members through a witness](#members-through-a-witness) describes
- Every form of term that the table leaves out

Two gaps give another report, or none.
A member that a type has through a `where` clause without a witness parameter is reported as no member of the type, because the lookup of a member looks in the following places and nowhere else:

- The member scope of the type
- The interface of the constraint that a type parameter states after its name
- The interfaces of the bases of an associated type
- The interfaces of the `where` clauses about a type parameter or an associated type
- The interface around the term, for a member of the conforming type that `This` denotes
- The bases of each of those interfaces, and the bases of those in turn

The schema gives no analysis to the value of an enum case, to the body of an accessor, or to the default value of a generic value parameter, so the checker does not check them, and reports nothing about them.

The checker does not report seven mistakes in declarations yet:

- A second stated conformance of a nominal type with the proposition of an earlier one, of which [the search for a witness](#generic-arguments) finds the first
- A second `throws` clause of a function, of which the checker uses the first
- A struct that holds a field of its own type, of which no value can exist
- A second `module` declaration among the source units of a module, of which the collection uses the first
- A default value of a parameter of the mode `out`, `inout` or `ref`, which no call can pass
- A function with the name `&&` or `||`, which no application of the operator calls
- An array type whose element count is negative, as in `Int[-1]`, which [Type terms](#type-terms) describes

### Conditionals

The condition of a conditional is a `Bool`, and its two values have one type, which is the type of the conditional.
A term has a _fixed type_ when no expected type can change its type: a prepared term of the kind Checked has one, and a literal, an overload set, a tuple and a pending call have none.
The first value decides the type of the conditional, and the second value is checked against that type, unless only the second value has a fixed type: the second value then decides, and the first is checked against its type.
A value without a fixed type that decides, as the first of two literals does, decides with its default type, and a [parameter group](#expressions) that decides does so with the type of its element.
The type that is expected of a conditional does not help to decide yet, so `let x: Float = c ? 1 : 2` is reported as a mismatch of types.
A conditional with a value that has an error is an error term, so the checker reports a value of the wrong type once, and not again as a conditional of the wrong type.

`a && b` is the conditional that gives `b` when `a` holds and `false` otherwise, and `a || b` is the one that gives `true` when `a` holds and `b` otherwise.
Each operand is a `Bool`, and an application of either operator is a call of no function: the checker looks up no function with the name of the operator.

### Calls

A call names its callee with a term, and the term can name several functions: the functions that share a name, or the constructors of a type when the term names a nominal type.
An operator other than `&&` and `||` is a function whose name is the operator, so an application of such an operator is a call of the functions that a lookup of the operator finds.
A prefix operator and a postfix operator consider only the functions that carry the modifier `prefix` or `postfix`, and an infix operator only the functions that carry neither.

The description of how a call chooses its callee uses the following terms:

- A _candidate_ is a reference to a function that the callee term names, with the generic arguments that the term gives the function.
  A generic function that the term leaves [partially specialized](#generic-arguments) is a candidate as the term names it: the reference to its generic declaration, with the generic arguments that the term states.
- The _callee of a candidate_ is the reference that the call calls when it chooses the candidate.
  It is the candidate itself, except for a partially specialized function.
  The callee of that candidate is the function at the generic arguments that the term states, and at those that the checker [infers](#inference-of-generic-arguments) for the other declared parameters from the arguments of the call and from the type that is expected of it, with the witness of each constraint of the function for those arguments.
  The candidate has no callee when the checker infers no generic argument for one of those parameters, or when a constraint of the function does not hold for the generic arguments.
- A candidate is _applicable_ when it has a callee, the callee declares a parameter for each argument of the call, each argument can be passed to its parameter, and the call can leave out the argument of each parameter that the callee declares after those.
  A call can leave out the argument of a parameter that has a default value and takes a value: the mode `in` or `borrow`.
  `judgeCandidate` judges a candidate by checking the call as a call of that candidate alone, in a [universe](#type-terms) of its own, and the candidate is applicable when that check reports no error.
  The check has three steps, in this order:

  - The call has a number of arguments that the candidate takes.
  - The arguments have types that the candidate takes: a generic candidate has a generic argument for each of its generic parameters, each of its constraints holds for those generic arguments, and each argument has a type that its parameter takes.
  - Each argument that a parameter takes as a place denotes a place that allows what the candidate does to it.

  No step is one that only a generic candidate can fail at, or only a candidate that is not generic, so a candidate of neither kind is closer to being applicable for being of its kind.

- The _instance_ of a call is what the callee works on when the callee is [called on an instance](../hir/hir.md#analyses), as a function that a nominal type declares without `static` is.
  It is the base when the callee term is a member of an expression, as in `s.f()`, and the instance of the body when the callee term is a name alone.
  A callee term that names a function through its type, as in `S.f()`, gives no instance.

`passArgument` passes an argument to a parameter, and reports an argument that the parameter does not take.
It checks the type of the argument first, with `checkTypeOfArgument`, and then, with `checkPlaceOfArgument`, that an argument which the parameter takes as a place denotes a place that allows what the mode of the parameter needs.
`canPass` passes an argument in a universe that it then discards, and answers whether the passing has reported no error.
An argument can be passed to a parameter in the following cases:

- A parameter of the mode `in` or `borrow` takes an argument that checks against the type of the parameter.
  Such an argument has the type of the parameter, can be given that type, as a literal and a pending call can, or is a parameter group that converts to that type.
  A tuple among the arguments can be given a tuple type with as many elements as the tuple, when each element of the tuple checks against the corresponding element type: `f((1, 2))` applies to a parameter of the type `(Int, Float)`.
- A parameter of the mode `out` takes an argument that is a place of the type of the parameter and allows writing.
- A parameter of the mode `inout` or `ref` takes an argument that is a place of the type of the parameter and allows modifying.
- An argument that is an error term rules no candidate out.
  A parameter whose type has an error takes every argument that its mode allows: any argument for the mode `in` or `borrow`, and a place that allows what the mode needs for the mode `out`, `inout` or `ref`.

The number of applicable candidates decides what the call is:

- With no applicable candidate, the checker reports the call.
  A candidate that fails at a later step of its check is _closer_ to being applicable than one that fails at an earlier step.
  When one candidate is closer than every other, the checker commits what the check of that candidate has reported, so the reports of the call are those of a call whose only candidate is that one:

  - That the call passes a number of arguments that the candidate does not take
  - The generic arguments that the arguments of the call do not imply, or the constraint that does not hold for them
  - Each argument that its parameter does not take

  When several candidates tie as the closest, the checker reports that no candidate is applicable, with the default types of the arguments.

- With one, the call calls the callee of that candidate, unless the type that is expected of the call can still change that callee, as the last item of this list describes.
- With several, the checker drops each candidate that another applicable candidate is _better_ than, and when exactly one candidate is left, the call calls its callee, with the same exception.
  A candidate is better than another when it is less general: the other would be applicable to arguments that have the types of its parameters, and it would not be applicable to arguments that have the types of the parameters of the other.
  The comparison takes each candidate as the callee term names it.
  A generic parameter of a partially specialized function whose generic argument the callee term states is that argument there.
  A generic type parameter without a stated argument is a type of its own, which is the same type as no other, and a generic value parameter without one is a compile-time value of its own.
  `f(a: Int)` is better than `f<T>(a: T)`: `f<T>` is applicable to an argument of the type `Int`, and `f(a: Int)` is not applicable to an argument of the type `T`.
  A constraint makes a candidate less general in the same way: `f<T : I>(a: T)` is better than `f<U>(a: U)`, because `U` states no constraint, so `f<T : I>` is not applicable to an argument of the type `U`.
  A constraint counts the same wherever a candidate states it: neither of `f<T : I>(a: T)` and `f<U>(a: U) where U : I` is better than the other, because the `where` clauses of a candidate hold for its generic parameters in the comparison.
  The comparison is one of types alone, and the passing modes of the parameters take no part in it: neither of `f(a: Int)` and `f(a: inout Int)` is better than the other.
  A candidate whose function type has an error is neither better nor worse than another.
  Neither of two candidates is better when the checker cannot tell whether one of them would be applicable to the parameter types of the other, because of an error that a diagnostic has reported or of a statement of conformance that the checker does not read.
  A call that such a comparison leaves with several candidates is an error term, which the checker reports as not supported when the cause is such a statement.
  The checker also cannot compare a partially specialized function that has a constraint which mentions both a generic parameter with a stated argument and one without, as `Y : IPairs<X>` does for `m<Int>` and `func m<X, Y : IPairs<X>>(a: X, b: Y)`.
  Such a constraint holds for some generic arguments of the second parameter and not for others, so the function as the callee term names it has no witness for it, and the checker reports a call with several applicable candidates of which one is such a function as not supported.
  The specification states no rule for this choice yet, so the preference for a less general candidate is the checker's own.
- With several candidates left, the call is a pending call, and what finishes it chooses among the callees of those candidates.
  With one candidate left, the call is a pending call as well when only the default types of its arguments decide a generic argument of that candidate, as they decide the `T` of `func identity<T>(a: T) -> T` for the call `identity(1)`.
  Such a call calls its one candidate whatever is expected of it, and a judgment does not see every mistake of a call: a call of a function that throws needs a `try`, for one.
  The checker therefore settles the call once when it makes it, in a [universe](#type-terms).
  It commits the universe of a settling that reports an error, and the call is then an error term, and it discards any other universe, so that the call stays pending.
  A check against a type first gives each candidate for which default types decided a generic argument the callee that it has when that type is expected of the call: `getCalleeOfCandidateAtExpectedClassifier` judges the candidate again with the expected type, which [the inference](#inference-of-generic-arguments) uses, and the candidate keeps the callee that it had without an expected type when it is not applicable then.
  When the checker cannot tell whether the candidate is applicable then, because of an error that a diagnostic has reported or of something that it does not support yet, which it reports, the call is an error term.
  The check keeps the callees with the expected result type, and when exactly one is kept, the call calls it.
  Settling takes the one callee whose parameter types are the default types of the arguments, and so does a check that keeps several callees, among those that it keeps.
  The default type of a pending call is the result type of the callee that settling takes.
  The checker reports a call that this leaves without one callee as ambiguous.
  The code around a pending call can settle or check it more than once, as a call with several candidates does with an argument.
  The run keeps the checked term of each settling and of each check that has reported nothing, with the classifier that was expected, and a later settling or check with the same classifier gives that term.
  A pending call with an argument that has an error is not reported again: it is an error term.

The instance of a call is not among its arguments, and does not help to choose the callee.
The `Call` passes the instance to the first parameter of the function type of a callee that is called on an instance, before the arguments, and the checker reports a call that gives such a callee no instance, or an instance of another type than the callee takes.
The body of a member of a nested type has an instance of another type than a function of the outer type takes.

How the `Call` passes the instance depends on the callee, as the passing of an argument depends on the mode of its parameter:

| Callee                                   | What the `Call` passes                                                                         |
| ---------------------------------------- | ---------------------------------------------------------------------------------------------- |
| A function that states `[mutating]`      | The place of the instance, which must allow modifying, as the argument of an `inout` parameter |
| Any other function called on an instance | The value of the instance: a `Read` of the place when the instance is a place                  |

The checker reports a call of a function that states `[mutating]` whose instance is no place that allows modifying: a value that is in no place, as the result of a call is, a `let` variable, a parameter of the mode `in`, or `this` in a function that does not state the attribute.
The callee term gives the instance before the call has chosen its callee, so a term of the kind `OverloadSet` or `PendingCall` holds the instance as an `InstanceOfCall`: the checked term of the place or of the value.

A call of a function that throws is the operand of a `try` term, and its expression is a `Try` that holds the `Call`.
[Error handling](#error-handling) says what the checker requires of such a call.
The `try` term does not help to choose the callee: the checker chooses the callee first, and then looks at whether it throws.

For each argument that a call leaves out, the call passes a `DefaultValue`, which names the parameter of that argument.
The call asks for the `Initializer` fact of that parameter, so a default value that needs itself, as that of `func f(a: Int = f())` does, is reported as a cycle.
A parameter for which a call passes a default value does not help to choose the callee: the comparison of two candidates looks at the parameters of the arguments that the call states, and at no other.
When the candidates that are left declare the same types for those parameters, only the type that is expected of the call can choose between their callees, and the call is ambiguous when that type does not.

The types of the parameters and of the result of a candidate, and of its callee, are those of [the type of the reference](#generic-arguments).
For a generic function with generic arguments, and for a function of a generic type, they are the types that the declaration states, with each generic parameter replaced by its generic argument.

`1 + 2` is therefore a call of `+` at the type `Int` where no type is expected of it, and a call of `+` at `Float32` where a `Float32` is expected.
The rule about default types stands in for something that is missing: the checker does not rank the applicable candidates by the conversions that their arguments need, because the one implicit conversion that it has so far, from a parameter group to its element, gives no candidate a rank.

A call whose callee is a proper type, with one argument that checks against that type, is an _explicit coercion_: the call is that argument, as a value of the type.
`Double(0.1)` is the literal `0.1` as a `Double`, and `Int(x)` is the value of `x` when `x` holds an `Int`.
`tryPrepareCallAsExplicitCoercion` checks the argument against the type in a [universe](#type-terms), which it commits when the check has succeeded.
Any other call of a type creates a value, as the rest of this section describes, and so does a call after a `try`, which the checker reports as it reports a `try` before a call of a constructor that does not throw.

A call whose callee is an array type creates an array, and states the value of each element as an argument: `Int[3](1, 2, 3)` is a `MakeArray` of the three values.
The element type is expected of each argument.
The struct `Array` of the core module declares no constructor for such a call, and two functions give the call its meaning.
`prepareCalleeOfCall` reads the callee `T[]` as the type of the arrays of as many elements as the call states arguments, so `Int[](1, 2, 3)` creates a value of the type `Int[3]`, and `Int[]()` one of the type `Int[0]`.
`prepareCallOfArrayType` then prepares the call, and reports the following calls:

- A call with another number of arguments than the array type has elements is reported as a call that no function takes.
- A call of an array type whose element count is no constant, which is a generic value parameter or a stuck call, is reported as not supported, because the checker cannot compare that element count with the number of the arguments.
- A `try` term before the call is reported as it is before a call of a function that does not throw.

A call whose callee is a vector type creates a vector, and `prepareCallOfVectorType` prepares it.
An argument of such a call that is a vector with the element type of the callee, and with a constant element count, is a _vector of elements_.
The arguments state the elements in one of two ways:

- One argument that is no vector of elements states the value of every element: `float3(s)` is a `MakeVectorFromScalar` of `s`.
- Otherwise the arguments state the elements in order: `float4(v.xy, 0.0, 1.0)` is a `MakeVector` of the three values.
  A vector of elements states as many elements as it has, and every other argument states one element.

The struct `Vector` of the core module declares no constructor for such a call either.
No constructor can declare the second way, in which the number of the arguments depends on the element count, and a vector stands for several elements.
A constructor could declare the first way, and the checker gives both ways their meaning in one place.

The checker tells a vector of elements from the value of one element by the [default type](#expressions) of the argument, and by the type of the element for an argument that is a [parameter group](#expressions).
A vector of elements keeps its type, and the element type is expected of every other argument.
A vector with another element type is therefore reported as an expression of another type than the element type.
`prepareCallOfVectorType` reports the following calls:

- A call whose arguments state another number of elements than the vector type has is reported as a call that no function takes.
- A call of a vector type whose element count is no constant is reported as not supported.
- A `try` term before the call is reported as it is before a call of a function that does not throw.

A call with an argument that has an error gets no report of its own, because the checker cannot tell how many elements such an argument states.

### Inference of generic arguments

A call can name a generic function without stating all of its generic arguments: `identity(1)` states none for `func identity<T>(value: T) -> T`, and `convert<Int>(x)` states the first of two for `func convert<To, From>(value: From) -> To`.
The callee of such a [partially specialized](#generic-arguments) candidate is the function at the generic arguments that the callee term states, and at those that the arguments of the call, and the type that is expected of it, imply for the other declared parameters, which the checker _infers_.
A call that chooses the candidate holds the reference to the function at those generic arguments, as a call that states all of them does.

The checker infers from the arguments of the call, and from the type that is expected of the call where the arguments leave a generic argument to their default types.
A candidate can therefore have two callees: the one that the defaults give it, and the one that it has when a type is expected of the call.
The rules apply to each _part_ of an argument, and each part has a declared type that _takes_ it:

- An argument that is a tuple, and whose parameter has a tuple type with as many elements as the tuple, has the parts of its elements as its parts.
  The declared type that takes an element is the element type at the position of the element.
  Such a tuple is no part itself.
- Any other argument, and any other element of such a tuple, is one part.
  The declared type that takes an argument is the type that the function declares for the parameter of the argument.

For `func first<T>(pair: (T, Float)) -> T`, the argument `(1, 2)` has the parts `1`, which `T` takes, and `2`, which `Float` takes.
The checker infers by the following rules:

- A declared parameter whose generic argument the callee term states has that generic argument, and the arguments of the call give it no other.
  The rules below treat it as a declared parameter to which an earlier part with a type of its own has given that generic argument.
- A part that is a value or a place has a type of its own, and the checker _matches_ that type with the declared type that takes the part.
  The two types must be the same but for the declared parameters of the function, and the generic argument of each declared parameter is what stands in its place in the type of the part: a type for a type parameter, and a compile-time value for a value parameter.
  For `func unbox<T>(box: Box<T>) -> T`, an argument of the type `Box<Int>` gives `T` the generic argument `Int`, and for `func count<let N : Int>(v: Fixed<N>) -> Int`, an argument of the type `Fixed<3>` gives `N` the generic argument `3`.
  The candidate is not applicable when the two types differ anywhere else, or when two parts give one declared parameter two generic arguments that differ.
  A stuck call in the type of a parameter gives no declared parameter a generic argument, because the checker does not invert the operation of the call, so the match lets the stuck call agree with whatever stands in its place.
  For `func next<let N : Int>(a: Fixed<N>, b: Fixed<N + 1>)`, the first argument gives `N` its generic argument, and the candidate is applicable when the second argument has the type `Fixed<N + 1>` at that generic argument.
- A part that is a [parameter group](#expressions) stands where its element does, so a parameter takes the part, or an element inside it.
  The types that the declared type can take are the type of the part, its element type, the element type of that type when it is a parameter group type in turn, and so on, and the checker chooses among them in one of two ways:
  - A declared type that is a declared parameter alone, and that has no generic argument yet, matches every type.
    It takes the last of those types, which is no parameter group type, so that a generic function works on the value that a parameter group holds.
    For a `c` of the type `ConstantBuffer<Int>`, `identity(c)` therefore gives the `T` of `func identity<T>(a: T) -> T` the generic argument `Int`, and `c + 1` calls the operator at `Int`.
  - Any other declared type takes the first of those types that it matches.
    `func unwrap<T>(group: ConstantBuffer<T>) -> T` therefore takes `c` itself and gets the generic argument `Int`, and `identity<ConstantBuffer<Int>>(c)` takes `c` itself as well, because the callee term has given `T` its generic argument.
- A literal, a pending call and a tuple that is a part wait for the type that is expected of them.
  A part that a parameter of the mode `out`, `inout` or `ref` takes does not wait, because no expected type makes such a part a place: the checker matches its default type as it matches the type of a part that has one of its own, and the check of the call then reports that the argument is no place.
  Such a part gives a declared parameter a generic argument only when the type that takes the part is that declared parameter alone, and when no part with a type of its own gives the declared parameter one.
  The generic argument of the declared parameter is then a default type of one of its parts that wait: the first, in the order of the arguments of the call, that each of those parts can have.
  `pair(1, 2.5)` therefore gives the `T` of `func pair<T>(a: T, b: T)` the generic argument `Float32`.
  The default type of a tuple is the tuple type of the default types of its elements, so `identity((1, 2.5))` gives the `T` of `func identity<T>(a: T) -> T` the generic argument `(Int, Float)`.
  A value parameter is the type of no parameter, so a value parameter gets its generic argument from a match alone.
- The type that is expected of the call, when the check of a pending call knows it, comes before the default types: the inference matches the declared result type of the function with it.
  A match of the expected type with the declared result type gives generic arguments to the declared parameters that the types of the arguments leave without one, so `let x: Float = identity(1)` calls `identity<Float>`.
  The match gives its generic arguments together or not at all. It gives none when the result type cannot be the expected type, and when a part that waits cannot have the type that the match gives its declared parameter, as the literal of `let x: Int = identity(1.5)` cannot be an `Int`.
  The expected type decides nothing more: a candidate is applicable whatever its result type is, and the [subsumption rule](#type-terms) says whether the built call stands where the type is expected.
- A candidate with a declared parameter that all of this leaves without a generic argument is not applicable, with the two exceptions that the end of this section states.

The inference alone does not make a candidate applicable: its callee must still meet what [the section on calls](#calls) requires.
In the code of a generic function, the generic type parameters of that function are types like any other, so for a function that calls itself with its own parameters as arguments, the checker infers its own type parameters as the generic arguments.

The checker infers generic arguments for the functions for which it [handles stated ones](#generic-arguments): those whose declared parameters are type parameters and value parameters, and whose `where` clauses each state a conformance proposition.
The inference gives a generic argument for each declared parameter, and no witness.
The checker then finds the witnesses of the function for the inferred generic arguments, with `specializeGenericAtArguments`, as it does for stated ones, and a candidate whose constraint does not hold for them is not applicable.
The declared type of a parameter can hold a witness parameter of the function, as `V<T>` does for `struct V<T : I>` in `func k<T : I>(v: V<T>)`.
The match lets the witness in the type of the argument stand in its place, whatever it is, because the test of each argument against the type of its parameter at the witnesses that the checker finds compares the two.
The declared type can hold an implied witness as well, as `V<S>` does for a nominal type `S` that conforms to `I` by implication, and the match lets it agree with what stands in its place for the same reason.
The declared type can also be an associated type through a witness parameter of the function, as `T.A` is in `func g<T : I>(a: T, b: T.A)`, or through a conformance requirement through one, as `T.A.B` is.
Which type that is depends on the witness, so the match lets any type stand in its place, for the same reason.
An associated type through an abstract witness whose witness parameter belongs to a declaration around the function is a type that the reference to the function settles, and the match compares the type of the argument with it.
A candidate that declares fewer parameters than the call states arguments, or that declares a further parameter whose argument a call cannot leave out, is not applicable at any generic arguments, and the checker infers nothing for it.
For every other candidate, the checker reports the following calls as not supported, even when another candidate is applicable, because the language can prefer the candidate that the checker cannot judge:

- A call with a candidate that has a pack parameter or a `where` clause whose proposition is no conformance, when the callee term states no generic arguments
- A call whose arguments leave a declared parameter of a candidate without a generic argument, when each such declared parameter states a default value

An argument with an error says nothing about a declared parameter.
When that leaves a declared parameter of a candidate without a generic argument, the call is an error term, and gets no report of its own.

### Statements

The statements of a block are checked in the order of the source text.
A statement that declares a variable, with or without a label, gives the statements after it, to the end of its block, a new scope that holds the variable, as [the description of body nodes](../hir/hir.md#bodies) says.
The initial value of a local variable is checked before the variable is in scope, and a local variable hides a declaration with the same name that an outer scope holds, an earlier local variable of the same block included.

The checker handles the following statements:

| Statement                   | What the checker requires                                                                                                                                                                                                                                    |
| --------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `let` or `var`              | A pattern that is a name; a type or an initial value; an initial value of the stated type                                                                                                                                                                    |
| An assignment               | A target that is a place and allows writing; a value of the type of the place                                                                                                                                                                                |
| An expression statement     | An expression whose value a statement can drop: one of the type `()`, or a call of a function that states the attribute `[DiscardableResult]`, with or without a `try` before it. The value of any other expression would be lost without the code saying so |
| A block                     | Nothing                                                                                                                                                                                                                                                      |
| `if`, `while`, `do`-`while` | A condition that is an expression of the type `Bool`                                                                                                                                                                                                         |
| A C-style `for`             | A condition, when it has one, that is an expression of the type `Bool`; an initializer and a step that meet what their statements require                                                                                                                    |
| `for`-`in`                  | A pattern that is a name; a sequence that is an array, or a parameter group that holds one; when the pattern states a type, the element type of the array                                                                                                    |
| `switch`                    | A subject of an integer type or of an enum, or a parameter group that holds such a value; in each `case` label, a constant of that type that no other label of the statement states; at most one `default` label                                             |
| `return`                    | A value of the result type of the function, or no value in a function that returns nothing                                                                                                                                                                   |
| `break`, `continue`         | For `break`, a loop or a `switch` statement around it, and for `continue`, a loop; with a label, a statement around it that has the label and is of such a kind                                                                                              |
| `throw`                     | A thrown error that has [somewhere to go](#error-handling)                                                                                                                                                                                                   |
| `do`-`catch`                | What its statements require; in each clause, one of [the forms that the checker handles](#error-handling)                                                                                                                                                    |
| `discard`                   | Nothing                                                                                                                                                                                                                                                      |
| `defer`                     | What its deferred statement requires; in the deferred statement, no `return`, and no `break` or `continue` that leaves or continues a statement around the `defer` statement, and no thrown error that leaves the deferred statement                         |
| A statement with a label    | What the statement requires                                                                                                                                                                                                                                  |

A _C-style `for` statement_ has an initializer, a condition and a step between its parentheses, and "`for` statement" means that statement in the rest of this section.
The initializer of a `for` statement is a `let` or a `var`, an assignment or an expression, and its step is an assignment or an expression.
A variable that the initializer declares is in scope for the rest of the `for` statement, and for nothing after it.
The condition of a `do`-`while` statement is outside its body, so it cannot name a variable that the body declares.

A `for`-`in` statement runs its body once for each element of its sequence, and the only sequence that the checker handles yet is an array.
The variable that the pattern declares is in scope in the body, and not in the sequence, and the program cannot change it.
`checkForIn` gives a `ForIn` for a statement without a mistake, and an `ErrorStmt` for any other.
It checks the body all the same, with a variable of the type that it has for it, so that the mistakes of the body are reported with those around it.
A statement whose pattern is not a name is the exception: the names of its pattern would be undefined in the body, so the checker reports the pattern and leaves the body unchecked.

A label is in scope for the statement that it stands on, and a jump with a label takes the innermost statement around it that has the label.
Several labels can stand on one statement, as in `a: b: while (c) {}`, and each of them names that statement.
A `break` without a label leaves the innermost loop or `switch` statement around it, and a `continue` without a label continues the innermost loop around it, so a `continue` in a case of a `switch` statement continues a loop around that statement.
The checker reports a jump whose label no statement around it has, and a jump whose label stands on a statement that the jump cannot leave or continue.

The statements of a case of a `switch` statement are the statements of a block of their own, so a variable that one of them declares is in scope to the end of the case.
The language requires the value of a `case` label by the rate `Link`.
The checker reports a label whose expression reads something that the program computes, such as a variable, as a term whose value must be known at link time.
The value of any other label is the compile-time value of its expression, which [the evaluator of generic arguments](#generic-arguments) computes, so a label can state `1 + 2` or name a constant that a `@Compile let` declares.
The evaluator computes a call of an operator only at the type `Int`, so the checker reports such a call in a label of another integer type as not supported.
The checker reports a label whose value depends on a generic value parameter as not supported, because that value is no constant of the declaration, and reports a pattern that is no expression as not supported as well.
A reference to a generic value parameter is such an expression: its value is known for each use of the generic declaration, and not for the declaration itself.

The _deferred statement_ of a `defer` statement is the statement that it defers.
Once control has passed a `defer` statement, the program runs the deferred statement when control leaves the scope that the `defer` statement stands in, and control then goes on as it was going.
Control therefore cannot jump or return out of a deferred statement: the checker reports a `return` in a deferred statement, and a `break` or a `continue` in it that would leave or continue a loop or a `switch` statement around the `defer` statement.
A jump in a deferred statement can leave or continue a loop or a `switch` statement that stands inside the deferred statement.
A thrown error cannot leave a deferred statement either, as [Error handling](#error-handling) describes.

The checker does not report three mistakes in statements yet:

- A case of a `switch` statement whose statements can reach their end, which the language does not allow: control that reaches the end of such a case leaves the statement
- A `discard` statement in code that does not run in a fragment shader
- A clause of a `do`-`catch` statement that can take no thrown error, because an earlier clause of the statement takes each thrown error that it would take

A compound assignment, as in `x += 1`, is an application of an operator: a call of the functions with the name of the operator, which take the first operand as a place that they change.
It stands where an expression of the type `()` can: as an expression statement, or as the initializer or the step of a `for` statement.
An increment or a decrement, as in `i++`, is an application of an operator in the same way.
Its function gives the number before or after the change, and states the attribute `[DiscardableResult]`, so `i++` can stand in those places as well.

The checker reports each statement that it does not handle yet as not supported: a pattern that takes a value apart, a condition that declares a variable, and a `for`-`in` statement whose sequence is no array.
The checker does not check that a function returns on every path, or that a variable has a value before it is read.

### Error handling

A callable whose declaration states `throws` and a type is a _function that throws_: a call of it can end with a _thrown error_ of that type in place of a result, as [the description of body nodes](../hir/hir.md#thrown-errors) says.
That type is the _error type_ of the callable.
A thrown error is a value that the program computes when it runs, and has nothing to do with a term or a type _with an error_, which is one that a diagnostic has reported.

Two terms give rise to a thrown error:

- A `throw` term gives rise to the value of its operand.
  The checker handles a `throw` term that is a statement of its own, which is an expression statement, or the initializer or the step of a `for` statement.
  It reports a `throw` term that stands anywhere else as not supported.
- A `try` term gives rise to the thrown errors of its operand, which is a call of a function that throws.
  The operand is a call term or an application of an operator other than `&&` and `||`, with or without parentheses around it.
  The `try` term covers that one call, and not a call among its arguments: in `try (g(1) + 1)`, the call is the application of `+`, and `g(1)` is the operand of no `try` term.

A thrown error goes to the first of the following that exists:

1. The innermost `do`-`catch` statement whose `do` statement holds the term, and one of whose clauses takes the thrown errors of its type.
   The program runs the first clause of that statement that takes the thrown error.
   Nothing converts a thrown error: a clause with a parameter takes a thrown error whose type is the type of its parameter, and no thrown error of another type.
2. The caller of the callable whose body holds the term, when the error type of that callable is the type of the thrown error.

A thrown error cannot leave a deferred statement, as a jump cannot.
For a term in a deferred statement, only a `do`-`catch` statement inside the deferred statement takes the thrown error, and the thrown error does not go to the caller.
The initial value of a variable is code of no callable, so a thrown error does not go to a caller from it either.

The checker reports the following mistakes, each with the diagnostic that the legacy front end has for it:

| Mistake                                                                                                                       | Diagnostic                             | What the checker goes on with                           |
| ----------------------------------------------------------------------------------------------------------------------------- | -------------------------------------- | ------------------------------------------------------- |
| A `try` term whose operand is neither a call term nor an application of an operator other than `&&` and `\|\|`                | 30090                                  | The operand, as if no `try` stood before it             |
| A `try` term before a call of a function that does not throw                                                                  | 30091                                  | The call                                                |
| A call of a function that throws that is the operand of no `try` term                                                         | 30094                                  | An error term                                           |
| A `throw` or a `try` in a deferred statement whose thrown error no `do`-`catch` statement of that deferred statement takes    | 30113 for a `throw`, 30114 for a `try` | An `ErrorStmt` for a `throw`, an error term for a `try` |
| A `throw` or a `try` whose thrown error would go to the caller, in code whose callable does not throw, or in an initial value | 30115 for a `throw`, 30093 for a `try` | The same                                                |
| A `throw` or a `try` whose thrown error would go to the caller, in a callable with another error type                         | 30116                                  | The same                                                |

The checker reports nothing about where a thrown error goes when the type of the thrown error has an error, or when the thrown error would go to the caller of a callable whose error type has an error.

The checker finds the thrown errors that the clauses of a `do`-`catch` statement take before it checks the `do` statement, because the clauses decide where a thrown error of the `do` statement goes.
The clauses take the thrown errors of the `do` statement alone: one that arises in the statement of a clause goes on as if the `do`-`catch` statement did not stand around it.
The checker handles two forms of clause:

- A clause without a parameter, as in `catch { }` and in `catch () { }`, takes the thrown errors of every type.
- A clause with one _plain parameter_, which states a name and a type and neither an external label, nor a passing mode, nor a default value, takes the thrown errors of the type of that parameter.
  The parameter declares a local variable that holds the thrown error, which the statement of the clause can read and cannot write.

The checker reports a clause of any other form as not supported, and does not check the statement of such a clause, which could name a parameter that the checker has not declared.
A clause that the checker has reported, as not supported or for the type of its parameter, takes the thrown errors of every type, so that a thrown error that the clause was meant to take gets no report of its own.

The checker does not report an entry point that throws, which the legacy front end reports.

## Tests and Tools

The unit tests of the checker are in `../../front-end-unit-test/`, among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end): `unit-test-declarations.cpp` tests collection, validation and lookup, and `unit-test-checker.cpp` tests `checkModule`, and through it the checking of declarations and the core module.

The dump tool runs the steps on a file, as a module of one source unit, and shows the declarations and the diagnostics.
The mode `-decls` collects and validates the declarations of the file alone, and the mode `-hir` runs `checkModule` and shows each fact with its declaration:

```bash
./build/remastered/Release/bin/slang-remastered-dump -decls file.slang
./build/remastered/Release/bin/slang-remastered-dump -hir file.slang
```

The mode `-check-hir` of the tool runs `checkModule` on every file that its paths name, and checks that the declarations of each file have [the properties that the declarations of every module have](../hir/hir.md#properties-of-the-declarations), and that the analysis tables hold [a fact of the right form](../hir/hir.md#analyses) for each fact that an analysis computes about a declaration.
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
- `slang-remastered-checker.h` declares the checking of declarations, and the question of whether the checker takes generic arguments for a declaration. `slang-remastered-checker-internal.h` declares the class `Checker`, which the files below implement, and no other file includes it.
- `slang-remastered-checker.cpp` runs the analyses, and reports a fact that depends on itself.
- `slang-remastered-signatures.cpp` holds the analysis `Signature`.
- `slang-remastered-conformances.cpp` holds the analyses `ExtendedType`, `ConformanceTarget` and `Satisfaction`, computes the proposition of a constraint, finds the witnesses of the constraints of a generic declaration and the extensions that apply to a type, and builds the reference to the declaration at its generic arguments.
- `slang-remastered-term-preparation.cpp` prepares every term, and resolves calls.
- `slang-remastered-term-checking.cpp` checks a prepared term against the classifier that is expected of it, gets the value of a checked term, builds the reference to a declaration, decides which generic arguments the checker takes, judges a generic argument against the classifier of its parameter, and evaluates a checked expression to a compile-time value.
- `slang-remastered-inference.cpp` infers the generic arguments of a generic function from the arguments of a call, and matches a type with the extended type of a generic extension.
- `slang-remastered-statements.cpp` holds the analyses `Initializer` and `Body`, and checks statements.
- `slang-remastered-stage-attributes.h` and `slang-remastered-stage-attributes.cpp` hold the reading of the stage attributes of an entry point, and of the system value attribute and the rate of a parameter of an entry point.
