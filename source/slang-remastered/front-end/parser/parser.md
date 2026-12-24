# The Parser

The parser is the part of the [remastered front end](../front-end.md) that turns the token lists of the source units of a module into [concrete syntax trees](../cst/cst.md).
The chapter on syntactic structure in the specification, [`parsing.md`](../../../../spec/specification/parsing.md), defines the grammar and the rules that are not productions, and this document describes how the code is organized to follow them.
A change to what the parser accepts or reports changes the chapter as well ([Design Principles](../../../../docs/remastered/README.md#design-principles), "Specification with implementation").

## Concepts

The description of the parser uses the following terms, some of which the chapter defines in full:

- A _production_ is a rule of the grammar of the chapter, which gives a nonterminal its form.
- A _syntax class_ is a set of names that the grammar allows as keywords at the same places, such as the names that can begin a statement.
  The chapter lists the syntax classes.
- A _syntax declaration_ gives a name a meaning in the grammar: it makes an identifier with that name a _keyword_ where the grammar allows a keyword of the syntax class of the declaration.
  The language reserves no word, so an identifier is a keyword only where the parser finds a syntax declaration for it.
- A _syntax-only position_ is a place where the grammar allows syntax of some class and no ordinary name, such as the start of a declaration.
  A _mixed position_ is a place where it allows either, such as the start of a statement or of a term.
- A _region_ is the run of tokens that the parser is parsing a construct from.
  A parsing function takes no token from outside the region.
- The _extent_ of a declaration is the run of its tokens, which a rule of the chapter finds from the brackets, the `;` tokens and the `=` tokens alone.
- A _rejected token_ is a token that no production takes wherever it stands: an invalid token, a closing bracket without a match, a `$`, or a `$$`.

## The Result

`parseModule`, which `slang-remastered-parser.h` declares, is the parser's service for the rest of the front end, and `parseSourceUnit` is the same service for a module of one source unit.
The result has three properties:

- **The parser accepts every token list.**
  It reports syntax errors to its diagnostic sink and goes on, and the tree that it returns for a source unit covers the token list of that source unit whatever the tokens are.
  [The description of the tree](../cst/cst.md#syntax-errors) says how a tree represents a syntax error, and the section "Errors" below says which errors the parser reports.
- **A syntax error between two brackets, or inside a declaration, does not change how the parser reads what follows.**
  The parser reads the tokens after the closing bracket, and the declarations after that declaration, as it would without the error.
  The one error that reaches past its declaration is a missing `;` at the end of one: the extent of such a declaration runs on to the next `;` of its scope, and the parser skips what it cannot parse of that extent.
- **Each decision at a mixed position is recorded.**
  The parser decides whether an identifier at a mixed position is a keyword from the source text of the module alone.
  A name that the module imports could change such a decision, so the result lists the decisions, as `MixedPositionUse` records, and a client that knows the imports can check each decision against them.

## The Approach

The parser is a hand-written recursive-descent parser.
The class `Parser` has a function for each nonterminal of the grammar whose production is more than a token or two, and each such function follows its production field by field.
A function that parses a construct also parses the smallest clauses of the construct, such as a `throws` clause.
Five things set the parser apart from a textbook one.

### Regions

The lexer has matched the brackets of a source unit before the parser runs, and the rule for the extent of a declaration reads only the brackets, the `;` tokens and the `=` tokens, which the parser can find without parsing anything.
The parser therefore knows where a bracketed construct ends, and where a declaration ends, before it parses either, and it makes that run of tokens the region for as long as it parses the construct.

A parsing function that reaches the end of its region sees an end-of-source-unit token there, whatever follows, and when a parsing function returns before the end of a region, the parser skips the rest.
A syntax error inside a pair of brackets, or inside a declaration, thus cannot make the parser misread what follows that pair or that declaration.

Inside a region, the parser finds its place again after an error in one of two ways:

- In a list, it skips the tokens up to the next separator of the list, or up to the end of the region, and goes on with the next item.
- A statement has no extent that is known beforehand.
  When the `;` of a statement does not follow what the parser could parse of the statement, the parser skips the tokens up to the next `;`, which it takes as the `;` of the statement.
  It stops earlier at the first token of a line, and at the keyword of a clause that can follow a statement as a body, which are `else`, `while` and `catch`.
  The statement then ends before that token, without its `;`.

### Two passes over a declaration scope

A declaration can refer to a declaration that stands after it in the same scope, and a name that a scope declares can keep an identifier from being a keyword.
The parser therefore reads a declaration scope twice.
The first pass divides the tokens of the scope into extents, and reads from the head of each declaration the name that the declaration adds to the scope.
The second pass parses each declaration in full, with its extent as the region.

The first pass creates no node, and it needs only the token list.
`parseModule` runs it over every source unit of a module before it parses any of them, because a name that one source unit declares at module scope is visible in the others.
A statement scope is parsed in one pass, because a name that a binding statement binds is visible only after that statement.
A name that a part of a statement binds, as the condition of an `if` does, is visible in the parts of that statement that the chapter names.

### Keywords

The parser decides whether an identifier is a keyword by looking for a syntax declaration with the name of the identifier and the syntax class that the grammar allows at that place.
At a syntax-only position, the identifier is a keyword whenever the parser finds such a syntax declaration.
At a mixed position, a declaration of the same name in a scope of the source text around the place hides the syntax declaration, and the identifier is then an ordinary name.
The parser keeps, for each scope that it is inside, the names that the scope declares and that some syntax declaration has, and that is all that it knows about names.

Where the grammar binds a name or requires one, an identifier is that name whatever it spells, and the parser looks nothing up.
Examples are the name after the keyword of a declaration, a name in a binding pattern, the name before the `:` of a parameter, and the name after a `.`.
The label of a labeled statement is the one exception: it stands at the start of a statement, which is a mixed position, so the parser looks the identifier up before it takes it as a label, and `default:` is a label of a `switch`.

`slang-remastered-syntax-declaration-defs.lua` is the schema of the syntax declarations: it lists each keyword with its syntax class and with the node class of the construct that the keyword begins.
The parser has no other list of keywords, and a parsing function never compares the spelling of an identifier with a string.

### Operators

An operator token has a fixity, which the lexer gave it from the space around it.
The parser reads that fixity and never decides one.
The place of an operator token says which fixity the grammar requires of it: only a prefix operator can stand where an operand begins, and only an infix or a postfix operator can stand after an operand.
Where the fixity of a token is not one that its place allows, and the grammar has an operator with the spelling of the token and a fixity that the place allows, the parser reports the token and goes on as if the token had that fixity.
Where the grammar has no such operator, the parser reports the token and skips it.

The parser parses infix operators by precedence climbing.
`slang-remastered-operator-defs.lua` is the schema of the operators: it gives each operator kind the fixities that the grammar allows it, the group of its infix form, and the level of each group.
It also states which two groups need parentheses between them when an operator of the second follows an operator of the first in a term.
The relation depends on that order: `a & b * c` needs parentheses, and `a * b & c` does not.
The parser tests the relation when it makes the node of an infix operator, and it builds the tree that the levels give either way.

A compound assignment operator, such as `+=`, is an infix operator of the group with the lowest level, and the tree has a node of the class `InfixTerm` for it, as for every other infix operator.
The conditional has a level between that group and the others, so `parseTerm` applies an operator of that group to a conditional term, and gives it a whole term as its right operand.

### Limits on nesting

A recursive-descent parser uses more of the stack for each construct that stands inside another, and so does every function that walks the tree by calling itself.
The parser therefore bounds the depth of the trees that it builds, with two limits that `slang-remastered-parser-internal.h` defines:

- `kMaxNestingDepth` is the greatest number of constructs that nest inside one another: a term inside a term, a statement inside a statement, a declaration inside a declaration, or a pattern inside a pattern.
  A chain that the grammar nests to the right, such as `if` ... `else if` ... or `a ? b : c ? d : e`, nests one level for each link.
- `kMaxHeightOfOperand` is the greatest height of a term to which the parser applies a further infix operator or suffix.
  It bounds a chain such as `a + b + c` or `a.b.c`, which the parser parses in a loop and which makes the tree deeper all the same.

Where a source unit exceeds a limit, the parser reports the diagnostic 20216, skips the rest of the region, and leaves an error node, or the term that it has parsed so far.

## Errors

One error of the source should get one diagnostic.
After the parser reports a syntax error, it is _recovering_, and it records the errors that it finds while it is recovering without reporting them.
A recovery ends in one of two ways:

- The parser takes a token, other than the closing bracket of a region.
  A token that a production takes shows that the parser has found its place in the grammar again.
- The parser begins the next declaration of a declaration scope, or the next accessor of an accessor body.
  The extent of such a construct does not depend on what came before it.

An error that leaves no doubt about what the tokens after it are, such as two operators that need parentheses, does not make the parser recover.

The parser skips each rejected token that it reaches, so that no parsing function takes one.
The functions that look ahead of the next token step over rejected tokens, and so does the first pass over a declaration scope, so a rejected token changes nothing in what the parser makes of the tokens around it.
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
The second form parses each file that a path names, and each `.slang` file under a directory that a path names, and runs the verifier on each tree, which exercises the parser's handling of errors on thousands of files that were written in the legacy language.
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
