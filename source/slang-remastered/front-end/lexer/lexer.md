# The Lexer

The lexer is the part of the [remastered front end](../front-end.md) whose task is to divide the text of a source unit into lexemes.
It does not read text yet.
This directory holds what the lexer has so far: the definition of the lexeme kinds and the lexeme classes, and the C++ declarations that the build generates from that definition.

## Concepts

- A _lexeme_ is a piece of the text of a source unit that the lexical grammar matches as one unit, such as an identifier, a comment, or a run of spaces.
  The chapter on lexical structure in the specification, [`lexical.md`](../../../../spec/specification/lexical.md), defines lexemes and gives the lexical grammar.
- The _kind_ of a lexeme says what the lexeme is, as specifically as the lexer distinguishes lexemes.
  `HorizontalSpace` and `LineBreak` are lexeme kinds, and every lexeme has exactly one kind.
- A _lexeme class_ is a named set of lexeme kinds.
  `Whitespace` is the lexeme class that holds those two kinds.
  The classes nest: a class can be part of one other class, as `Whitespace` is part of `Trivia`, and a kind of the inner class is then a kind of the outer class as well.

A lexeme kind or a lexeme class has the name of a nonterminal of the lexical grammar, and a class holds what the alternatives of its nonterminal name.

## The Schema of the Lexemes

`lexeme-defs.lua` is the schema of the lexemes, in the sense of rule R8 of [the fork's rules](../../../../docs/remastered/README.md#r8-generated-code): it is the one file that states which lexeme kinds and lexeme classes there are.
`slang-remastered-lexeme-kinds.h` holds templates, and the build fills them in from the schema to generate three things:

- The enumeration `LexemeKind`, with an enumerator for each lexeme kind
- A constant of the type `LexemeClass` for each lexeme class, in the namespace `LexemeClasses`
- The table from which `getLexemeKindDescription` returns the description of a lexeme kind, which is the phrase by which a message for a user names a lexeme of that kind

The build gives consecutive values to the kinds of a class, so the test of whether a class holds a kind, `LexemeClass::contains`, is one comparison.

A change that makes the lexer read a further kind of lexeme adds the definition of that kind to the schema, and edits no generated declaration.

## Decomposition and Ownership

- `lexeme-defs.lua` defines the lexeme kinds and the lexeme classes.
- `slang-remastered-lexeme-kinds.h` declares `LexemeKind`, `LexemeClass`, the constants of `LexemeClasses`, and `getLexemeKindDescription`.

The unit tests of the lexer are among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end), in `../../front-end-unit-test/`.
