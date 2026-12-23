# The Parser

The parser is the part of the [remastered front end](../front-end.md) that turns the token lists of the source units of a module into [concrete syntax trees](../cst/cst.md).
The chapter on syntactic structure in the specification, [`parsing.md`](../../../../spec/specification/parsing.md), defines the grammar and the rules that are not productions, and this document describes how the code is organized to follow them.
A change to what the parser accepts or reports changes the chapter as well ([Design Principles](../../../../docs/remastered/README.md#design-principles), "Specification with implementation").

## Concepts

The description of the parser uses the following terms, some of which the chapter defines in full:

- A _syntax declaration_ gives a name a meaning in the grammar: it makes an identifier with that name a _keyword_ where the grammar looks for syntax of the _syntax class_ of the declaration.
  The language reserves no word, so an identifier is a keyword only where the parser finds a syntax declaration for it.
- A _syntax-only position_ is a place where the grammar allows syntax of some class and no ordinary name, such as the start of a declaration.
  A _mixed position_ is a place where it allows either, such as the start of a statement or of a term.
- A _region_ is the run of tokens that the parser is parsing a construct from.
  A parsing function takes no token from outside the region.
- The _extent_ of a declaration is the run of its tokens, which a rule of the chapter finds from the brackets, the `;` tokens and the `=` tokens alone.
- A _rejected token_ is a token that no production takes wherever it stands: an invalid token, a closing bracket without a match, a `$`, or a `$$`.

## The Result

`parseModule`, which `slang-remastered-parser.h` declares, is the parser's service for the rest of the front end, and `parseSourceUnit` is the same service for a module of one source unit.
The result has three properties that later phases rely on:

- **The parser accepts every token list.**
  It reports each syntax error to its diagnostic sink and goes on, and the tree that it returns for a source unit covers the token list of that source unit whatever the tokens are.
  [The description of the tree](../cst/cst.md#syntax-errors) says how a tree represents a syntax error.
- **A syntax error costs the construct that it is in.**
  The rest of a declaration scope, of a block, or of a list is parsed as it would be without the error.
- **Each decision at a mixed position is recorded.**
  The parser decides whether an identifier at a mixed position is a keyword from the source text of the module alone.
  A name that the module imports could change such a decision, so the result lists the decisions, as `MixedPositionUse` records, for the phase that resolves names to check.

## The Approach

The parser is a hand-written recursive-descent parser.
The class `Parser` has a function for each nonterminal of the grammar that has a structure of its own, and each such function follows its production field by field.
Four things set the parser apart from a textbook one.

### Regions

The lexer has matched the brackets of a source unit before the parser runs, and the rule for the extent of a declaration reads only tokens that need no parsing.
The parser therefore knows where a bracketed construct ends, and where a declaration ends, before it parses either, and it makes that run of tokens the region for as long as it parses the construct.

A parsing function that reaches the end of its region sees an end-of-source-unit token there, whatever follows, and when a parsing function returns before the end of a region, the parser skips the rest.
A syntax error inside a pair of brackets, or inside a declaration, thus cannot make the parser misread what follows that pair or that declaration, and the parser needs no set of tokens to synchronize on.
Statements are the one construct without an extent that is known beforehand, and a statement that lacks its `;` ends before the first token of the next line.

### Two passes over a declaration scope

A declaration can refer to a declaration that stands after it in the same scope, and a name that a scope declares can keep an identifier from being a keyword.
The parser therefore reads a declaration scope twice.
The first pass divides the tokens of the scope into extents, and reads from the head of each declaration the name that the declaration adds to the scope.
The second pass parses each declaration in full, in its extent as the region.

The first pass creates no node, and it needs only the token list.
`parseModule` runs it over every source unit of a module before it parses any of them, because a name that one source unit declares at module scope is visible in the others.
A statement scope is parsed in one pass, because a name that a statement binds is visible only after that statement.

### Keywords

The parser decides whether an identifier is a keyword by looking for a syntax declaration with the name of the identifier and the syntax class that the grammar allows at that place.
At a syntax-only position, a syntax declaration that it finds decides.
At a mixed position, a declaration of the same name in a scope of the source text around the place hides the syntax declaration, and the identifier is then an ordinary name.
The parser keeps, for each scope that it is inside, the names that the scope declares and that some syntax declaration has, and that is all that it knows about names.

Where the grammar binds a name, an identifier is that name whatever it spells, and the parser looks nothing up: after the keyword of a declaration, in a binding pattern, and before the `:` of a parameter.
The start of a statement is the one exception, where the keyword of a statement comes before a label, so that `default:` is a label of a `switch`.

`slang-remastered-syntax-declaration-defs.lua` is the schema of the syntax declarations: it lists each keyword with its syntax class and with the node class that it selects.
The parser has no other list of keywords, and a parsing function never compares the spelling of an identifier with a string.

### Operators

An operator token has a fixity, which the lexer gave it from the space around it.
The parser reads that fixity and never decides one.
Where the fixity of an operator token does not fit the place of the token, the parser reports the token and goes by its place.

The parser parses infix operators by precedence climbing.
`slang-remastered-operator-defs.lua` is the schema of the operators: it gives each operator kind the fixities that the grammar allows it, the group of its infix form, and the level of each group.
It also states the relation that says which two groups cannot stand together in a term without parentheses.
The parser tests that relation when it makes the node of an infix operator, and it builds the tree that the levels give either way.

## Errors

One error of the source should get one diagnostic.
After the parser reports a syntax error, it is _recovering_ until it takes a token that fits the grammar, and it reports nothing while it is recovering.
An error that leaves no doubt about what the tokens after it are, such as two operators that need parentheses, does not make the parser recover.

The parser skips each rejected token where it finds it, so that no parsing function meets one.
The lexer has reported an invalid token and a closing bracket without a match, and the parser reports a `$` and a `$$`.

The parser reports through the diagnostic structs of the front end, and it uses the diagnostic of the legacy parser wherever the condition is the same one, as [Diagnostics](../front-end.md#diagnostics) describes.
The diagnostics that only this parser reports have the IDs from 20200 on.

## Tests and Tools

The unit tests of the parser are in `../../front-end-unit-test/unit-test-parser.cpp`, among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end).
Most of their checks parse a small text and compare the dump of a part of its tree, or the IDs of the diagnostics, with what the chapter requires, and every check runs the verifier of the tree as well.

`slang-remastered-dump`, whose source is in `../../front-end-dump/`, shows what the parser does with a file:

```bash
./build/remastered/Release/bin/slang-remastered-dump -cst [-every-token] file.slang
./build/remastered/Release/bin/slang-remastered-dump -check-parser tests source
```

The first form writes the dump of the tree of the file to standard output, and then writes the diagnostics to standard error.
The second form parses each file that a path names, and each `.slang` file under a directory that a path names, and runs the verifier on each tree, which exercises the parser's handling of errors on thousands of files that were written in another language.
The CTest test `slang-remastered-parser-covers-source-files` runs the second form on `tests/` and `source/`.

## Decomposition and Ownership

Beside this document, the directory holds the following files:

- `slang-remastered-parser.h` declares `parseModule` and `parseSourceUnit`.
- `slang-remastered-parser-internal.h` declares the class `Parser`, for the four source files that implement it.
- `slang-remastered-parser.cpp` holds the first pass over a declaration scope, what every parsing function uses, and the parsing of a module.
  The comment at its head describes the implementation.
- `slang-remastered-parser-declarations.cpp`, `slang-remastered-parser-terms.cpp` and `slang-remastered-parser-statements.cpp` hold the parsing functions for the three parts of the grammar.
- `slang-remastered-syntax-declaration-defs.lua` is the schema of the syntax declarations, and `slang-remastered-syntax-declarations.h` and `slang-remastered-syntax-declarations.cpp` hold what the build generates from it and the lookup.
- `slang-remastered-operator-defs.lua` is the schema of the operators, and `slang-remastered-operators.h` and `slang-remastered-operators.cpp` hold what the build generates from it.
