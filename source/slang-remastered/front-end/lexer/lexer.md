# The Lexer

The lexer is the part of the [remastered front end](../front-end.md) whose task is to divide a source unit into lexemes.
It does not read text yet.
This directory holds what the lexer has so far: the schema that defines the lexeme kinds and the lexeme classes, and the header that declares them in C++.

## Concepts

The description of the lexer uses the following terms:

- A _source unit_ is a text that the lexer divides into lexemes on its own, apart from every other text.
  The text of each source file that the caller of the front end supplies is a source unit.
  The chapter on lexical structure in the specification, [`lexical.md`](../../../../spec/specification/lexical.md), defines source units, lexemes, tokens and trivia, and gives the lexical grammar.
- A _lexeme_ is a piece of a source unit that the lexical grammar matches as one unit, such as an identifier, a comment, or a run of spaces.
- The _kind_ of a lexeme says what the lexeme is, as specifically as the lexer distinguishes lexemes.
  `HorizontalSpace` and `LineBreak` are lexeme kinds, and every lexeme has exactly one kind.
- A _lexeme class_ is a named set of lexeme kinds, with which code can treat the kinds of the set alike: code that asks whether the kind of a lexeme is in the class `Trivia` stays correct when a change adds a kind of trivia.
  A class is defined by its _members_, each of which is a lexeme kind or another lexeme class, and it _contains_ each kind among its members and each kind that a class among its members contains.
  The members of the class `Whitespace` are the kinds `HorizontalSpace` and `LineBreak`, and `Whitespace` is itself a member of the class `Trivia`, which therefore contains those two kinds as well.
  A kind or a class is a member of at most one class.

A kind or a class that stands for a nonterminal of the lexical grammar has the name of that nonterminal, and each member of a class stands for an alternative of the nonterminal of that class.
A change that makes the lexer read a kind of lexeme brings the chapter's text about that kind up to date, as [rule R3](../../../../docs/remastered/README.md#r3-specification-parity) requires.

## The Schema of the Lexemes

`slang-remastered-lexeme-defs.lua` is the schema of the lexemes, in the sense of rule R8 of [the fork's rules](../../../../docs/remastered/README.md#r8-generated-code): it is the one file that states which lexeme kinds and lexeme classes there are.
Rule R8 asks for a schema of the definitions of tokens, and this schema is that one: a token is a lexeme that is not trivia, so the kinds of tokens are lexeme kinds.
`slang-remastered-lexeme-kinds.h` holds [text templates](../front-end.md#generated-code) that load the schema, and the build generates three things from them:

- The enumerators of `LexemeKind`, one for each lexeme kind
- A constant of the type `LexemeKindRange` for each lexeme class, in the namespace `LexemeClasses`
- The entries of the table from which `getLexemeKindDescription` returns the description of a lexeme kind, which is the phrase by which a diagnostic names a lexeme of that kind

A kind or a class is a member of at most one class, so the schema can list the kinds in an order in which the kinds that each class contains are consecutive.
The build gives the kinds consecutive values in that order, and it represents a class by the range of the values of the kinds that it contains, so the test of whether a class contains a kind, `LexemeKindRange::contains`, is one comparison.

The schema does not yet define a kind for every lexeme of the lexical grammar.
A change that makes the lexer read a further kind of lexeme adds the definition of that kind to the schema, and does not edit the header.

## Decomposition and Ownership

Beside this document, the directory holds the following files:

- `slang-remastered-lexeme-defs.lua` defines the lexeme kinds and the lexeme classes.
- `slang-remastered-lexeme-kinds.h` declares `LexemeKind`, `LexemeKindRange`, the constants of `LexemeClasses`, and `getLexemeKindDescription`.

The unit tests of the lexer are among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end), in `../../front-end-unit-test/`.
