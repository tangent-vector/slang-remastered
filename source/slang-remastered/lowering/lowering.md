# Lowering

Lowering turns a module that the [remastered front end](../front-end/front-end.md) has checked, a _checked module_, into IR, the form of a program on which [the rest of the compiler](../../slang/compiler.md) works.
`lowerModule`, which `slang-remastered-lowering.h` declares, takes a checked module and adds its instructions to an IR module that the caller created.
[The shim](../shim/shim.md#compiling-a-module) calls it for each module that the remastered library compiles, and the IR dump tool calls it to show the IR of a source file.

Lowering reads [the HIR](../front-end/hir/hir.md) of the module: its declarations, the facts about them, and the body nodes of its function bodies and initial values.
[The description of the IR](../../slang/ir/ir.md) defines _instruction_, _decoration_ and _IR builder_, and the description of the HIR defines the terms for the HIR, such as _binding_, _fact_, _body node_ and _place_.

## Concepts

- A _code context_ is what lowering knows about the code that it is building: the body of one function, or the initial value of one variable.
  Beside the IR builder that adds the instructions, a code context holds the following:
  - The generic environment of the code
  - The place of each parameter and local variable
  - The place of the instance that `this` denotes
  - The blocks that the jumps of each loop and of each `Switch` go to
  - The block at the end of the innermost scope around the statement that lowering is at, and the number of `Defer` statements that are pending at that statement
  - The block of each `CatchClause` that can take a [thrown error](#thrown-errors) of that statement
- A place _has an address_ when lowering gives it storage, which a `load` reads and a `store` writes.
  A place without storage is the value that it was given, and [the table of places](#places) says which places those are.
- A _generic environment_ is the table that says which instruction of the IR stands for each generic parameter that the code at hand can name: a type parameter, a value parameter, or the witness parameter of a constraint.
  [Generics](#generics) says where those instructions come from.
  For the type of a requirement of an interface, and for the default value of a parameter of one, the table also gives the instructions that stand for the conforming type and for the self witness parameter of the interface.
- Three kinds of instruction of the IR stand for what the HIR says about interfaces:
  - An _interface type_ is the type that an interface becomes.
    It holds a _requirement entry_ for each requirement that lowering handles, which pairs the key of the requirement with a value that depends on the kind of the requirement:
    - For a function, the type of the function
    - For an associated type, an `associated_type` instruction
    - For a conformance requirement, a witness table type
  - A _witness table_ is what a conformance becomes, and what a [witness](../front-end/hir/hir.md#concepts) that names the conformance refers to.
    It names an interface type and a conforming type, and holds an entry for each requirement entry of the interface type, which pairs the key of the requirement with the function, with the type or with the witness that satisfies it.
    The IR holds one witness table for an interface type and a conforming type.
    An [implied conformance](../front-end/hir/hir.md#concepts) becomes a witness table as well, which the witness table of the conformance that implies it holds for the key of the base.
    Lowering places the table of the implied conformance before the table that holds it, inside the same generics, and no other instruction refers to it.
  - A _witness table type_ is the type of every witness table of one interface type, and of an IR parameter that takes one.

## What Lowering Requires

`lowerModule` requires a module that the checker reported no error for.
Such a module holds no error value, no `ErrorExpr` and no `ErrorStmt`, and lowering asserts that it meets none.

Lowering reports each declaration, and each construct of a body, that it cannot lower yet, with the diagnostic that the checker uses for a construct that it does not support.
The IR of a module with such a report is incomplete.
It lacks a declaration that lowering cannot lower, and it holds a stand-in where code uses what lowering cannot lower: a poison value for a value or for a place, and `void` for a type.
A struct whose field has an initial value lacks that value.
An enum whose case states its value has the IR of an enum whose cases state none.

## Declarations

Lowering creates the instruction of a declaration when something first needs it: the walk over the declarations of the module, or a use of the declaration by another.
A table from each binding to its instruction makes every use of one declaration refer to one instruction.
The body of a function is lowered after that, from a queue, so that a function can call itself, or a function that the source text declares later.

| Declaration                                                         | Instructions                                                                                                                                                                                                                                                                                                        |
| ------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| A struct                                                            | A struct type, with a field for each field of the struct                                                                                                                                                                                                                                                            |
| A field                                                             | A struct key                                                                                                                                                                                                                                                                                                        |
| An interface                                                        | An interface type, with a requirement entry for each requirement that the checker judges, and a `thisTypeWitness` of the interface [at its own generic parameters](#generics)                                                                                                                                       |
| A function of an interface                                          | A struct key, which carries the decoration of a static requirement when the function is called on no instance, and its requirement entry                                                                                                                                                                            |
| An associated type of an interface                                  | A struct key, and its requirement entry                                                                                                                                                                                                                                                                             |
| A conformance requirement of an interface                           | A struct key without a name, and its requirement entry                                                                                                                                                                                                                                                              |
| A stated conformance of a nominal type                              | A witness table, with an entry for each requirement entry of the interface type, and a witness table for each implied conformance that follows from the conformance: one for each implied witness that a fact of `Satisfaction` introduces                                                                          |
| An extension                                                        | None of its own: lowering lowers its conformances and the members that its body declares                                                                                                                                                                                                                            |
| An enum                                                             | An enum type whose tag type is `Int`; a case has no instruction, and a use of it is the number of the cases before it, as a value of the enum                                                                                                                                                                       |
| A function, or an entry point                                       | A function, whose parameters are the parameters of the declaration                                                                                                                                                                                                                                                  |
| A function that is called on an instance                            | A function whose first parameter is the instance, as in its function type in the HIR                                                                                                                                                                                                                                |
| A constructor                                                       | A function that returns the instance, which is a variable of its body                                                                                                                                                                                                                                               |
| A variable with a [storage rate](../front-end/hir/hir.md#variables) | An IR global variable, with a block that returns its initial value when it has one, which the checker allows for every such variable but a group-shared one. Its type states the group-shared rate for a group-shared variable, the actual-global rate for a global variable, and no rate for a per-strand variable |
| A program parameter                                                 | A global parameter                                                                                                                                                                                                                                                                                                  |
| A compile-time constant                                             | A global constant. Its value stands in the innermost of its [generics](#generics) when the constant lies in a generic declaration, and in the module otherwise                                                                                                                                                      |
| A type alias                                                        | None: a use of the alias is already the type that it names                                                                                                                                                                                                                                                          |

Each instruction of a declaration carries the name of the declaration as a name hint.
The name of a member of a type follows the names of the types around it, as in `Outer.Inner.member`, and a constructor has the name `init`.
An extension has no name, so the name of a member of an extension follows the name of its extended type.

A type of the HIR becomes an IR type as follows:

| Type                                                                                                                     | IR type                                                                                                                               |
| ------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------- |
| A scalar type of the core module                                                                                         | The basic type of the IR with the same values. `Int32` and `Int` have one basic type, and so have `UInt32` and `UInt`.                |
| An array type, which is the struct `Array` of the core module at its generic arguments                                   | The array type of the IR type of the element type and of the instruction of the element count                                         |
| A vector type, which is the struct `Vector` of the core module at its generic arguments                                  | The vector type of the IR type of the element type and of the instruction of the element count                                        |
| A structured buffer type, which is `RWStructuredBuffer` or `StructuredBuffer` of the core module at its generic argument | The structured buffer type of the IR with the same name, of the IR type of the element type and of the default layout of the elements |
| A type of `ConstantBuffer` of the core module                                                                            | The constant buffer type of the IR, of the IR type of the element type and of the default layout of the element                       |
| A type of `ParameterBlock` of the core module                                                                            | The parameter block type of the IR, of the IR type of the element type                                                                |
| `ByteAddressBuffer` or `RWByteAddressBuffer` of the core module                                                          | The byte address buffer type of the IR with the same name                                                                             |
| A struct                                                                                                                 | Its struct type                                                                                                                       |
| An enum                                                                                                                  | Its enum type                                                                                                                         |
| The conforming type of an interface                                                                                      | The type `this_type` of the interface [at its own generic parameters](#generics)                                                      |
| An associated type through a witness                                                                                     | A `lookupWitness` of the key of the associated type in the instruction of the witness                                                 |
| A conformance proposition                                                                                                | The witness table type of the interface of the proposition                                                                            |
| A tuple type without elements                                                                                            | `Void`                                                                                                                                |
| Any other tuple type                                                                                                     | A tuple type                                                                                                                          |
| A function type                                                                                                          | A function type, with the IR type of its error type as an attribute when the function throws                                          |
| A parameter of the mode `in`                                                                                             | The type of the parameter                                                                                                             |
| A parameter of any other mode                                                                                            | The pointer type of the mode, to the type of the parameter                                                                            |

A conformance proposition is no type of a variable: it is the classifier of a witness, and lowering reads it as the type of a witness table and of the IR parameter that takes one.

A nominal type can have two stated conformances with the same proposition, which the checker does not report yet.
When neither of them lies in a generic, both lower to the one witness table that the IR holds for that interface type and that conforming type.
The table gets its entries from the one that the checker takes as the witness of the proposition, which is the first of them in [the order of the stated conformances](../front-end/checker/checker.md#conformances-that-extensions-state): lowering lowers the conformances of a nominal type declaration before those of an extension of the type in the same module, and the extensions of a module in the order of the source text.

Lowering creates the instruction of a struct, of an enum, of an interface, of a callable or of a conformance when the walk or a use first needs it, so a declaration can stand before or after its uses in the source text, although an interface, the types of its requirements and the conformances to it can each mention the others.
Lowering a type can lead back to the declaration whose instruction is being created: the type of an IR parameter for a constraint names an interface at generic arguments, a generic argument can take a conformance as a witness, and a witness table names the functions that satisfy the requirements of its interface.
For each of those declarations but a conformance without generics, lowering therefore records the instruction that a use of the declaration refers to before it lowers a type for the declaration, so that a part that mentions the declaration finds the instruction:

- For a declaration with [generics](#generics), it records the outermost generic as soon as the generics and their parameters exist, before it lowers the type of a parameter.
- For a struct, an enum, an interface or a callable without generics, it records the type or the function as soon as it has created it, before it lowers a field, a requirement or the type of the function.

A conformance without generics is the exception: a witness table names its interface and its conforming type from the start, so lowering lowers both before it creates the table.
It then looks whether lowering them has created the table, and creates nothing more when it has.
Lowering lowers the type of a variable with a storage rate before it creates the instruction of the variable, because that type cannot mention the variable.
It lowers the type and the value of a compile-time constant before it creates the global constant, because neither can mention the constant: the checker reports a constant whose type or value needs the constant itself.
A constant with generics has its outermost generic recorded first, as every declaration with generics has.

Lowering reports every other declaration: a property, a subscript, and a variable of any other category.
It reports the following about interfaces:

- A requirement that the checker does not judge is reported, and the interface type has no entry for it.
  [The analysis `Satisfaction`](../front-end/checker/checker.md#the-analysis-satisfaction) lists the requirements that the checker judges.
- The body of a function of an interface is reported, and not lowered.

It also reports an enum case that states its value, because it does not read that value yet.
The checker reports an enum that states its tag type, so the tag type of an enum that lowering meets is `Int`.
It also reports the initial value of a field, the initial value of a program parameter, and the default value of a parameter of an entry point.
The declaration of a parameter adds no instruction for its default value: each call that leaves out the argument for the parameter holds the instructions of that value, as [Default Values and Conditionals](#default-values-and-conditionals) describes.

Lowering reports a function of a module that has no body, because such a function would be an IR function that no module defines.

Lowering gives an instruction an export decoration in two cases: for a declaration that its caller passes a record for, and for the key of a requirement of an interface.
No other instruction has a linkage decoration, so the IR does not yet say which of its other instructions another module can reach.

The caller of `lowerModule` passes an `EntryPointDecorations` record for each entry point that the rest of the compiler has to find in the IR, and lowering gives the function of that entry point the decorations that the record describes:

- An export decoration with the record's `exportedName`, by which IR linking finds the function
- An entry-point decoration with the record's `profile`, `name` and `moduleName`
- A decoration with the record's `threadGroupSize`, when the record's `hasThreadGroupSize` is true

The caller also passes an `ExportOfDeclaration` record for each program parameter and for each field that another IR module refers to, and lowering gives the global parameter, or the key of the field, an export decoration with the record's `exportedName`.
The IR module that holds the layout of a program refers in that way to the parameters and the fields that the layout names, and IR linking joins the two instructions of one name.

The key of a requirement of an interface has an export decoration with a _link name_, which is a name that lowering makes itself.
IR linking finds the entries of a witness table that a program uses by the names that their keys are exported under.
A link name tells a declaration from every other declaration of its module, and from the declarations of an IR module with another name, so the IR modules that a program links together must have different names.
After the prefix `_SR`, it has one part for each declaration from the module down to the declaration itself: the length of a name, and then the name.
The name of the first part is the name of the IR module that `lowerModule` fills, and the name of every other part is the name of its declaration.
Where the scope of the declaration holds earlier declarations of the same name, as it can for functions with one name, the number of those declarations follows between two `_`.

## Generics

A _generic_ of the IR is an instruction that holds a block with parameters and with the instructions of one value, which the block returns.
A `specialize` instruction names a generic and an argument for each of its parameters, and stands for the value of the generic at those arguments.

A struct, an enum, an interface, a function or a constructor that is generic, or that lies in a generic declaration, gets generics of its own: one for each generic declaration that the declaration is or lies in, with the generic of an outer declaration around that of an inner one.
A compile-time constant that lies in a generic declaration gets such generics as well.
A stated conformance whose stating declaration is generic, or lies in a generic declaration, gets such generics around its witness table as well, and so does a member of a generic extension: a generic extension contributes an IR generic around its members and its conformances, as a generic nominal type declaration does.
The instructions inside the generic of an interface name the interface _at its own generic parameters_: a `specialize` of the generic at the parameters of that generic.
For an interface without generic parameters, the interface at its own generic parameters is the interface type itself.
Each generic has an IR parameter for each generic parameter of its generic declaration: a parameter of the kind of types for a type parameter, a parameter of the type of the value parameter for a value parameter, and after those a parameter whose type is a witness table type for the witness parameter of each constraint, whether a type parameter states the constraint after its name or a `where` clause states it.
The type of such a parameter names the interface of the constraint at its generic arguments, which can mention any parameter of the generic: in `func f<U : J<V<T>>, T : I>()`, with `struct V<X : I>`, the type `V<T>` takes the witness that `T` conforms to `I`, whose parameter stands after the parameter for the constraint of `U`.
The IR lets the type of a parameter of a generic stand after the parameter: its validator makes that exception to the rule that an operand stands before its user (`canRelaxInstOrderRule` in `source/slang/ir/slang-ir-util.cpp`).
Lowering therefore creates all the parameters of a generic before it gives one of them its type.
For `struct Box<T> { func replaced<U>(value: U) -> Box<U> {} }`, the struct type lies in a generic with a parameter for `T`.
The function lies in a generic with a parameter for `U`, and that generic lies in another generic, which has a parameter of its own for `T`.
One generic parameter therefore has a separate IR parameter in each declaration that can name it, and the functions that lower a type take the generic environment of the code whose instructions they build.

| HIR                                                                                                | IR                                                                                                                                                                                                                                                                                                                             |
| -------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| A generic type parameter, as a type                                                                | The instruction that the generic environment of the code at hand gives for it                                                                                                                                                                                                                                                  |
| An enum case, as a generic argument                                                                | An integer constant of the IR type of the enum, whose number is the number of the cases before the case, so that two uses of one case are one instruction                                                                                                                                                                      |
| A generic value parameter, as a generic argument or in an expression                               | The instruction that the generic environment of the code at hand gives for it                                                                                                                                                                                                                                                  |
| A stuck call, as a generic argument                                                                | The constant that the operation of the call computes, when the instruction of each argument is a constant for which the operation gives a value, as `N + 1` is at a reference that gives `N` a constant. Otherwise, the `constexpr` instruction of the operation, such as `constexprAdd`, at the instructions of the arguments |
| A witness parameter, as a witness                                                                  | The instruction that the generic environment of the code at hand gives for it                                                                                                                                                                                                                                                  |
| A conformance requirement through a witness, as a witness                                          | A `lookupWitness` of the key of the conformance requirement in the instruction of that witness, whose type is the witness table type of the proposition of the conformance requirement                                                                                                                                         |
| A conformance, as a witness                                                                        | Its witness table, or a `specialize` of the outermost generic around the table at the generic arguments of the path to the conformance                                                                                                                                                                                         |
| A requirement that a call reaches through a witness                                                | A `lookupWitness` of the key of the requirement in the instruction of the witness, which the call then calls                                                                                                                                                                                                                   |
| The self witness of an interface, as a witness                                                     | In a requirement entry of the interface type, the `thisTypeWitness` of the interface at its own generic parameters. In what lowering makes at a reference that reaches a requirement through a witness, such as the default value of a parameter of the requirement, the instruction of that witness                           |
| A reference with the generic arguments of one declaration                                          | A `specialize` of the outermost generic of the declaration at the instructions of the arguments: the IR type of each type and the instruction of each compile-time value, in the order of the declared parameters, and then the instruction of each witness                                                                    |
| A reference with the generic arguments of several declarations, such as `Box<Int>.replaced<Float>` | A `specialize` for each of those declarations, from the outermost inward, in which the result of one `specialize` is the generic that the next one specializes: `specialize(specialize(%Box.replaced, Int), Float)`                                                                                                            |
| A field of a generic struct                                                                        | One struct key, which stands in the module and names the field at any generic arguments                                                                                                                                                                                                                                        |

The table from each binding to its instruction holds the outermost generic of such a declaration, because that is what a use refers to.
The type of a generic around a struct, an enum or an interface is the kind of types.
The type of a generic around a function is a generic of its own, with the same parameters, whose value is the type of the function: that is how the IR states the type of a function at each choice of generic arguments.
The type of a generic around a witness table is such a generic too, whose value is the type of the witness table, and so is the type of a generic around a compile-time constant, whose value is the type of the constant.

A type, a `specialize` instruction, a `lookupWitness` instruction or a `constexpr` instruction that names an IR parameter of a generic has to stand in the block of that generic.
Lowering does not choose that block: the IR marks those instructions as _hoistable_, and the IR builder places a hoistable instruction by the operands of the instruction, in the block of the innermost generic that defines one of them, whatever the insertion point of the builder is.
The builder also gives one hoistable instruction for one opcode at the same operands, so two stuck calls of one function with the same arguments are one instruction.
Lowering adds every other instruction of such a declaration with a builder that points into the innermost generic of the declaration.

The IR builder finds the type of a field only in a struct type, and the type of a value of a generic struct is a `specialize` instruction, so lowering states the type of each field that code reads or takes the address of.

Lowering reports a generic declaration that has a pack parameter among its [declared parameters](../front-end/hir/hir.md#concepts), or that states a `where` clause whose proposition is no conformance proposition, together with everything that it holds.
Nothing that lowering reads uses such a declaration from outside it, because the checker reports each term of a signature or of a body that gives such a declaration generic arguments.
Lowering also reports an entry point that can name a generic parameter, and a variable with a storage rate that can.

## The Core Module

A function of [the core module](../front-end/checker/checker.md#checking-a-module) has no body, because it stands for an operation that the IR has an instruction for.
Lowering does not walk the declarations of the core module.
A module uses types and functions of the core module.
It can also name an interface of the scalar types as the constraint of a generic parameter, and a conformance of a scalar type to such an interface is then the witness of that constraint.
Lowering creates the interface type of such an interface and the witness table of such a conformance in the module that uses them, as it creates those of a declaration of the module itself.
Such an interface declares no member.
The interface of the integers has the interface of the numbers as its base, so its interface type has the one requirement entry of that base, and each witness table for it holds the witness table of that base.
Lowering recognizes such a type with `tryGetCoreTypeOfType`, which says which [core type](../front-end/hir/hir.md#core-types) a type is, and a function of module scope of the core module by its name and its fixity, which the table below lists.
[The functions of the byte address buffer types](#functions-of-the-byte-address-buffer-types) have a table of their own.
A call of such a function becomes the instruction of its operation on the values of the arguments, and a call of a compound assignment, of an increment or of a decrement also reads and writes the place of its first operand.
Each row of the table applies to the function at every operand type that the core module declares the function for.
A call of a constructor of a scalar core type becomes a cast of its argument to that type.

| Function                                | Instruction                                          |
| --------------------------------------- | ---------------------------------------------------- |
| `+`, `-`, `*`, `/`, `%`                 | `add`, `sub`, `mul`, `div`, `irem`                   |
| `-` before its operand                  | `neg`                                                |
| `!`                                     | `not`                                                |
| `&`, `\|`, `^`, `<<`, `>>`              | `and`, `or`, `xor`, `shl`, `shr`                     |
| `~`                                     | `bitnot`                                             |
| `==`, `!=`, `<`, `<=`, `>`, `>=`        | `cmpEQ`, `cmpNE`, `cmpLT`, `cmpLE`, `cmpGT`, `cmpGE` |
| `+=`, `-=`, `*=`, `/=`, `%=`            | `add`, `sub`, `mul`, `div`, `irem`                   |
| `&=`, `\|=`, `^=`, `<<=`, `>>=`         | `and`, `or`, `xor`, `shl`, `shr`                     |
| `++`, `--`, before or after the operand | `add`, `sub`                                         |

A call of a compound assignment of the core module, such as `+=`, becomes three instructions: a `load` of the place of its first operand, the instruction of its operation on the loaded value and on the second operand, and a `store` of the result to the place.
Lowering computes the second operand before the `load`, so the `load` reads what the computation of the second operand left in the place.
A call of an increment or of a decrement becomes the same three instructions, with the number one of the type of the place as the second operand.
The value of an increment or of a decrement before its operand is the result that the `store` writes, and the value of one after its operand is the value that the `load` reads.
The value of a compile-time constant stands where no code runs, in the module or in the block of a generic, so lowering reports each of these operators there.

An instruction of the IR that works on the elements of vectors takes two vectors, where an operator of the core module can take a vector and a value of the type of its elements.
For such a call, a `MakeVectorFromScalar` instruction first makes a vector of that value, with the type of the other operand.

A call of a constructor that a scalar type of the core module declares converts its one argument to that type, and becomes a cast instruction of the IR.

### Functions of the Byte Address Buffer Types

A function of a byte address buffer type stands for an instruction of the IR as well.
Lowering finds the instruction by the name of the function and the number of its declared parameters, which does not count the instance:

| Function                          | Instruction              | Alignment that the instruction states          |
| --------------------------------- | ------------------------ | ---------------------------------------------- |
| `Load`, `Load2`, `Load3`, `Load4` | `byteAddressBufferLoad`  | Zero                                           |
| `LoadAligned` with one parameter  | `byteAddressBufferLoad`  | The natural alignment of the type of the value |
| `LoadAligned` with two parameters | `byteAddressBufferLoad`  | The last argument of the call                  |
| `Store` with two parameters       | `byteAddressBufferStore` | Zero                                           |
| `Store` with three parameters     | `byteAddressBufferStore` | The last argument of the call                  |
| `StoreAligned`                    | `byteAddressBufferStore` | The natural alignment of the type of the value |

The instruction takes the buffer, then the location as a `UInt`, then the alignment, and then the value when it stores.
The alignment states what the call promises about its location beyond a multiple of 4, which the core module requires of every location, and the alignment zero promises nothing more.
The text of the core module, in `slang-remastered-core-module.cpp`, defines the _natural alignment_ of a type.
Lowering asks for that number with a `getNaturalAlignment` of a poison value of the type, which the peephole pass of the back end, in `slang-ir-peephole.cpp`, replaces by a constant for the target.

The pass that legalizes the two instructions for a target, in `slang-ir-byte-address-legalize.cpp`, checks a location that is an integer literal against the alignment.
Such a location therefore stays an integer literal, of the type `UInt`, and any other location becomes a cast to `UInt`.
The legalization pass also requires an alignment that an argument gives to be an integer literal.
The core module asks for a constant there, which the checker does not check yet, and a constant that is no integer literal lowers to another instruction, so lowering reports an alignment that is no integer literal as not supported.

The only thing that can refer to a function of a byte address buffer type without calling it is a conformance that an extension of the type states, with a requirement that the function satisfies.
Lowering has no IR function for such a function yet, and reports it as not supported.

## Places

An expression that denotes a place lowers to an address or to a value, and the code that lowers a body node that uses the place handles both:

| Place                                      | What it lowers to                                                                                             |
| ------------------------------------------ | ------------------------------------------------------------------------------------------------------------- |
| A local `var`                              | The address of a variable of the function                                                                     |
| A local `let`                              | Its initial value, or poison when it has none                                                                 |
| A parameter of the mode `in`               | The parameter, as a value                                                                                     |
| A parameter of any other mode              | The parameter, as an address                                                                                  |
| A variable with a storage rate             | The IR global variable, as an address                                                                         |
| A program parameter                        | The global parameter, as a value                                                                              |
| A compile-time constant                    | The global constant, as a value, or a `specialize` of the outermost generic around it                         |
| `this` in a function called on an instance | The first parameter: a value, or the address of the place of the instance in a function that changes it       |
| `this` in a constructor                    | The address of the variable that holds the instance                                                           |
| A field of a place with an address         | The address of the field                                                                                      |
| A field of a place that is a value         | The field of the value                                                                                        |
| An element of a place with an address      | The address of the element, which a `getElementPtr` computes from the address of the array and the index      |
| An element of a place that is a value      | The element of the value, which a `getElement` computes from the array and the index                          |
| An element of an `RWStructuredBuffer`      | The address of the element, which an `rwstructuredBufferGetElementPtr` computes from the buffer and the index |
| The element of a parameter group           | The value of the parameter group, as an address                                                               |

A `Member` or an `Element` that is no place is the field or the element of the value that its expression computes: a `get_field` or a `getElement`.
An element of a vector lowers as an element of an array does.
Lowering computes the array of an `Element` before the index, as the source text states them.
A `BufferElement` that is no place is an element of a `StructuredBuffer`, which a `structuredBufferLoad` reads from the buffer and the index.
The IR uses the value of a parameter group as the address of its element, so a `Read` of a `ParameterGroupElement` is a `load` of the parameter group, and the address of a field of the element is a `get_field_addr` of the parameter group.
The address of a part of the element is a pointer with the default access and the default address space, because the type of a parameter group states neither, and as it is in the IR that the legacy front end makes.
The default access allows writing, which the element does not, and the checker has reported each write to a part of the element.
A `Swizzle` is a `swizzle` of the value of its vector and of the positions that its constants state.
A `MakeArray` is a `makeArray` of the values of its elements.
A `MakeVector` is a `makeVector` of the values of its parts, in which a part that is a vector stands for its elements, and a `MakeVectorFromScalar` is the instruction of the same name.

A `Read` of a place with an address is a `load`, and a `Read` of a value is the value.
A `Write` is a `store`, and the checker has shown that its target allows writing, which only a place with an address does.

An argument of a call for a parameter of the mode `out`, `inout` or `ref` is the address of its place.
An argument for a parameter of the mode `borrow` is a value, which lowering stores to a variable of its own, whose address it passes.

## Statements

Each statement adds its instructions to the block that the builder of the code context points at.
A statement that branches or jumps ends that block, and starts the blocks that it needs:

- An `If` ends its block with a conditional branch, has a block for each of its statements, and continues in a block after them.
- A `While` has a block in which the computation of its condition begins, a block for its statement, and a block after the loop.
  A `Continue` jumps to the first, and a `Break` to the last.
  A condition that branches, as one with `&&` does, ends in another block than the one that it begins in, and the loop tests the condition in the block that it ends in.
- A `For` has the blocks of a `While` and a block in which its step begins.
  The end of its statement and a `Continue` jump to that block, and control goes from the end of the step to the block in which the condition begins.
- A `ForIn` has the blocks of a `For`.
  Before the loop, lowering computes the array of the sequence, and creates a variable of the IR that holds the index of the element at hand, which starts at zero.
  The first block tests whether the index is less than the element count of the array, the block of the statement begins with the element at the index, which is the variable of the `ForIn`, and the block of the step adds one to the index.
- A `DoWhile` starts with the block for its statement, and the computation of its condition begins in a block after that one, which a `Continue` jumps to.
  A `Break` jumps to the block after the loop.
  The test has the form of `if (!condition) break;`: it leaves the loop when the condition does not hold, and otherwise goes on in a block that jumps back to the start.
- A `Switch` ends its block with a `switch` instruction, has a block for the statements of each case, and continues in a block after them, which a `Break` jumps to.
  The instruction names the block of a case for each value of the case, the block of the case without a value as its default, and the block after the statement as its default when the `Switch` has no such case.
  Control that reaches the end of the statements of a case jumps to the block after the statement.
  The language does not allow a case whose statements can reach their end, and the checker does not report one yet.
  The instruction compares integers.
  Lowering turns a subject of an enum, generic or not, into the number of its enum case with `CastEnumToInt`, and gives the instruction the number of an enum case where a case of the `Switch` states that enum case as a value.
  For a `Switch` without cases, lowering adds the instructions of the subject and nothing else.
- A `Defer` ends its block with a `defer` instruction, has a block in which its deferred statement begins, and continues in a block after that statement.
  The instruction names those two blocks, and the block at the end of the scope of the `Defer`.
  The pass `lowerDefer` of the IR, in `source/slang/ir-passes/slang-ir-lower-defer.cpp`, finds from that block where control leaves the scope, and copies the deferred statement to each of those places.
  A `BlockStmt` that holds a `Defer` therefore ends with a block of its own, which the end of its statements jumps to.
  A `Defer` that no `BlockStmt` holds is the whole of a part of the statement that holds it, and [the description of body nodes](../front-end/hir/hir.md#bodies) lists those parts.
  The end of its scope is then the block in which control goes on after that part.
- A `Discard` is a `discard` instruction, which does not end its block.
- A statement after a jump can never run.
  Lowering starts a block for it that nothing jumps to.

Control that reaches the end of a function body returns.
In a constructor it returns the instance, as each `Return` of a constructor does.
Lowering reports a `Return` of a constructor that stands after a `Defer` of a scope around it: the pass would run the deferred statement after the `Return` has read the instance, so the constructor would return the instance without what that statement does to it.
In a function that returns a value, the IR marks the end as a missing return, because the checker does not require every path of a function to return.

## Thrown Errors

[A thrown error](../front-end/hir/hir.md#thrown-errors) arises at a `Throw` or at a `Try`, and lowering _sends it on_ from there, which ends the block that the builder points at:

- When a `CatchClause` takes the thrown error, lowering jumps to the block in which the statement of that clause begins.
  The clause is the first clause that takes the thrown error, among the clauses of the innermost `DoCatch` that has such a clause and whose first statement holds the `Throw` or the `Try`.
  The block of a clause with a type has a parameter, which is the variable of the clause, and the jump passes the thrown error to it.
  The block of a clause without a type has no parameter.
- When no clause takes the thrown error, lowering ends the block with a `throw` instruction, with which the function ends.

The nodes that have to do with thrown errors lower as follows:

- A `Throw` computes the thrown error, and sends it on.
- A `Try` lowers its `Call` to a `tryCall` instruction, which ends its block and names two blocks.
  Control goes on in the first when the call returns, and that block takes the result of the call as its parameter.
  Control goes on in the second when the call throws: that block takes the thrown error as its parameter, and lowering sends the thrown error on from it.
- A `DoCatch` becomes loops that each run once, one inside the other: a loop for the whole statement, and inside it a loop for each clause, with the loop of the first clause innermost.
  The first statement of the `DoCatch` is what the innermost loop repeats.
  The block after the loop of a clause is the block of that clause, so a jump to a clause leaves the loop of that clause and every loop inside it.
  Control that reaches the end of the first statement, or the end of the statement of a clause, jumps to the block after the loop of the whole statement, and goes on there.

A `DoCatch` has that form so that each of those jumps leaves a loop, which is a jump that a back end for a target with structured control flow can emit: a jump to a clause leaves the loop of that clause, and a jump past the clauses leaves the loop of the whole statement.
The lowering of the legacy front end gives its `catch` statement the same form.

Lowering adds nothing for the `Defer` statements of a scope that a thrown error leaves.
A jump to a clause and a `throw` instruction leave the scope as a `Break` and a `Return` do, and the pass `lowerDefer` copies the deferred statements to each place where control leaves it.

## Default Values and Conditionals

A `DefaultValue` lowers to the instructions of the default value of its parameter, in the code that holds the call.
The expression of a default value names no parameter, no local variable and no instance, so it means the same wherever the program evaluates it.
The checker makes that so: it looks up the names of a default value from the scope around the callable, and checks the value without an instance.
The expression can name every generic parameter that the callable can name, and the call gives each of them an argument.
Lowering therefore lowers the expression with a generic environment that gives, for each of those parameters, the instruction of its argument: an IR type for a type parameter, the instruction of a compile-time value for a value parameter, and a witness for a witness parameter.
For most callables, the arguments are the generic arguments of the reference to the callable.
A requirement that a call reaches through a witness is the exception: its reference holds no generic argument, and the proposition of the witness states the arguments, which are the generic arguments of its interface and, for the conforming type of the interface, its conforming type.
The witness itself is the argument of the self witness parameter of the interface.
The proposition of a witness that is a conformance requirement through another witness is stated in terms of the parameters of the interface of that conformance requirement, and the other witness gives those parameters their arguments in the same way.
A witness can go through a chain of such witnesses, as the witness of a base of a base of an interface does.
`getEnvironmentAndWitnessAtRequirement` gives the generic environment at a requirement together with the instruction of the witness that the reference goes through, so that lowering computes each witness of a chain once.

A `Conditional` is an expression that branches as [an `If`](#statements) does: it ends its block with a conditional branch, has a block for each of its two values, and continues in a block after them.
Each of the two blocks computes one of the values and writes it to a variable of the function, which the block after them reads.
A `Conditional` of the type `()` has no variable, because neither value holds anything to read.
The value of a compile-time constant stands where no code runs, so lowering reports a `Conditional` there.

## Tests and Tools

`slang-remastered-ir-dump` writes the IR of a source file to standard output, and the diagnostics of the checker and of lowering to standard error:

```bash
./build/remastered/Release/bin/slang-remastered-ir-dump -ir file.slang
```

The tests of lowering are the source files in `../tests/lowering/`.
Each has an _expected file_ beside it, whose name is the name of the source file followed by `.expected-ir`, and which holds what the mode `-ir` writes to standard output for the source file.
The mode `-test-ir` of the tool compares the two for each source file under the paths that it is given, and the CTest test `slang-remastered-lowering-matches-expected-ir` runs it on that directory.
A change that alters the IR of a test on purpose writes the expected file again, with the output of the mode `-ir`.

The mode `-check-ir` lowers every module, among the files that its paths name, that the checker reports no error for, and validates the IR of each with `validateIRModule` when lowering reported no error either.
The CTest test `slang-remastered-lowering-covers-source-files` runs it on every `.slang` file under `tests/` and `source/`.
Most of those files are written in the legacy language and do not check, so the mode writes how many modules it lowered.

No test checks the diagnostics that lowering reports: the test `unsupported.slang` shows only that lowering goes on to the rest of a module after a report.
No test runs a pass of the IR on what lowering emits either, so the tests of `Defer` show the `defer` instructions and their blocks, and not that the pass `lowerDefer` accepts them.
The test of byte address buffers likewise shows the instructions that load and store, and not that the legalization pass accepts their alignments; the CTest test [`slangc-remastered-compiles-core-type-parameters`](../slang-remastered.md#tests) compiles one load and one store to SPIR-V.
The tests of thrown errors likewise show the `tryCall` and `throw` instructions and the loops of a `DoCatch`, and not that a pass or a back end accepts them.
The tests of interfaces and of associated types show the interface types, the witness tables and the `lookupWitness` instructions, and not that the passes that specialize generics accept them.

## Decomposition and Ownership

Beside this document, the directory holds `slang-remastered-lowering.h`, which declares `lowerModule`, and `slang-remastered-lowering.cpp`, which implements it.
`../ir-dump/slang-remastered-ir-dump-main.cpp` is the tool.

Lowering is the build target `slang-remastered-lowering`, and no part of the target of the front end.
It includes the headers of the IR, which belong to the compiler's common objects and bring in the declarations of the AST and of the rest of the compiler, and [the front end may not use those](../front-end/front-end.md#what-the-front-end-may-use).
Its declarations are in the namespace `SlangRemastered`, as those of the front end are.
A file of lowering imports the names of the IR that it uses most with using-declarations at its head, and writes `Slang::` before every other name of `source/slang/`.
It uses the names that the front end imports from `source/core/` and `source/compiler-core/`, such as `String` and `DiagnosticSink`, without a qualifier, as the front end does.
The tool links the common objects, and so does any other binary that links lowering.
