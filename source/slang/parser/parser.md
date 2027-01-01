# The Parser

The parser constructs declarations, statements, and expressions from a stream of preprocessed tokens.
It also parses deferred bodies when semantic checking requests them and sets up the callbacks used to recognize syntax declarations.

The [parsing design](../../../docs/design/parsing.md) explains the parsing approach in more detail.

## Concepts

A _syntax declaration_ associates a name with a parsing callback, allowing the parser to look up syntax in a scope.
A _deferred body_ is a statement body whose tokens have been retained for parsing during semantic checking.
The parser constructs the [AST](../ast/ast.md), which also represents the program after checking.

## Forms of the Remastered Language

The [remastered front end](../../slang-remastered/front-end/front-end.md) accepts a language that writes some declarations differently from the language of this parser.
The parser accepts the forms below as well, so that one source file, such as a test, can be compiled by either front end.
It reads each form as the legacy form of the same meaning, so the rest of the legacy front end sees only syntax that it already knows.

| Form                                                                          | Read as                                                                       |
| ----------------------------------------------------------------------------- | ----------------------------------------------------------------------------- |
| `entry_point main(...)`                                                       | `func main(...)`                                                              |
| `param scale : float;`                                                        | `uniform var scale : float;`                                                  |
| A rate before a variable: `@Compile`, `@Link`, `@Strand`, `@Group`, `@Global` | `static const`, `static const`, `static`, `groupshared`, `__global`           |
| `@Uniform` before a parameter, and `@Specialize` before a `param`             | `uniform`, and the attribute `[SpecializationConstant]`                       |
| `[SystemValue("Target", 1)]`                                                  | The semantic `SV_Target1`                                                     |
| `[InterpolationMode("noperspective")]`                                        | The modifier keyword of that name                                             |
| A passing mode after the colon of a parameter, as in `quotient : out int`     | The mode before the name; `ref` and `borrow` stand for `__ref` and `__borrow` |
| A parameter of the form `name : Type` whose name is also a modifier keyword   | A parameter of that name                                                      |
| `init(first : int, second : int)`                                             | `__init(int first, int second)`                                               |
| `subscript(index : int) -> float`                                             | `__subscript(int index) -> float`                                             |
| `include "part";`                                                             | `__include "part";`                                                           |
| `public import helper;`                                                       | `__exported import helper;`                                                   |
| A `.` between the parts of the name of an attribute, as in `[vk.binding(0)]`  | `::` between the parts, as in `[vk::binding(0)]`                              |
| `func +(left : T, right : T) -> T`                                            | `T operator+(T left, T right)`                                                |
| `prefix` and `postfix` before a function that defines a unary operator        | `__prefix` and `__postfix`                                                    |

The parser applies none of the rules of the remastered language about where a form may be written.

## Dependencies

- `source/compiler-core/` provides token streams, token reading, source locations, and lexing utilities.
- [AST](../ast/ast.md) provides the objects and builders used to construct the parsed program.
- [Semantic checking](../semantic-checking/semantic-checking.md) provides lookup and semantic context used by context-sensitive parsing.
- [Emission](../emission/emission.md) currently supplies the helper header through which the parser includes SPIR-V definitions for inline assembly.
- Compiler requests, language modes, and diagnostics in the parent directory supply the surrounding compilation state and error reporting.

## Decomposition and Ownership

`slang-parser.h` declares the parsing entry points, and `slang-parser.cpp` implements the recursive descent parser and syntax callbacks.
The implementation remains in one file; the directory identifies a concern that can be decomposed further when that work is warranted.

Preprocessing belongs to the [preprocessor](../preprocessor/preprocessor.md), and tokenization belongs to `source/compiler-core/`.
Parsing is not independent of checking: the parser uses semantic lookup, and checking calls `parseUnparsedStmt` to parse deferred bodies with the appropriate scopes and semantic context.
This directory boundary preserves that interaction.
