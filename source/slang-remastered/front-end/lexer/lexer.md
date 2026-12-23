# The Lexer

The lexer is the part of the [remastered front end](../front-end.md) that turns a source unit into the list of its tokens.
The chapter on lexical structure in the specification, [`lexical.md`](../../../../spec/specification/lexical.md), defines the result, and this document describes how the code is organized to produce it.
A change to what the lexer accepts or reports changes the chapter as well ([Design Principles](../../../../docs/remastered/README.md#design-principles), "Specification with implementation").

## Concepts

The description of the lexer uses the following terms, most of which the chapter defines in full:

- A _source unit_ is a text that the lexer processes on its own, apart from every other text.
  It is a _document_ in which each _code block_ is source code, and the text outside the code blocks is _document text_.
  A plain source file is a document that is one code block.
- A _lexeme_ is a piece of a source unit that the lexical grammar matches as one unit, and its _spelling_ is the sequence of bytes that makes it up, exactly as the source unit has them.
- The _kind_ of a lexeme says what the lexeme is, as specifically as the lexer distinguishes lexemes.
  A _lexeme class_ is a named set of kinds, such as `Trivia` or `Operator`, whose _members_ are kinds and other classes.
  A kind or a class is a member of at most one class.
- _Trivia_ are the lexemes that the grammar of the language does not read: whitespace, comments, and document text.
  A _token_ is a lexeme that is not trivia, together with the trivia that the lexer attaches to it.
- A lexeme is _malformed_ when the lexer reported an error about it.

## The Result

`lexSourceUnit`, which `slang-remastered-lexer.h` declares, is the lexer's one service for the rest of the front end.
It returns a `TokenList`, which `slang-remastered-token.h` declares, and that list has three properties that later phases rely on:

- **The list is lossless.**
  Every byte of the source unit is in the spelling of exactly one lexeme of the list, so the spellings of the leading trivia, the token, and the trailing trivia of each token of the list, one after another, make up the text of the source unit.
  That holds for every text, including one that is not valid UTF-8.
- **The list always ends with a token of the kind `EndOfSourceUnit`.**
  The lexer reports each lexical error to its diagnostic sink and goes on.
- **A token says what the parser needs to know about its surroundings.**
  A `Token` holds flags for the space on each side of it and for whether it begins or ends a line, and the fixity of an operator.
  The list gives the matching bracket of each bracket and the bracket depth of each token.

A `Token` is a small value that refers to a `TokenRecord`, which holds the lexeme and the trivia of the token.
A `TokenPool` creates and owns the records, and it keeps one `LexemeRecord` for all the lexemes of one kind and spelling, so two identifiers are the same name exactly when they have the same record.

## The Phases

`lexSourceUnit` runs the following phases in order:

1. **Line starts.**
   The lexer gives the source file the offsets at which its lines begin, by the line breaks that the chapter defines, so that the source manager computes the line and the column of a source location by the same rule.
2. **Ill-formed UTF-8.**
   The lexer reports each sequence of bytes that is not well-formed UTF-8, wherever it stands, including inside a comment.
   `slang-remastered-utf8.h` declares the decoder.
3. **Scanning.**
   The lexer divides each code block into lexemes with [the scanner](#the-scanner), makes a lexeme of each passage of document text, and builds the tokens with their trivia and their flags.
4. **Bracket matching.**
   `matchBrackets`, which `slang-remastered-bracket-matching.h` declares, decides which `<` and `>` are angle brackets, pairs up the brackets, and computes the bracket depths.
5. **Operator fixity.**
   `assignOperatorFixity`, which `slang-remastered-operator-fixity.h` declares, decides whether each operator token is a prefix, an infix, or a postfix operator, from the space around it.

A token gets its trailing trivia up to the end of its line, and the next token gets the rest as leading trivia, as the chapter's section "Tokens and Trivia" says.

The lexer stops reporting lexical diagnostics to a sink that already holds more than 100 errors, so that a file that is not source code does not produce a diagnostic for each of its bytes.
`shouldReportLexicalDiagnosticTo` is the test, and a lexeme is malformed whether or not the lexer reported its error.

## The Schema of the Lexemes

`slang-remastered-lexeme-defs.lua` is the schema of the lexemes, in the sense of [the fork's design principles](../../../../docs/remastered/README.md#design-principles): it is the one file that states which lexeme kinds and lexeme classes there are, and what the spelling of each punctuation and operator token is.
`slang-remastered-lexeme-kinds.h` and `slang-remastered-scanner.cpp` hold [text templates](../front-end.md#generated-code) that load the schema, and the build generates the following from them:

- The enumerators of `LexemeKind`, one for each lexeme kind
- A constant of the type `LexemeKindRange` for each lexeme class, in the namespace `LexemeClasses`
- The tables from which `getLexemeKindName` and `getLexemeKindDescription` return the name of a kind and the phrase by which a diagnostic names a lexeme of that kind
- The table of fixed spellings from which the scanner scans punctuation and operators, longest spelling first

The schema lists the kinds in an order in which the kinds that each class contains are consecutive.
The build gives the kinds consecutive values in that order, and it represents a class by a range of values, so the test of whether a class contains a kind, `LexemeKindRange::contains`, is one comparison.
A change that adds a punctuation or operator token adds one definition to the schema, and edits no C++ file of the lexer.

## The Scanner

The _scanner_ is the part of the lexer that scans the lexeme at the start of a text: it finds the kind and the spelling of that lexeme.
`slang-remastered-scanner.h` declares it.
`scanLexeme` is total: every text that is not empty begins with a lexeme, and a character that begins no lexeme of the lexical grammar makes a lexeme of the kind `Invalid`.

The scanner keeps no state from one call to the next, and it examines nothing outside the text that a caller gives it, so a caller divides a text by scanning, each time, the part of the text that follows the lexeme that the scanner scanned last.
The comment at the head of `slang-remastered-scanner.cpp` says how that file divides the work among its functions.

The scanner leaves two things to the rest of the lexer:

- It scans every `<` and `>` as an operator, because whether one is an angle bracket depends on the tokens around it.
- `scanLexeme` scans no language directive, because a language directive can begin at only one place in a source unit.
  The lexer finds that place and calls `scanLanguageDirective` there, and `scanLexeme` reports every other `#` as an error.

## The Language-Directive Scan

A source unit can say which language it is written in in a _language directive_, such as `#language slang remastered`.
The _language-directive line_ of a source unit is the line on which its language directive begins, and the chapter's section "Language Directive" says which line that is.

The _language-directive scan_ finds the language-directive line of a text.
It is one function, `findLanguageDirectiveLine`, which `slang-remastered-language-directive.h` declares.
The chapter defines the language-directive line so that a tool can find it without lexing the source unit, for example in order to choose a front end for a source file, and the language-directive scan has two properties that let such a tool use it:

- The function takes a text and nothing else, and it accepts a byte-order mark at the start of that text, so a caller can pass the bytes of a source file as they are.
- The two files of the language-directive scan use no other file of the front end but an [imported-names header](../front-end.md#what-the-front-end-may-use), so a tool can call the function without the rest of the lexer.

The lexer calls the function on the first code block of a source unit.
The repository has no tool that chooses a front end for a source file yet.

## Tests and Tools

The unit tests of the lexer are in `../../front-end-unit-test/unit-test-lexer.cpp`, among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end).
Each of them lexes a small text with `lexSourceUnit` and compares a rendering of the token list, or the IDs of the diagnostics, with what the chapter requires.

`slang-remastered-dump`, whose source is in `../../front-end-dump/`, shows what the lexer does with a file:

```bash
./build/remastered/Release/bin/slang-remastered-dump -tokens [-trivia] file.slang
./build/remastered/Release/bin/slang-remastered-dump -check-lexer tests source
```

The first form prints each token of the file with its location, flags, fixity, bracket depth, and matching bracket, after the diagnostics.
The second form lexes every `.slang` file under the paths that it is given and checks that each token list is lossless, which exercises the lexer on thousands of files that were not written for it.
The CTest test `slang-remastered-lexer-reproduces-source-files` runs the second form on `tests/` and `source/`.

## Decomposition and Ownership

Beside this document, the directory holds the following files:

- `slang-remastered-lexeme-defs.lua` is the schema of the lexemes, and `slang-remastered-lexeme-kinds.h` declares what the build generates from it.
- `slang-remastered-token.h` declares tokens, token lists, and the token pool, and `slang-remastered-token.cpp` implements the pool.
- `slang-remastered-source-unit.h` declares the form in which a caller gives the lexer a source unit.
- `slang-remastered-lexer.h` declares `lexSourceUnit`, and `slang-remastered-lexer.cpp` implements the first three phases.
- `slang-remastered-scanner.h` and `slang-remastered-scanner.cpp` hold the scanner.
- `slang-remastered-utf8.h` and `slang-remastered-utf8.cpp` hold the UTF-8 decoder.
- `slang-remastered-language-directive.h` and `slang-remastered-language-directive.cpp` hold the language-directive scan.
- `slang-remastered-bracket-matching.h` and `slang-remastered-bracket-matching.cpp` hold bracket matching.
- `slang-remastered-operator-fixity.h` and `slang-remastered-operator-fixity.cpp` hold the assignment of operator fixity.
- `slang-remastered-token-dump.h` and `slang-remastered-token-dump.cpp` render a token list as text, for the dump tool.
