# The Lexer

The lexer is the part of the [remastered front end](../front-end.md) whose task is to divide the text of a source unit into lexemes.
It does not divide a source unit yet.
This directory holds what the lexer has so far: the definition of the lexeme kinds and the lexeme classes, the C++ declarations that the build generates from that definition, and the scanner, which reads a single lexeme.

## Concepts

- A _lexeme_ is a piece of the text of a source unit that the lexical grammar matches as one unit, such as an identifier, a comment, or a run of spaces.
  The chapter on lexical structure in the specification, [`lexical.md`](../../../../spec/specification/lexical.md), defines lexemes and gives the lexical grammar.
- The _spelling_ of a lexeme is the sequence of characters of the text that makes up the lexeme.
- The _kind_ of a lexeme says what the lexeme is, as specifically as the lexer distinguishes lexemes.
  `HorizontalSpace` and `LineBreak` are lexeme kinds, and every lexeme has exactly one kind.
- A _lexeme class_ is a named set of lexeme kinds.
  `Whitespace` is the lexeme class that holds those two kinds.
  The classes nest: a class can be part of one other class, as `Whitespace` is part of `Trivia`, and a kind of the inner class is then a kind of the outer class as well.

A lexeme kind or a lexeme class has the name of a nonterminal of the lexical grammar, and a class holds what the alternatives of its nonterminal name.
The kinds of the classes `Punctuation` and `Operator` are the exception: the grammar gives each of them as a spelling and has no nonterminal for it, so the kind has a name that describes the spelling, as `Underscore` does for `_` and `PlusEquals` does for `+=`.
`Invalid` is the other exception: it is the kind of a character that begins no lexeme of the grammar.

## The Schema of the Lexemes

`lexeme-defs.lua` is the schema of the lexemes, in the sense of rule R8 of [the fork's rules](../../../../docs/remastered/README.md#r8-generated-code): it is the one file that states which lexeme kinds and lexeme classes there are.
`slang-remastered-lexeme-kinds.h` holds templates, and the build fills them in from the schema to generate three things:

- The enumeration `LexemeKind`, with an enumerator for each lexeme kind
- A constant of the type `LexemeClass` for each lexeme class, in the namespace `LexemeClasses`
- The table from which `getLexemeKindDescription` returns the description of a lexeme kind, which is the phrase by which a message for a user names a lexeme of that kind

The build gives consecutive values to the kinds of a class, so the test of whether a class holds a kind, `LexemeClass::contains`, is one comparison.

The schema also gives the spelling of each kind whose lexemes all have the same spelling, as the kinds of punctuation and of operators do.
`slang-remastered-scanner.cpp` holds a template of its own, and the build fills it in to generate the table of those spellings, in which the scanner looks for the longest spelling that a text begins with.
The token set of the language is therefore data: a change that adds a punctuation token or an operator adds one line to the schema.

A change that makes the lexer read a further kind of lexeme adds the definition of that kind to the schema, and edits no generated declaration.

## The Scanner

The _scanner_ is the part of the lexer that reads the lexeme at the start of a text.
Its one service is `scanLexeme`, which `slang-remastered-scanner.h` declares: for a text, the function gives the kind and the spelling of the lexeme that the text begins with.

The scanner keeps no state from one call to the next, and it reads nothing outside the text that a caller gives it.
The code that divides a source unit into lexemes can therefore call the scanner at any position of the source unit, and no call depends on an earlier one.

The scanner follows the lexical grammar of the specification production by production.
Each function of `slang-remastered-scanner.cpp` whose name begins with `scan` implements a few productions of the grammar: it reads a lexeme that those productions match, from a text that is known to begin with such a lexeme.
`scanLexeme` chooses among those functions from the first characters of the text.
Punctuation and operators are the exception: one function reads all of them, from the table of spellings that the schema provides.
Where lexemes of several lengths could begin a text, the scanner reads the longest of them, as the specification requires.

The scanner reads a lexeme from every text that is not empty.
A text can begin with a character that begins no lexeme of the grammar, such as a backslash, or with bytes that are not the UTF-8 encoding of a character.
The scanner reads that character, or those bytes, as a lexeme of the kind `Invalid`, and reports an error to the diagnostic sink of its caller.
The code that divides a source unit into lexemes therefore needs no case for a text that the scanner cannot read, and the spellings of the lexemes that it gets, in order, are the whole text of the source unit.

The scanner reports under the identifiers of the legacy lexer's diagnostics, which `source/compiler-core/slang-core-diagnostics.h` declares, so that both front ends report the same condition in the same way.
It reports nothing to a sink that holds more than `kScannerErrorLimit` errors, which is the legacy lexer's rule as well: a text that is not source code can hold an error in almost every byte.

## Decomposition and Ownership

- `lexeme-defs.lua` defines the lexeme kinds and the lexeme classes.
- `slang-remastered-lexeme-kinds.h` declares `LexemeKind`, `LexemeClass`, the constants of `LexemeClasses`, and `getLexemeKindDescription`.
- `slang-remastered-scanner.h` declares the scanner, and `slang-remastered-scanner.cpp` implements it.
- `slang-remastered-utf8.h` declares `decodeCharacter`, which decodes one character of a text in the UTF-8 encoding, and `slang-remastered-utf8.cpp` implements it.

The unit tests of the lexer are among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end), in `../../front-end-unit-test/`.
