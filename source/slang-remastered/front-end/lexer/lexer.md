# The Lexer

The lexer is the part of the [remastered front end](../front-end.md) whose task is to divide a source unit into lexemes.
It does not divide a source unit yet.
This directory holds what the lexer has so far: the schema that defines the lexeme kinds and the lexeme classes, the header that declares them in C++, [the scanner](#the-scanner), which scans a single lexeme, and [the language-directive scan](#the-language-directive-scan), which finds the line of a source unit that says which language the source unit is written in.

## Concepts

The description of the lexer uses the following terms:

- A _source unit_ is a text that the lexer divides into lexemes on its own, apart from every other text.
  The text of each source file that the caller of the front end supplies is a source unit.
  The chapter on lexical structure in the specification, [`lexical.md`](../../../../spec/specification/lexical.md), defines source units, lexemes, tokens and trivia, and gives the lexical grammar.
- A _lexeme_ is a piece of a source unit that the lexical grammar matches as one unit, such as an identifier, a comment, or a run of spaces.
- The _spelling_ of a lexeme is the sequence of characters that makes up the lexeme, exactly as the source unit has them.
  Two lexemes of a source unit can have the same spelling.
- The _kind_ of a lexeme says what the lexeme is, as specifically as the lexer distinguishes lexemes.
  `HorizontalSpace` and `LineBreak` are lexeme kinds, and every lexeme has exactly one kind.
- A _lexeme class_ is a named set of lexeme kinds, with which code can treat the kinds of the set alike: code that asks whether the kind of a lexeme is in the class `Trivia` stays correct when a change adds a kind of trivia.
  A class is defined by its _members_, each of which is a lexeme kind or another lexeme class, and it _contains_ each kind among its members and each kind that a class among its members contains.
  The members of the class `Whitespace` are the kinds `HorizontalSpace` and `LineBreak`, and `Whitespace` is itself a member of the class `Trivia`, which therefore contains those two kinds as well.
  A kind or a class is a member of at most one class.

A kind or a class that stands for a nonterminal of the lexical grammar has the name of that nonterminal, and each member of a class stands for an alternative of the nonterminal of that class.
A change that makes [the scanner](#the-scanner) scan lexemes of a kind brings the chapter's text about that kind up to date, as [rule R3](../../../../docs/remastered/README.md#r3-specification-parity) requires.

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
A change adds the definition of a kind to the schema when it makes [the scanner](#the-scanner) scan lexemes of that kind, and such a change does not edit the header.

## The Scanner

The _scanner_ is the part of the lexer that scans the lexeme at the start of a text.
To _scan_ a lexeme is to find its kind and its spelling.
The scanner has one function for the rest of the front end, `tryScanLexeme`, which `slang-remastered-scanner.h` declares: for a text, the function gives the kind and the spelling of the lexeme that the text begins with.

The scanner keeps no state from one call to the next, and it examines nothing outside the text that a caller gives it.
It treats that text as the rest of a source unit: the end of the text is the end of the source unit for the rules of the chapter.
For every kind of lexeme that the scanner scans, those rules decide the lexeme that begins at a place in a source unit from the characters at and after that place alone.
The lexeme that the scanner scans is therefore a lexeme of a source unit when the text is the part of that source unit from the start of one of its lexemes to the end of the source unit.
That property lets a caller divide a source unit: the caller gives the scanner the whole source unit first, and then, each time, the part of the source unit that follows the lexeme that the scanner scanned last.

The scanner follows the chapter of the specification: the lexical grammar, production by production, and the chapter's rules for where a lexeme ends and for which kind a lexeme has when the productions of two lexeme kinds both match it.
The comment at the head of `slang-remastered-scanner.cpp` says how that file divides the work among its functions.

The scanner eliminates no escaped line break, although the chapter's section "Phases" has them eliminated before lexing.
The scanner therefore treats a backslash before a line break as it treats any other backslash: the backslash begins no lexeme that the scanner scans, it does not continue a line comment or a documentation line comment onto the next line, and the characters of a lexeme are contiguous in the text.
The new language has no escaped line breaks, so the chapter's passages about them are inherited draft, as [the fork's description of the specification](../../../../docs/remastered/README.md#the-specification) defines the term.

The scanner takes a text to be in UTF-8, and the text need not be well formed: the scanner does not check it, and a caller may give the scanner any bytes.
Inside a line comment or a documentation line comment, the scanner takes every byte but a line feed and a carriage return as part of the comment, so such a comment can hold bytes that are part of no character, and elsewhere a byte that is part of no character begins no lexeme that the scanner scans.
The specification does not say what becomes of a source unit that is not well-formed UTF-8, and no part of the lexer reports such a source unit yet.

The scanner scans the lexemes of each kind that the schema defines, and a unit test fails when the scanner scans no lexeme of some kind.
It does not scan every lexeme of the lexical grammar yet: for a text that begins with no lexeme of those kinds, `tryScanLexeme` scans nothing and tells its caller so.

## The Language-Directive Scan

A source unit can say which language it is written in, and which version of that language, in a _language directive_, such as `#language slang remastered`.
The _language-directive line_ of a source unit is the line on which its language directive begins.
The chapter's section "Language Directive" says which line of a source unit is the language-directive line, and when a source unit has none.
It does not yet define the form of a language directive.

The _language-directive scan_ is the part of the lexer that finds the language-directive line of a source unit.
It is one function, `findLanguageDirectiveLine`, which `slang-remastered-language-directive.h` declares: for the text of a source unit, the function gives the language-directive line, or says that the source unit has none.

The chapter defines the language-directive line so that a tool can find it without lexing the source unit, for example in order to choose a front end for a source file.
The language-directive scan has two properties that let such a tool use it:

- The function takes the text of a source unit and nothing else, and it accepts a byte-order mark at the start of that text, so a caller can pass the bytes of a source file that is in the UTF-8 encoding as they are.
- The two files of the language-directive scan use no other file of the front end but the [imported-names header](../front-end.md#what-the-front-end-may-use), which only imports names of the namespace `Slang`, so the function calls no other code of the front end, and a tool can call it without the rest of the lexer.

A change to the language-directive scan keeps both properties.

No code of the front end calls the language-directive scan yet, and the repository has no tool that chooses a front end for a source file.
The lexer is to call `findLanguageDirectiveLine` in order to scan the language directive of a source unit, which the lexer cannot do yet: the schema defines no lexeme kind for a language directive, and nothing checks the language-directive line beyond what the language-directive scan requires of it.

## Decomposition and Ownership

Beside this document, the directory holds the following files:

- `slang-remastered-lexeme-defs.lua` defines the lexeme kinds and the lexeme classes.
- `slang-remastered-lexeme-kinds.h` declares `LexemeKind`, `LexemeKindRange`, the constants of `LexemeClasses`, and `getLexemeKindDescription`.
- `slang-remastered-scanner.h` declares the scanner, and `slang-remastered-scanner.cpp` implements it.
- `slang-remastered-language-directive.h` declares the language-directive scan, and `slang-remastered-language-directive.cpp` implements it.

The unit tests of the lexer are among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end), in `../../front-end-unit-test/`.
