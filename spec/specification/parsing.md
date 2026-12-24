Syntactic Structure [CHAPTER.parse]
====================

This chapter describes how the *tokens* of the *source units* of a *module* are matched against the grammar of the language.
It gives the productions of that grammar, and the rules that decide between productions where the productions alone do not.

Issue: Other chapters of this specification have not yet been revised to agree with this chapter.
The chapters on declarations, expressions, statements, attributes, and generics still give an earlier syntax of the language, and where one of them disagrees with this chapter about syntax, this chapter governs.
Most of the rules that restrict which construct may stand where, such as which *modifiers* a declaration may have, belong to those chapters.
This chapter states such a rule only where the productions cannot match the construct anywhere else, as for the declarations at the head of a *source unit* and for the labels of a `switch` statement.

Notation [parse.notation]
--------

The productions of this chapter are written in the notation of [[#intro.grammar.notation]], with the following additions:

- A terminal in backticks, such as `` `;` ``, matches a *token* with that spelling.
- A terminal in backticks that is a word, such as `` `func` ``, matches a *keyword* ([[#parse.keyword]]) with that spelling.
  It does not match an `Identifier` that is not a *keyword* at that place.
- `(X `,`)*` matches zero or more `X`, with a `,` after each but, optionally, the last.
  `(X `,`)+` matches one or more `X` in the same way.

Note: A list that is separated by commas can therefore end with one trailing comma, which never changes what the list means.

The nonterminals `Identifier`, `Literal`, `StringLiteral`, `Operator`, `LanguageDirective` and `EndOfSourceUnit` are those of [[#CHAPTER.lex]].
`InfixOperator`, `PrefixOperator` and `PostfixOperator` each match an `Operator` *token* with that *fixity* ([[#lex.fixity]]) and with one of the spellings that [[#parse.term.operator]] lists for it.

The grammar is **liberal**: a `Declaration` takes every `Modifier`, and a `DeclarationBody` holds every `Declaration`.
A *modifier* or a declaration that stands where another chapter does not allow it is therefore an error of that chapter, and not a syntax error.

Keywords [parse.keyword]
--------

The language reserves no word.
A **syntax declaration** gives a name a meaning in the grammar: it has a name, a **syntax class**, and a production that begins with that name.
A *syntax class* is a set of *syntax declarations* whose productions the grammar allows at the same places.
Each class but `SourceUnitHeader` has the name of a nonterminal, and the grammar allows the productions of the class where that nonterminal can begin.
An `Identifier` is a **keyword** at a place where the grammar allows syntax of some *syntax class*, when a *syntax declaration* of that class has the name of the `Identifier` and no declaration hides it there, as the rest of this section defines.

Note: One name can have *syntax declarations* of several classes.
`case` begins a label of a `switch` statement where a statement can begin, and a declaration of a case where a declaration can begin.

The following table lists every *syntax declaration*.
An implementation must not treat any other `Identifier` as a *keyword*.

| Syntax class | Names |
|---|---|
| `SourceUnitHeader` | `module`, `implementing`, `include`, `import` |
| `Modifier` | `public`, `internal`, `prefix`, `postfix`, `static` |
| `DeclarationCore` | `func`, `entry_point`, `init`, `subscript`, `property`, `let`, `var`, `param`, `struct`, `enum`, `case`, `interface`, `extension`, `typealias`, `associatedtype` |
| `AccessorDeclaration` | `get`, `set`, `ref` |
| `GenericParameter` | `let`, `each` |
| `EffectClause` | `throws` |
| `RequirementClause` | `where` |
| `ElseClause` | `else` |
| `InClause` | `in` |
| `DoWhileClause` | `while` |
| `CatchClause` | `catch` |
| `StatementModifier` | `static` |
| `StatementCore` | `let`, `var`, `if`, `switch`, `case`, `default`, `for`, `while`, `do`, `return`, `break`, `continue`, `discard`, `defer` |
| `Condition` | `let`, `var` |
| `ForInitializer` | `let`, `var` |
| `Term` | `throw`, `expand`, `in`, `out`, `inout`, `ref`, `borrow` |
| `PrefixTerm` | `try`, `each` |
| `PrimaryTerm` | `this`, `true`, `false`, `none`, `nullptr` |

Each place where the grammar allows syntax of a *syntax class* is one of two kinds:

- A **syntax-only position** is a place where the grammar allows syntax of that class and no name that the *module* could declare.
  An `Identifier` there is a *keyword* when a *syntax declaration* of that class has its name.
- A **mixed position** is a place where the grammar also allows an ordinary name.
  An `Identifier` there is a *keyword* when a *syntax declaration* of that class has its name, and no declaration of the source text of the *module* gives that name a meaning that is visible at that place.

The *mixed positions* are the following:

- The start of a statement, for the classes `StatementModifier` and `StatementCore`
- The start of a term, for the classes `Term`, `PrefixTerm` and `PrimaryTerm`, each where the nonterminal that has the name of the class can begin
- The start of a `Condition`, for the class `Condition`
- The start of a `ForInitializer`, for the class `ForInitializer`

Every other place where a production of this chapter has a word in backticks is a *syntax-only position*.

Note: A function named `set` does not keep a `set` accessor from being recognized, because the start of an accessor is a *syntax-only position*.
A parameter named `default` makes `default` an ordinary name in the body of its function, because the start of a statement is a *mixed position*.

For the purposes of this section, the source text of a *module* gives a name a meaning that is visible at a place when one of the following declares that name:

- A declaration that stands directly in a *declaration scope* ([[#parse.scope]]) that encloses the place, wherever in that scope the declaration stands
- A generic parameter of a declaration that encloses the place, when the place is after the generic parameters clause
- A parameter of a function, of an entry point, of a constructor, of an accessor, of a `catch` clause or of a lambda, when the place is in the body of that construct
- A parameter of a subscript, when the place is in the `AccessorBody` of that subscript
- An `EnumCase`, when the place is in the `EnumBody` that holds it
- A `Binding`, when the place is one where the names of that `Binding` are visible, which [[#parse.scope.order]], [[#parse.stmt]], [[#parse.stmt.conditional]] and [[#parse.stmt.loop]] say for the construct that holds the `Binding`
- The `BindingPattern` of a `for` statement, when the place is in the body of that statement

A place where a production has an `Identifier` that the construct declares is not a place where the grammar allows syntax, and an `Identifier` there is a name whatever its spelling.
The same holds for the `Identifier` after a `.`, and for the label of a `break` or a `continue` statement.
The one exception is the label of a `LabeledStatement`, which stands at the start of a statement, and [[#parse.stmt]] says when an `Identifier` there is a *keyword*.

Note: `func if() {}` therefore declares a function named `if`, and `a.else` names a member.

Issue: A name that a *module* imports can also be visible at a *mixed position*, and this chapter does not yet say whether such a name keeps an `Identifier` from being a *keyword*.
The rules of this section decide from the source text of the *module* alone, and the answer to this question can require an implementation to diagnose a decision that an imported name would change.

Scopes [parse.scope]
------

A **declaration scope** is a sequence of *tokens* that the grammar matches as a sequence of declarations.
The *tokens* of a *source unit*, apart from its `LanguageDirective` and its `EndOfSourceUnit` *token*, are a *declaration scope*, and so are the *tokens* between the braces of a `DeclarationBody`.
A **statement scope** is the sequence of *tokens* between the braces of a `BlockStatement` or of the body of a `SwitchStatement`.

### Extent of a Declaration [parse.scope.extent]

The **extent** of a declaration in a *declaration scope* is the sequence of *tokens* that the declaration is matched against.
It begins with the first *token* of the scope that is in the *extent* of no earlier declaration, and it ends with the first of the following *tokens* that is directly in it:

- A `;`
- The `}` that matches a `{` before which no `=` is directly in the *extent*

When neither is found, the *extent* ends with the last *token* of the scope.
A *token* is directly in an *extent* when it is not between an *opening bracket* of that *extent* and the bracket that *matches* it ([[#lex.bracket.match]]).

Note: After an `=`, braces belong to the initial value, and the declaration runs on to its `;`.
An `=` inside a generic parameters clause or a parameters clause is between brackets, so it does not have this effect.

An implementation must match each declaration of a *declaration scope* against its *extent*, and must diagnose an *extent* that the production for a declaration does not match.
A syntax error in one declaration must not change the *extents* of the declarations around it.

### Order [parse.scope.order]

The declarations of a *declaration scope* can refer to one another whatever their order.
For the purposes of [[#parse.keyword]], a declaration that stands directly in a *declaration scope* declares its name in the whole of that scope.
A declaration that stands directly in the scope of a *source unit* also declares its name in the scopes of the other *source units* of the same *module*.

The name that a declaration declares follows from its *keyword*:

| Keyword | Name |
|---|---|
| `func`, `entry_point` | The `Identifier` after the *keyword*. A function whose name is an `Operator` declares no name that an `Identifier` can match. |
| `struct`, `enum`, `interface`, `typealias`, `associatedtype`, `property`, `let`, `var`, `param`, `case` | The `Identifier` after the *keyword* |
| `init`, `subscript`, `extension`, and the *keywords* of the class `SourceUnitHeader` | None |

Note: An implementation can therefore find the names of a *declaration scope* from the *extents* of its declarations and from the first *tokens* of each, before it matches any declaration in full.

The statements of a *statement scope* are matched in order.
A name that a statement binds is visible from the end of that statement to the end of the *statement scope*.

Source Units [parse.source-unit]
------------

```.syntax
SourceUnit :
    LanguageDirective? ModuleHeader? IncludeDeclaration* ImportDeclaration* Declaration* EndOfSourceUnit
    ;

ModuleHeader :
    Modifier* ModuleDeclarationCore
    | Modifier* ImplementingDeclarationCore
    ;

IncludeDeclaration :
    Modifier* IncludeDeclarationCore
    ;

ImportDeclaration :
    Modifier* ImportDeclarationCore
    ;

ModuleDeclarationCore :
    `module` Identifier `;`
    ;

ImplementingDeclarationCore :
    `implementing` ModuleReference `;`
    ;

IncludeDeclarationCore :
    `include` ModuleReference `;`
    ;

ImportDeclarationCore :
    `import` ModuleReference `;`
    ;

ModuleReference :
    (Identifier `.`)* Identifier
    | StringLiteral
    ;
```

The `ModuleHeader`, the `IncludeDeclaration`s and the `ImportDeclaration`s of a *source unit* are its **header declarations**, and they make up the head of the *source unit*.
The four *keywords* that begin them have the *syntax class* `SourceUnitHeader`.

A *header declaration* stands where `SourceUnit` has it.
It is an error for a declaration that begins with one of the four *keywords* to stand anywhere else: after a declaration that the production places after it, after another `ModuleHeader`, or in a `DeclarationBody`.
An implementation must diagnose such a declaration, and must otherwise treat it as if it stood where `SourceUnit` has it.

Modifiers and Attributes [parse.modifier]
------------------------

```.syntax
Modifier :
    Attribute
    | RateModifier
    | VisibilityModifier
    | FixityModifier
    | StaticModifier
    ;

Attribute :
    `[` AttributeName AttributeArgumentsClause? `]`
    ;

AttributeName :
    (Identifier `.`)* Identifier
    ;

AttributeArgumentsClause :
    `(` Arguments `)`
    ;

Arguments :
    (Argument `,`)*
    ;

Argument :
    PositionalArgument
    ;

PositionalArgument :
    Term
    ;

RateModifier :
    `@` Identifier
    ;

VisibilityModifier :
    `public`
    | `internal`
    ;

FixityModifier :
    `prefix`
    | `postfix`
    ;

StaticModifier :
    `static`
    ;
```

A **modifier** has one of three forms:

- An attribute, which stands between square brackets
- A rate modifier, which begins with `@`
- A *keyword* of the *syntax class* `Modifier`

A pair of square brackets holds one attribute.

The `@` of a `RateModifier` must not be *followed by space* ([[#lex.spacing]]).

Note: Every list of arguments in the grammar is a list of `Argument`, so that a form of argument other than a term can be added to all of them.

Declarations [parse.decl]
------------

```.syntax
Declaration :
    Modifier* DeclarationCore
    ;

DeclarationCore :
    FunctionDeclaration
    | EntryPointDeclaration
    | ConstructorDeclaration
    | SubscriptDeclaration
    | PropertyDeclaration
    | VariableDeclaration
    | ProgramParameterDeclaration
    | StructDeclaration
    | EnumDeclaration
    | EnumCaseDeclaration
    | InterfaceDeclaration
    | ExtensionDeclaration
    | TypeAliasDeclaration
    | AssociatedTypeDeclaration
    ;

DeclarationBody :
    `{` Declaration* `}`
    ;
```

A declaration begins with its *modifiers*, and then with a *keyword* of the *syntax class* `DeclarationCore`, which selects the alternative of `DeclarationCore`.
The start of a declaration is a *syntax-only position*.

A `;` that stands where a declaration can begin ends no declaration, and is an error.

Note: A declaration that ends with a `}` takes no `;` after it.

### Functions [parse.decl.func]

```.syntax
FunctionDeclaration :
    `func` FunctionName FunctionSignature FunctionBody
    ;

EntryPointDeclaration :
    `entry_point` FunctionName FunctionSignature FunctionBody
    ;

FunctionName :
    Identifier
    | Operator
    ;

FunctionSignature :
    GenericParametersClause? ParametersClause EffectClause* ResultTypeClause? RequirementClause*
    ;

ParametersClause :
    `(` Parameters `)`
    ;

Parameters :
    (ParameterDeclaration `,`)*
    ;

ParameterDeclaration :
    ParameterModifier* ParameterNames TypeAscriptionClause DefaultValueClause?
    ;

ParameterModifier :
    Attribute
    | RateModifier
    ;

ParameterNames :
    Identifier
    | Identifier Identifier
    ;

DefaultValueClause :
    `=` Expression
    ;

EffectClause :
    ThrowsClause
    ;

ThrowsClause :
    `throws` PrefixTerm
    ;

ResultTypeClause :
    `->` Type
    ;

RequirementClause :
    WhereClause
    ;

FunctionBody :
    BlockStatement
    | `;`
    ;
```

An `Operator` *token* is a `FunctionName` whatever its *fixity*.

The `ParameterNames` of a parameter are one `Identifier`, which is the name of the parameter, or two, of which the first is its external label and the second is its name.
Each is a name whatever its spelling.

Note: The type after `throws` is a `PrefixTerm`, so that the `->` after it begins the `ResultTypeClause`.

### Variables [parse.decl.var]

```.syntax
VariableDeclaration :
    VariableKeyword Identifier TypeAscriptionClause? InitialValueClause? `;`
    ;

VariableKeyword :
    `let`
    | `var`
    ;

ProgramParameterDeclaration :
    `param` Identifier TypeAscriptionClause? InitialValueClause? `;`
    ;

TypeAscriptionClause :
    `:` Type
    ;

InitialValueClause :
    `=` Expression
    ;
```

Note: A `VariableDeclaration` declares one name. A `let` or a `var` in a *statement scope* is a `BindingStatement` ([[#parse.stmt.binding]]), which takes a pattern.

### Types [parse.decl.type]

```.syntax
StructDeclaration :
    `struct` Identifier GenericParametersClause? BasesClause? RequirementClause* DeclarationBody
    ;

InterfaceDeclaration :
    `interface` Identifier GenericParametersClause? BasesClause? RequirementClause* DeclarationBody
    ;

ExtensionDeclaration :
    `extension` GenericParametersClause? Type BasesClause? RequirementClause* DeclarationBody
    ;

TypeAliasDeclaration :
    `typealias` Identifier GenericParametersClause? RequirementClause* `=` Type `;`
    ;

AssociatedTypeDeclaration :
    `associatedtype` Identifier BasesClause? RequirementClause* `;`
    ;

BasesClause :
    `:` Bases
    ;

Bases :
    (Type `,`)+
    ;
```

### Enumerations [parse.decl.enum]

```.syntax
EnumDeclaration :
    `enum` Identifier GenericParametersClause? BasesClause? RequirementClause* EnumBody
    ;

EnumBody :
    `{` EnumCases `}`
    | DeclarationBody
    ;

EnumCases :
    (EnumCase `,`)+
    ;

EnumCase :
    Attribute* Identifier InitialValueClause?
    ;

EnumCaseDeclaration :
    `case` Identifier InitialValueClause? `;`
    ;
```

The *tokens* at the start of an `EnumBody` select its alternative.
When the *tokens* after the `{`, and after any `Attribute` that directly follows it, are an `Identifier` and then a `,`, an `=` or the `}` of the body, the body is a list of `EnumCase`.
Every other body, an empty one included, is a `DeclarationBody`.

Note: `enum Color { red, green = 2, blue }` is a list of cases, and `enum Color { case red; case green = 2; case blue; }` is a `DeclarationBody`.

It is an error for a declaration to stand in a list of `EnumCase`, and for an `EnumCase` to stand in a `DeclarationBody`.

### Constructors, Subscripts and Properties [parse.decl.accessor]

```.syntax
ConstructorDeclaration :
    `init` FunctionSignature FunctionBody
    ;

SubscriptDeclaration :
    `subscript` FunctionSignature AccessorBody
    ;

PropertyDeclaration :
    `property` Identifier TypeAscriptionClause AccessorBody
    ;

AccessorBody :
    `{` AccessorDeclaration+ `}`
    ;

AccessorDeclaration :
    Modifier* AccessorKeyword ParametersClause? FunctionBody
    ;

AccessorKeyword :
    `get`
    | `set`
    | `ref`
    ;
```

### Generic Parameters [parse.decl.generic]

```.syntax
GenericParametersClause :
    `<` GenericParameters `>`
    ;

GenericParameters :
    (GenericParameter `,`)+
    ;

GenericParameter :
    GenericValueParameter
    | GenericPackParameter
    | GenericTypeParameter
    ;

GenericValueParameter :
    `let` Identifier TypeAscriptionClause DefaultValueClause?
    ;

GenericPackParameter :
    `each` Identifier TypeAscriptionClause?
    ;

GenericTypeParameter :
    Identifier TypeAscriptionClause? DefaultValueClause?
    ;
```

The `<` and the `>` of a `GenericParametersClause` are *angle brackets* ([[#lex.bracket.angle]]).
The `<` must not be *preceded by space* ([[#lex.spacing]]), unless the clause follows a `FunctionName` that is an `Operator`.

Note: A `<` that directly follows an `Operator` can be lexed as part of that *token*, as the second `<` of `func <<T>(left : T, right : T)` is.
The clause of an operator function is therefore written after a space, as in `func < <T>(left : T, right : T)`.

An `Identifier` at the start of a `GenericParameter` that is followed by a `,`, by a `:`, or by the `>` of the clause is the name of a `GenericTypeParameter`, whatever its spelling.
Any other `Identifier` there is a *keyword* when a *syntax declaration* of the class `GenericParameter` has its name, and is otherwise the name of a `GenericTypeParameter`.

### Where Clauses [parse.decl.where]

```.syntax
WhereClause :
    `where` Proposition
    ;

Proposition :
    ConformanceProposition
    | ExpressionProposition
    ;

ConformanceProposition :
    PrefixTerm `:` Type
    ;

ExpressionProposition :
    InfixTerm
    ;
```

A `Proposition` begins with a `PrefixTerm`.
When a `:` follows that `PrefixTerm`, the `Proposition` is a `ConformanceProposition`.
Otherwise it is an `ExpressionProposition`, of which that `PrefixTerm` is the first operand.

Note: The equality of two types, as in `where T.Element == int`, is an `ExpressionProposition` whose operator is `==`.

Terms [parse.term]
-----

Types and expressions share one grammar.
A **term** is a construct that can stand where a type or a value is expected, and whether a *term* denotes a type, a value, a function or a generic is not a matter of syntax.

```.syntax
Type :
    Term
    ;

Expression :
    Term
    ;
```

Note: A production of this chapter uses `Type` where a type is expected, `Expression` where a value is expected, and `Term` where either can stand. The three match the same sequences of *tokens*.

```.syntax
Term :
    ConditionalTerm
    | ConditionalTerm CompoundAssignmentOperator Term
    | FunctionTypeTerm
    | LambdaTerm
    | ParameterPassingMode Term
    | `throw` Expression
    | `expand` Term
    ;

ConditionalTerm :
    InfixTerm
    | InfixTerm `?` Term `:` ConditionalTerm
    ;

InfixTerm :
    PrefixTerm
    | InfixTerm InfixOperator InfixTerm
    ;

PrefixTerm :
    PostfixTerm
    | PrefixOperator PrefixTerm
    | `try` PrefixTerm
    | `each` PrefixTerm
    ;

PostfixTerm :
    PrimaryTerm
    | PostfixTerm PostfixOperator
    | PostfixTerm `.` Identifier GenericArgumentsClause?
    | PostfixTerm CallArgumentsClause
    | PostfixTerm SubscriptArgumentsClause
    ;

CallArgumentsClause :
    `(` Arguments `)`
    ;

SubscriptArgumentsClause :
    `[` Arguments `]`
    ;

PrimaryTerm :
    Literal
    | Identifier GenericArgumentsClause?
    | `this`
    | `true`
    | `false`
    | `none`
    | `nullptr`
    | ParenthesizedTerm
    | TupleTerm
    ;

ParenthesizedTerm :
    `(` Term `)`
    ;

GenericArgumentsClause :
    `<` Arguments `>`
    ;
```

The `<` and the `>` of a `GenericArgumentsClause` are *angle brackets*, and the `<` must not be *preceded by space*.

It is an error for the *token* `_` to stand where a `Term` is expected.
It is an error for a `.` to be followed by a `NumericLiteral`.

Note: Access to an element of a tuple by its position, as in `t.0`, is reserved.

### Operators [parse.term.operator]

A `PrefixOperator` has one of the spellings `-`, `+`, `!`, `~`, `++`, `--`, `*` and `&`.
A `PostfixOperator` has one of the spellings `++`, `--` and `*`.

An `InfixOperator` or a `CompoundAssignmentOperator` has one of the spellings of the following table, which gives each spelling a **precedence level** and a **group**:

| Level | Group | Spellings |
|---|---|---|
| 0 | Compound assignment | `+=` `-=` `*=` `/=` `%=` `&=` `\|=` `^=` `<<=` `>>=` |
| 2 | Logical or | `\|\|` |
| 3 | Logical and | `&&` |
| 4 | Bitwise or | `\|` |
| 5 | Bitwise exclusive or | `^` |
| 6 | Bitwise and | `&` |
| 7 | Equality | `==` `!=` |
| 8 | Relational | `<` `<=` `>` `>=` |
| 9 | Shift | `<<` `>>` |
| 10 | Additive | `+` `-` |
| 11 | Multiplicative | `*` `/` `%` |

A `CompoundAssignmentOperator` has a spelling of level 0, and an `InfixOperator` has a spelling of another level.
A `CompoundAssignmentOperator` is an infix operator like any `InfixOperator`.
The grammar names it apart because the conditional, which has level 1 and is of no *group*, stands between level 0 and the other levels.

The production `InfixTerm InfixOperator InfixTerm` is ambiguous, and the *precedence levels* resolve it: an operator of a higher level binds more tightly than an operator of a lower level, and the operators of one level associate to the left.
The productions for `ConditionalTerm` and `Term` make the conditional and a `CompoundAssignmentOperator` associate to the right.

Note: `a + b * c` is matched as `a + (b * c)`, and `a - b - c` as `(a - b) - c`.
`a += b += c` is matched as `a += (b += c)`.

Note: `=` is not an operator. It stands only in an `Assignment`, an `InitialValueClause`, a `DefaultValueClause` and a `TypeAliasDeclaration`.
The language has no comma operator.

The place of an `Operator` *token* decides which *fixities* the grammar allows it.
Where an operand begins, the grammar allows only a prefix operator.
After an operand, it allows an infix operator and a postfix operator.

It is an error for an `Operator` *token* to stand where the grammar allows no operator of its *fixity*.
An implementation must diagnose such a *token*.
When the *token* has one of the spellings of an operator of a *fixity* that its place allows, the implementation must go on as if the *token* had that *fixity*.
After an operand, a *token* that has a spelling of an `InfixOperator` or of a `CompoundAssignmentOperator` is then an infix operator, and any other *token* that has a spelling of a `PostfixOperator` is a postfix operator.

Note: In `a -b`, the `-` is a prefix operator by the space around it, and it stands where only an infix or a postfix operator can, so it is taken as an infix operator.
In `a ++;`, the `++` is an infix operator by the space around it, and no `InfixOperator` has that spelling, so it is taken as a postfix operator.

#### Mixing Operators [parse.term.operator.mix]

Programming languages do not agree on the *precedence levels* of every pair of operators.
In a term of the form `a P b Q c`, where no parentheses stand around `a P b` or around `b Q c`, the `InfixOperator` `P` is the first operator and `Q` is the second.
It is an error for the following table to have a mark in the row of the *group* of the first operator and the column of the *group* of the second.

The table has a mark for two *groups* exactly when at least two of the languages C, Swift and Rust match `a P b Q c` differently from one another, or one of them rejects it.
The table is therefore not symmetric.

| First / second | `* / %` | `+ -` | `<< >>` | `< <= > >=` | `== !=` | `&` | `^` | `\|` | `&&` | `\|\|` |
|---|---|---|---|---|---|---|---|---|---|---|
| `* / %` | | | X | | | | | | | |
| `+ -` | | | X | | | X | | | | |
| `<< >>` | X | X | X | | | | | | | |
| `< <= > >=` | | | | X | X | X | X | X | | |
| `== !=` | | | | X | X | X | X | X | | |
| `&` | X | X | | X | X | | | | | |
| `^` | | X | | X | X | | | | | |
| `\|` | | X | | X | X | | X | | | |
| `&&` | | | | | | | | | | |
| `\|\|` | | | | | | | | | | |

Note: `a & b == c`, `a < b < c` and `a << b << c` are errors.
`a * b & c` is not an error, and `a & b * c` is.

An implementation must diagnose such a term, and must otherwise treat it as the *precedence levels* give it.

### Conditionals [parse.term.conditional]

A `?` after an `InfixTerm` begins the second alternative of `ConditionalTerm` when a *token* that can begin a `Term` follows it.
It is an error for any other `?` to follow a *term*.

Note: A `?` that follows a *term* and begins no conditional, as in `int?`, is reserved.

It is an error for a `ConditionalTerm` of the second alternative to be the left operand of a `CompoundAssignmentOperator`, or the first `Expression` of an `Assignment` ([[#parse.stmt.assign]]), unless it stands in parentheses.

Note: The productions match `a ? b : c += d` as `(a ? b : c) += d`, where C++ matches it as `a ? b : (c += d)`.

### Tuples [parse.term.tuple]

```.syntax
TupleTerm :
    `(` `)`
    | `(` Term `,` (Term `,`)+ `)`
    ;
```

Note: `()` is the empty tuple, `(a)` is a `ParenthesizedTerm`, and `(a, b)` and `(a, b,)` are the same tuple of two elements.

It is an error for a `Term` to be a pair of parentheses that holds one `Term` and a `,`, as `(a,)` is.

Note: The rule does not concern a list between parentheses, such as the arguments of `f(a,)`.

### Function Types [parse.term.function-type]

```.syntax
FunctionTypeTerm :
    FunctionTypeDomain EffectClause* `->` Type
    ;

FunctionTypeDomain :
    ParameterTypesClause
    | InfixTerm
    ;

ParameterTypesClause :
    `(` ParameterTypes `)`
    ;

ParameterTypes :
    (Type `,`)*
    ;

ParameterPassingMode :
    `in`
    | `out`
    | `inout`
    | `ref`
    | `borrow`
    ;
```

Where a `Term` is expected and the next *token* is a `(`, the *token* after the `)` that *matches* it decides between three alternatives:

- When that *token* is `=>`, the `Term` is a `LambdaTerm`.
- When that *token* is `->`, or a *keyword* of the *syntax class* `EffectClause`, the `Term` is a `FunctionTypeTerm` whose `FunctionTypeDomain` is the `ParameterTypesClause` in those parentheses.
- Otherwise the `Term` begins with an `InfixTerm`.

When a `->`, or a *keyword* of the *syntax class* `EffectClause`, follows the `InfixTerm` at the start of a `Term`, that `InfixTerm` is the `FunctionTypeDomain` of a `FunctionTypeTerm`.

Note: `(A, B) -> C` takes two parameters, `((A, B)) -> C` takes one tuple, and `(A) -> C` and `A -> C` are the same type.
The `->` associates to the right, so `A -> B -> C` is the type of a function that returns a function.

Note: A `ParameterPassingMode` takes the whole `Term` to its right: in `out (A) -> B` the passing mode `out` applies to the whole function type, and in `(out A) -> B` it applies to the type of the parameter.

### Lambdas [parse.term.lambda]

```.syntax
LambdaTerm :
    LambdaParametersClause `=>` LambdaBody
    ;

LambdaParametersClause :
    `(` LambdaParameters `)`
    ;

LambdaParameters :
    (LambdaParameter `,`)*
    ;

LambdaParameter :
    Identifier TypeAscriptionClause?
    ;

LambdaBody :
    BlockStatement
    | Expression
    ;
```

A `LambdaBody` that begins with a `{` is a `BlockStatement`.

Statements [parse.stmt]
----------

```.syntax
Statement :
    StatementModifier* StatementCore
    ;

StatementModifier :
    Attribute
    | RateModifier
    | StaticModifier
    ;

StatementCore :
    BlockStatement
    | BindingStatement
    | IfStatement
    | SwitchStatement
    | ForStatement
    | WhileStatement
    | DoWhileStatement
    | DoCatchStatement
    | ReturnStatement
    | BreakStatement
    | ContinueStatement
    | DiscardStatement
    | DeferStatement
    | LabeledStatement
    | AssignmentStatement
    | ExpressionStatement
    ;

BlockStatement :
    `{` Statement* `}`
    ;

SubStatement :
    Statement
    ;
```

A statement begins with its `StatementModifier`s.
The *token* after them selects the alternative of `StatementCore`, by the first of the following rules that applies:

1. A `{` begins a `BlockStatement`.
2. A *keyword* of the *syntax class* `StatementCore` begins the statement that its *syntax declaration* gives.
3. An `Identifier` that is followed by a `:` begins a `LabeledStatement`.
4. Any other *token* begins a `Term`. When an `=` follows that `Term`, the statement is an `AssignmentStatement`, and otherwise it is an `ExpressionStatement`.

Note: The second rule applies before the third so that `default:` is a label of a `switch` statement.
The label of a `LabeledStatement` is the one `Identifier` that a construct declares and that can be a *keyword* instead.

A `;` that stands where a statement can begin ends no statement, and is an error.

Note: A statement that does nothing is written `{}`.

A *statement scope* holds no declaration.
A `SubStatement` is the body of another statement, and a name that a `SubStatement` binds is not visible after it.

### Bindings and Patterns [parse.stmt.binding]

```.syntax
BindingStatement :
    Binding `;`
    ;

Binding :
    VariableKeyword BindingPattern InitialValueClause?
    ;

BindingPattern :
    BindingName TypeAscriptionClause?
    | TupleBindingPattern
    ;

TupleBindingPattern :
    `(` BindingPattern `,` (BindingPattern `,`)+ `)`
    ;

BindingName :
    Identifier
    | `_`
    ;

MatchingPattern :
    `_`
    | Expression
    ;
```

A **binding pattern** stands where a value is known to be present, and binds zero or more names to parts of it.
A **matching pattern** stands where a value is tested against it.

A `MatchingPattern` is the *token* `_` when that *token* is followed by the `:` of its `CaseLabel`, and is otherwise an `Expression`.

It is an error for a pair of parentheses in a `BindingPattern` to hold one `BindingPattern`, with or without a `,` after it, as in `let (x) = e;`.

Note: A `TupleBindingPattern` has two or more elements, and a `BindingPattern` that is no tuple takes no parentheses.

### Assignments and Expression Statements [parse.stmt.assign]

```.syntax
AssignmentStatement :
    Assignment `;`
    ;

Assignment :
    Expression `=` Expression
    ;

ExpressionStatement :
    Expression `;`
    ;
```

An assignment is a statement, and no part of an expression.
It is an error for an `=` to directly follow an `Expression`, other than the first `Expression` of an `Assignment` and the `Expression` of a `Proposition`.
An implementation should diagnose such an `=` as an assignment that stands where only an expression can.

Note: `a = b = c;` and `if (a = b)` are errors.
The `=` of `let x : Int = 1;` follows a `Type`, and the rule does not concern it.
`a += 1;` is an `ExpressionStatement`, because `+=` is an operator.

### Conditional Statements [parse.stmt.conditional]

```.syntax
IfStatement :
    `if` ConditionClause SubStatement ElseClause?
    ;

ConditionClause :
    `(` Condition `)`
    ;

Condition :
    Expression
    | OptionalBindingCondition
    ;

OptionalBindingCondition :
    Binding
    ;

ElseClause :
    `else` SubStatement
    ;

SwitchStatement :
    `switch` `(` Expression `)` `{` SwitchCase* `}`
    ;

SwitchCase :
    SwitchLabel+ Statement*
    ;

SwitchLabel :
    CaseLabel
    | DefaultLabel
    ;

CaseLabel :
    `case` MatchingPattern `:`
    ;

DefaultLabel :
    `default` `:`
    ;
```

An `ElseClause` belongs to the nearest `IfStatement` that can take it.
A name that the `Condition` of an `IfStatement` binds is visible in the `SubStatement` of that statement, and not in its `ElseClause`.

The *keywords* `case` and `default` begin a `SwitchLabel` only where a statement can begin directly in the body of a `SwitchStatement`.
It is an error for either to begin a statement anywhere else.

### Loops [parse.stmt.loop]

```.syntax
ForStatement :
    `for` `(` ForInitializer? `;` Expression? `;` ForStep? `)` SubStatement
    | `for` `(` BindingPattern InClause `)` SubStatement
    ;

ForInitializer :
    Binding
    | ForAction
    ;

ForStep :
    ForAction
    ;

ForAction :
    Assignment
    | Expression
    ;

InClause :
    `in` Expression
    ;

WhileStatement :
    `while` ConditionClause SubStatement
    ;

DoWhileStatement :
    `do` SubStatement DoWhileClause
    ;

DoWhileClause :
    `while` `(` Expression `)` `;`
    ;
```

A `ForStatement` has its first alternative when a `;` stands directly between its parentheses, and its second alternative otherwise.

A name that the `Condition` of a `WhileStatement` binds is visible in the `SubStatement` of that statement.
A name that the `ForInitializer` of a `ForStatement` binds is visible in the rest of that statement.
The names of the `BindingPattern` of a `ForStatement` are visible in its `SubStatement`.

It is an error for a `let` or a `var` to stand before the `BindingPattern` of a `ForStatement`.

Note: `for (let in xs)` binds a variable named `let`, because an `Identifier` that a construct declares is a name whatever its spelling.

### Errors and Deferred Statements [parse.stmt.error]

```.syntax
DoCatchStatement :
    `do` SubStatement CatchClause+
    ;

CatchClause :
    `catch` ParametersClause? SubStatement
    ;

DeferStatement :
    `defer` SubStatement
    ;
```

After the `SubStatement` of a statement that begins with `do`, a *keyword* of the *syntax class* `CatchClause` makes the statement a `DoCatchStatement`, and a *keyword* of the *syntax class* `DoWhileClause` makes it a `DoWhileStatement`.

A `(` after `catch` begins the `ParametersClause` of the `CatchClause`.

Note: A `CatchClause` without parameters whose `SubStatement` would begin with a `(` therefore needs braces.

### Jumps and Labels [parse.stmt.jump]

```.syntax
ReturnStatement :
    `return` Expression? `;`
    ;

BreakStatement :
    `break` Identifier? `;`
    ;

ContinueStatement :
    `continue` Identifier? `;`
    ;

DiscardStatement :
    `discard` `;`
    ;

LabeledStatement :
    Identifier `:` Statement
    ;
```

The `Statement` of a `LabeledStatement` is a statement of the *statement scope* that the `LabeledStatement` stands in.

Syntax Errors [parse.error]
-------------

An implementation must diagnose a *source unit* that `SourceUnit` does not match, and must diagnose each condition that this chapter calls an error.

It is an error for one of the following *tokens* to stand anywhere in a *source unit*, because no production matches it:

- An *invalid token* ([[#lex.token]])
- A *closing bracket* that *matches* no *opening bracket*
- A `$` or a `$$`

Note: [[#CHAPTER.lex]] requires a diagnostic for the first two.

An implementation should go on after a syntax error, so that it can diagnose the errors of the rest of the *source unit*, and should report one diagnostic for one error.

An implementation can limit how deeply the constructs of a *source unit* nest inside one another, and how many operators are applied one after another to one operand.
It must diagnose a *source unit* that exceeds such a limit.
