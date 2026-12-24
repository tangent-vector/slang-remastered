Lexical Structure [CHAPTER.lex]
=================

This chapter describes how a *source unit* is decomposed into a sequence of *tokens*.

Source Units [lex.source-unit]
------------

A **source unit** comprises a sequence of zero or more *characters*.
For the purposes of this specification, a **character** is defined as a [[!Unicode]] scalar value.

Note: A Unicode scalar value is a Unicode code point that is not a surrogate code point.

In the productions of the lexical grammar, `UnicodeScalar` and `CodePoint` each match any single *character*.

Implementations may accept *source units* stored as files on disk, buffers in memory, or any appropriate implementation-specified means.

Encoding [lex.encoding]
--------

Implementations must support *source units* encoded using UTF-8, if they support any encoding of *source units* as byte sequences.

Implementations should default to the UTF-8 encoding for all text input/output.

Implementations may support additional implementation-specified encodings.

The byte sequence that encodes a *source unit* using UTF-8 may begin with the encoding of a byte-order mark (U+FEFF).
Such a byte-order mark is not one of the *characters* of the *source unit*.

A byte sequence that an implementation reads as the UTF-8 encoding of a *source unit* can hold bytes that are not part of the well-formed encoding of any *character*.
Such bytes are an error wherever they stand in the byte sequence, including where a *comment* or a *text literal* stands.
An implementation must diagnose such bytes, and must go on to lex the rest of the byte sequence.
To that end, it divides the bytes that are in error into sequences in an implementation-defined way, and treats each sequence as one *character* of the *source unit* that is distinct from every *character* that this chapter names.
An **ill-formed character** is such a *character*.

Documents and Code Blocks [lex.document]
-------------------------

A *source unit* is a **document**: a text in which zero or more non-overlapping ranges of *characters* are **code blocks**.
The *characters* of a *document* that are in no *code block* are **document text**.

Note: A source file that holds only source code is a *document* that is a single *code block*.
A literate source file, in which source code stands between passages of prose, is a *document* with several *code blocks*.

Each *code block* is lexed on its own: no *lexeme* extends past the end of a *code block*, and the end of a *code block* is the end of the *source unit* for every rule of this chapter that says where a *lexeme* ends.
Each maximal run of *document text* is a single *lexeme*, which is *trivia*.
The end of a *code block* ends a *line*, whether or not a *line break* stands there.

Note: The *document text* after a *code block* is therefore not *trailing trivia* of the last *token* of that *code block* ([[#lex.token.trivia]]), and that *token* is the *last token on its line* ([[#lex.spacing]]).

Issue: This specification does not yet say how an implementation finds the *code blocks* of a literate source file.


Phases [lex.phase]
------

Lexical processing of a *source unit* proceeds *as if* the following steps are executed in order:

1. Line numbering (for subsequent diagnostic messages) is noted based on the locations of *line breaks*.

2. The *source unit* is <a lt=lex>lexed</a> into a sequence of *lexemes* according to the lexical grammar in this chapter, and each *token* is associated with the *trivia* around it ([[#lex.token.trivia]]).

3. *Brackets* are matched ([[#lex.bracket]]), which decides which `<` and `>` *tokens* are *angle brackets*.

4. Each *operator* is given its *fixity* ([[#lex.fixity]]).

The final *token* sequence produced by this process is used as input to subsequent phases of compilation.

Note: The language has no preprocessor, and a backslash before a *line break* does not join two *lines*.

Issue: Other chapters of this specification have not yet been revised to agree with this chapter. They still describe a preprocessor, and they use a `::` token, which this chapter does not define.

Lexical processing never fails: an implementation that diagnoses an error in a *source unit* still produces a sequence of *tokens* for the whole of that *source unit*.

A *lexeme* is **malformed** if it is in error by a rule of this chapter about the form of a single *lexeme*, or if it contains an *ill-formed character* ([[#lex.encoding]]).
The errors of [[#lex.bracket]] and [[#lex.fixity]] concern the place of a *token* among other *tokens*, and do not make a *lexeme* *malformed*.
A *lexeme* is *malformed* whether or not an implementation diagnoses its error.

An implementation may stop diagnosing the errors of this chapter once the number of errors that it has diagnosed, in the *source unit* or in the compilation that the *source unit* is part of, exceeds an implementation-defined number, which must be at least 100.

Lexemes [lex.lexeme]
-------

A **lexeme** is a contiguous sequence of characters in a single *source unit*.

**Lexing** is the process by which an implementation decomposes a *source unit* into zero or more non-overlapping *lexemes*.
Every *character* of a *source unit* is part of exactly one *lexeme*.

Every *lexeme* is either a *token* or it is *trivia*.

```.lexical
Lexeme :
  Token
  | Trivia
  ;
```

Where the *characters* at a place in a *source unit* begin a match of more than one production for a *lexeme*, the *lexeme* at that place is the longest match, except where this chapter states another rule.

### Trivia [lex.trivia]

**Trivia** are *lexemes* that do not appear in the abstract syntax; they are only part of the lexical grammar.
The presence or absence of *trivia* in a sequence of *lexemes* has no semantic impact, except where specifically noted in this specification.

```.lexical
Trivia :
  Whitespace
  | Comment
  | DocumentText
  ;
```

Note: Trivia is *whitespace*, a *comment*, or a run of *document text* ([[#lex.document]]).

#### Whitespace [lex.trivia.space]

**Whitespace** consists of *horizontal whitespace* and *line breaks*.

```.lexical
Whitespace :
  HorizontalSpace
  | LineBreak
  ;
```

**Horizontal whitespace** is a sequence of one or more *characters*, each of which is a space (U+0020) or a horizontal tab (U+0009).

```.lexical
HorizontalSpace : (' ' | '\t')+ ;
```

A *lexeme* of *horizontal whitespace* extends up to, but does not include, the next *character* that is neither a space nor a horizontal tab, or to the end of the *source unit*.

Note: A run of spaces and horizontal tabs is therefore a single *lexeme* of *horizontal whitespace*.

##### Line Breaks [lex.trivia.space.line-break]

A **line break** is a line feed (U+000A), a carriage return (U+000D), or a carriage return followed immediately by a line feed (U+000D, U+000A).
A carriage return followed immediately by a line feed is a single *line break*, and not two.

```.lexical
LineBreak
  => '\n'
  => '\r'
  => '\r' '\n'
```

Note: A line feed followed immediately by a carriage return is two *line breaks*.

A *source unit* is split into **lines**: sequences of *characters* separated by *line breaks*.

Note: Line breaks are used as *line* separators rather than terminators; it is not necessary for a *source unit* to end with a line break.

#### Comments [lex.trivia.comment]

```.lexical
Comment
    => LineComment
    => DocLineComment
    => BlockComment
    => DocBlockComment
```

```.lexical
LineComment
    => `//` (UnicodeScalar - LineBreak)*

DocLineComment
    => `///` (UnicodeScalar - LineBreak)*
```

```.lexical
BlockComment
    => `/*` BlockCommentContent `*/`

DocBlockComment
    => `/**` BlockCommentContent `*/`

BlockCommentContent
  => ((CodePoint - `*`) | (`*`+ (CodePoint - `*` - `/`)))* `*`*
```

Note: `BlockCommentContent` matches every sequence of *characters* that does not contain `*/`, and no other sequence.

A **line comment** is a *comment* that begins with exactly two forward slashes (`/`, U+002F), or with four or more.
A **documentation line comment** is a *comment* that begins with exactly three forward slashes.
A *line comment* or a *documentation line comment* extends up to, but does not include, the next *line break* or the end of the *source unit*.

The productions `LineComment` and `DocLineComment` both match a sequence of *characters* that begins with three or more forward slashes.
The number of forward slashes that such a sequence begins with decides which of the two it is, as the two definitions above say.

Note: A *comment* that begins with four or more forward slashes, such as `//////////`, is a *line comment*, so that a row of forward slashes that divides the parts of a *source unit* is not a *documentation line comment*.

A **block comment** begins with a forward slash (`/`, U+002F) followed by an asterisk (`*`, U+002A).
A *block comment* is terminated by the next instance of an asterisk followed by a forward slash (`*/`) after the two *characters* that begin it.
A *block comment* contains all *characters* between where it begins and where it terminates, including any *line breaks*.

A **documentation block comment** is a *comment* of the form of a *block comment* that begins with the *characters* `/**`, where the *character* that follows them is neither an asterisk nor a forward slash.
Every other *comment* of that form is a *block comment*.

Note: The empty comment `/**/` and a comment that begins with a row of asterisks, such as `/*****`, are therefore *block comments*.

Note: A *documentation line comment* or a *documentation block comment* documents a declaration.
It is *trivia*, as every other *comment* is.
Each has a nonterminal of its own so that a rule about which declaration such a *comment* documents can refer to it, and this specification does not yet state such a rule.

*Block comments* do not nest.
An implementation should diagnose a warning for the *characters* `/*` inside a *block comment* or a *documentation block comment*, unless that asterisk is the first *character* of the `*/` that terminates the *comment*.

It is an error if a *block comment* or a *documentation block comment* that begins in a *source unit* is not terminated in that *source unit*.
Such a *comment* extends to the end of the *source unit*.

Where the *characters* `//` or `/*` begin a *lexeme*, that *lexeme* is a *comment*, and not the *operator* `/`.

### Tokens [lex.token]

**Tokens** are lexemes that are significant to the abstract syntax.

```.lexical
Token :
    Identifier
    | Literal
    | Punctuation
    | Operator
    | LanguageDirective
    | EndOfSourceUnit
    | Invalid
    ;
```

The sequence of *tokens* of a *source unit* ends with exactly one **end-of-source-unit token**, which `EndOfSourceUnit` matches.
It contains no *characters*, and it stands at the end of the *source unit*.

It is an error for a *code block* to hold, at a place where a *lexeme* begins, a *character* that begins no other *lexeme*.
Such a *character* begins an **invalid token**, which `Invalid` matches, and which is *malformed*:

- A number sign (`#`) that does not begin a *language directive* ([[#lex.language-directive]]) makes one *invalid token* together with the `Identifier` that immediately follows it, if there is one.
- Every other such *character*, including an *ill-formed character* ([[#lex.encoding]]), is an *invalid token* of that one *character*.

Note: A directive of another language, such as `#include`, is thus one *invalid token*, and an implementation diagnoses it once.

Note: An *ill-formed character* inside a *comment* or a *text literal* is part of that *lexeme*, as any other *character* is, and makes it *malformed*.

#### Identifiers [lex.token.ident]

```.lexical
Identifier :
    IdentifierStart IdentifierContinue*
    ;

IdentifierStart :
    [A-Z]
    | [a-z]
    | '_'
    ;

IdentifierContinue :
    IdentifierStart
    | [0-9]
    ;
```

An **identifier** extends up to, but does not include, the next *character* that `IdentifierContinue` does not match.

A single underscore (`_`) that no `IdentifierContinue` *character* follows is not an *identifier*: it is the *punctuation* token `_`.

Note: There are no keywords or reserved words recognized by the lexical grammar.
A word such as `func` is an *identifier*, and the syntactic grammar says where it is a keyword.

#### Literals [lex.token.lit]

```.lexical
Literal :
    NumericLiteral
    | TextLiteral
    ;
```

##### Numeric Literals [lex.token.num]

A **numeric literal** is either an *integer literal* or a *floating-point literal*.

```.lexical
NumericLiteral :
    IntegerLiteral
    | FloatingPointLiteral
    ;
```

```.lexical
HexadecimalRadixSpecifier
  => `0` [xX]

BinaryRadixSpecifier
  => `0` [bB]
```

A *numeric literal* that begins with a `HexadecimalRadixSpecifier` is a **hexadecimal literal** (radix 16), and one that begins with a `BinaryRadixSpecifier` is a **binary literal** (radix 2).
Every other *numeric literal* is a **decimal literal** (radix 10).

```.lexical
DecimalDigits
  => DecimalDigit (DecimalDigit | `_`)*

HexadecimalDigits
  => HexadecimalDigit (HexadecimalDigit | `_`)*

BinaryDigits
  => BinaryDigit (BinaryDigit | `_`)*

DecimalDigit
  => [0-9]

HexadecimalDigit
  => [0-9A-Fa-f]

BinaryDigit
  => [0-1]
```

An underscore among the digits of a *numeric literal* is a **digit separator**, which does not affect the value of the literal.
A *digit separator* cannot be the first of the digits.

```.lexical
NumericLiteralSuffix
  => Identifier
```

A `NumericLiteralSuffix` immediately follows the rest of its literal.

Note: Digits extend as far as they can, so a `NumericLiteralSuffix` that follows digits does not begin with an underscore.

A radix specifier commits the *lexeme* to its radix:

- It is an error if no `HexadecimalDigit` immediately follows a `HexadecimalRadixSpecifier`, or if no `DecimalDigit` immediately follows a `BinaryRadixSpecifier`.
  The *malformed* *integer literal* then extends over the radix specifier and the `IdentifierContinue` *characters* that follow it.
  `0xg` is one *malformed* *integer literal*, and not the literal `0` with the suffix `xg`.
- The digits of a *binary literal* extend over every `DecimalDigit` and *digit separator* that follows its radix specifier, and it is an error if one of them is not a `BinaryDigit`.
  `0b12` is one *malformed* *integer literal*.

#### Integer Literals [lex.token.int]

```.lexical
IntegerLiteral
  => DecimalDigits NumericLiteralSuffix?
  => HexadecimalRadixSpecifier HexadecimalDigits NumericLiteralSuffix?
  => BinaryRadixSpecifier BinaryDigits NumericLiteralSuffix?
```

Octal literals (radix 8) are not supported.
It is an error for a decimal *integer literal* to begin with `0` when its `DecimalDigits` are more than that one *character*.

Note: C reads such a literal, for example `0755`, as an octal literal.
The rule keeps the literal from being silently read as a decimal one.

The suffix on an integer literal may be used to indicate the desired type of the literal:

* A `u` suffix indicates the `UInt` type
* An `l` or `ll` suffix indicates the `Int64` type
* A `ul` or `ull` suffix indicates the `UInt64` type

TODO: The suffixes should be documented in the type-checking rules.

#### Floating-Point Literals [lex.token.float]

```.lexical
FloatingPointLiteral
  => DecimalFloatingPointLiteral
  => HexadecimalFloatingPointLiteral

DecimalFloatingPointLiteral
  => DecimalDigits `.` DecimalDigits Exponent? NumericLiteralSuffix?
  => DecimalDigits Exponent NumericLiteralSuffix?

HexadecimalFloatingPointLiteral
  => HexadecimalRadixSpecifier HexadecimalDigits (`.` HexadecimalDigits)? BinaryExponent NumericLiteralSuffix?

Exponent
  => [eE] Sign? DecimalDigits

BinaryExponent
  => [pP] Sign? DecimalDigits

Sign
  => `+`
  => `-`
```

A **floating-point literal** has digits on both sides of its point.

Note: `1.` and `.5` are not *floating-point literals*.
In `1.xyz` the `1` is an *integer literal*, and the *token* `.` follows it.

A *hexadecimal literal* is a *floating-point literal* only when it has a `BinaryExponent`.

Note: In `0xFF.abs` the point is not part of the literal, although `abs` begins with hexadecimal digits.

An `e` or `E` that immediately follows the digits of a *decimal literal*, and a `p` or `P` that immediately follows the digits of a *hexadecimal literal*, begins an exponent.
It is an error if the exponent has no `DecimalDigits`.
The *malformed* literal then extends over the letter, the `Sign` if there is one, and the `IdentifierContinue` *characters* that follow.

A decimal *floating-point literal* may begin with any number of zeros.

### Text Literals [lex.token.text]

```.lexical
TextLiteral
    => StringLiteral
    => CharacterLiteral
```

A **text literal** does not span *lines*.
It is an error if a *line break* or the end of the *source unit* comes before the *character* that ends a *text literal*, and the *malformed* literal extends up to that *line break* or that end.

#### Escape Sequences [lex.token.text.escape]

```.lexical
EscapeSequence
    => `\` [nrt0\\'"]
    => `\` `x` HexadecimalDigit HexadecimalDigit
    => `\` `u` `{` HexadecimalDigit+ `}`
```

An **escape sequence** stands for one *character* in a *text literal*:

| Escape sequence | Character |
| --- | --- |
| `\n` | Line feed (U+000A) |
| `\r` | Carriage return (U+000D) |
| `\t` | Horizontal tab (U+0009) |
| `\0` | Null (U+0000) |
| `\\` | Backslash |
| `\'` | Apostrophe |
| `\"` | Quotation mark |
| `\x` and two digits | The *character* whose scalar value the digits give in hexadecimal |
| `\u{` digits `}` | The *character* whose scalar value the digits give in hexadecimal |

It is an error if a backslash in a *text literal* does not begin an `EscapeSequence`.
It is an error if the digits of a `\u{` ... `}` *escape sequence* do not give a Unicode scalar value.

#### String Literals [lex.token.text.string]

```.lexical
StringLiteral
    => `"` StringLiteralItem* `"`

StringLiteralItem
    => UnicodeScalar - (`"` | `\` | LineBreak)
    => EscapeSequence
```

A **string literal** consists of a sequence of zero or more items enclosed between two quotation marks (`"`), where each item is a *character* or an *escape sequence*.

#### Character Literals [lex.token.text.char]

```.lexical
CharacterLiteral
    => `'` CharacterLiteralItem `'`

CharacterLiteralItem
    => UnicodeScalar - (`'` | `\` | LineBreak)
    => EscapeSequence
```

A **character literal** consists of one item enclosed between two apostrophes (`'`).
An apostrophe, any other number of items, and a closing apostrophe also make one *lexeme*: it is an error for a *character literal* to have no item, or more than one, and such a *lexeme* is a *malformed* *character literal*.

Operators and Punctuation [lex.token.punctuation]
-------------------------

The following productions define the *tokens* that are used as **punctuation** and as **operators** in the syntax.
When a given sequence of characters could be interpreted as starting with more than one of the following tokens, the longest matching token is used.

```.lexical

Punctuation :
  | `(`     // opening parenthesis
  | `)`     // closing parenthesis
  | `[`     // opening square bracket
  | `]`     // closing square bracket
  | `{`     // opening curly brace
  | `}`     // closing curly brace
  | `<`     // opening angle bracket
  | `>`     // closing angle bracket
  | `;`     // semicolon
  | `:`     // colon
  | `,`     // comma
  | `.`     // dot
  | `->`    // arrow
  | `=>`    // double arrow
  | `@`     // at sign
  | `=`     // equals sign
  | `?`     // question mark
  | `$`     // dollar sign
  | `$$`    // double dollar sign
  | `_`     // underscore
    ;

Operator :
  | `+`     // plus sign
  | `-`     // minus sign
  | `*`     // asterisk
  | `/`     // slash
  | `%`     // percent sign
  | `!`     // exclamation mark
  | `~`     // tilde
  | `&`     // ampersand
  | `|`     // pipe
  | `^`     // caret
  | `<`     // less-than sign
  | `>`     // greater-than sign
  | `<=`    // less-than-or-equal-to operator
  | `>=`    // greater-than-or-equal-to operator
  | `==`    // double-equals, equal-to operator
  | `!=`    // not-equal operator
  | `&&`    // and-and operator
  | `||`    // or-or operator
  | `<<`    // left shift operator
  | `>>`    // right shift operator
  | `++`    // increment operator
  | `--`    // decrement operator
  | `+=`    // add-assign operator
  | `-=`    // subtract-assign operator
  | `*=`    // multiply-assign operator
  | `/=`    // divide-assign operator
  | `%=`    // modulo-assign operator
  | `&=`    // and-assign operator
  | `|=`    // or-assign operator
  | `^=`    // xor-assign operator
  | `<<=`   // left-shift-assign operator
  | `>>=`   // right-shift-assign operator
    ;

```

The *characters* `<` and `>` each begin a *punctuation* token and an *operator*.
Lexing first makes an *operator* of each, by the longest match, and bracket matching then decides which of them are *angle brackets* ([[#lex.bracket.angle]]).

Note: `=` and `?` are *punctuation* and not *operators*, because the syntactic grammar gives each a fixed place, and a program cannot declare an operator with either spelling.

Language Directive [lex.language-directive]
------------------

A *source unit* may state the language in which it is written, and the version of that language, with a **language directive**:

```
#language slang remastered
```

```.lexical
LanguageDirective
    => `#language` (HorizontalSpace DirectiveWord)*

DirectiveWord
    => [A-Za-z0-9_]+
```

A *language directive* is a single *token*, which extends over the *characters* `#language` and over each `DirectiveWord` that follows on the same *line*, with the *horizontal whitespace* before each.
The first `DirectiveWord` names the language, and the second names the version of that language.
It is an error for a *language directive* to have fewer than two words, or more than two.
After the *language directive*, its *line* may hold only *horizontal whitespace* and one *line comment* or *documentation line comment*; it is an error for it to hold anything else.

This specification defines the language that the words `slang` `remastered` name.
An implementation must diagnose an error for a *language directive* that names a language or a version that it does not implement.

A *source unit* has at most one **language-directive line**, and it need not have one.
Whether a *source unit* has a *language-directive line*, and which of its *lines* that is, is determined by the following two steps, which consider the *lines* of the *source unit* in order, starting with the first:

1. Each *blank line* and each *comment line* is skipped.
   A *line* is a **blank line** if it contains no *character* other than space (U+0020) and horizontal tab (U+0009).
   A *line* is a **comment line** if two forward slashes (`//`) immediately follow the spaces and horizontal tabs, if any, at its start.

2. If step 1 skips every *line*, the *source unit* has no *language-directive line*.
   Otherwise, the first *line* that step 1 does not skip is the *language-directive line* if it begins with the *characters* `#language`, and a space, a horizontal tab, or the end of the *line* immediately follows those *characters*.
   If that *line* does not begin so, the *source unit* has no *language-directive line*.

The *language directive* of a *source unit* begins with the first *character* of its *language-directive line*.
A `LanguageDirective` is a *lexeme* only there: a number sign that begins a *lexeme* anywhere else in a *code block* begins an *invalid token* ([[#lex.token]]), whether or not the *characters* `language` follow it.

Note: By the two steps, only *horizontal whitespace*, *line breaks*, and *line comments* can come before the *language-directive line* in a *source unit*.
A *source unit* in which anything else comes before the first *line* that begins with `#language`, such as a *token* or a *block comment*, has no *language-directive line*.

Note: The two steps examine only the beginnings of *lines*, so a tool can find the *language-directive line* of a *source unit* without lexing the *source unit*, for example in order to select the compiler that is to process the *source unit*.

Note: A byte-order mark at the start of the encoding of a *source unit* is not one of the *characters* of the *source unit*, so it does not keep the first *line* of the *source unit* from beginning with the *characters* `#language`, or from being a *blank line* or a *comment line*.

Issue: Step 2 requires a space, a horizontal tab, or the end of the *line* after the *characters* `#language`, so that a *line* that begins with a longer word, such as `#languages`, is not a *language-directive line*. Whether the language should have that requirement has not been decided.

Issue: The two steps apply to a *source unit* that is a single *code block*. Where the *language directive* of a *document* with several *code blocks* stands has not been decided; an implementation may look for it in the first *code block*.

Associating Trivia With Tokens [lex.token.trivia]
------------------------------

Each token in a source unit may be preceded or followed by trivia:

```.lexical
TokenWithTrivia =
  LeadingTrivia Token TrailingTrivia

LeadingTrivia = Trivia*

TrailingTrivia = (Trivia - LineBreak - DocumentText)* LineBreak?
```

A compiler implementation must use the "maximal munch" rule when lexing, so that each *TokenWithTrivia* includes as many characters of *TrailingTrivia* as possible.
The **trailing trivia** of a *token* are the *trivia* that `TrailingTrivia` matches after it, and its **leading trivia** are those that `LeadingTrivia` matches before it.
The *trailing trivia* of a *token* do not extend past the end of its *code block* ([[#lex.document]]).

Note: Informally, the trailing trivia of a token is all the trivia up to and including the next line break, or up to the next token, the end of the code block, or the end of the source unit - whichever comes first.
The leading trivia of a token starts immediately after the trailing trivia of the preceding token, or at the beginning of the file if there is no preceding token.

Lexing decomposes a source unit into a sequence of one or more tokens with trivia, the last of which holds the *end-of-source-unit token*:

```.lexical
LexicalSourceUnit =
  TokenWithTrivia+
```

Note: The *trivia* at the end of a *source unit* that are not *trailing trivia* of the last *token* before them are *leading trivia* of the *end-of-source-unit token*.

The terminals of the context-free grammar should be understood to be tokens with trivia.
A reference to a nonterminal _N_ in productions for the abstract syntax should be understood as matching the *TokenWithTrivia* rule, restricted to the case where the contained token is _N_.

Spacing [lex.spacing]
-------

Some rules of this chapter and of the syntactic grammar depend on the *trivia* around a *token*, and use the following terms:

- A *token* is **preceded by space** if the *lexeme* immediately before it is *trivia*, or if it is the first *token* of its *code block*.
- A *token* is **followed by space** if the *lexeme* immediately after it is *trivia*, or if it is the last *token* of its *code block*.
- A *token* is the **first token on its line** if no *token* stands between it and the start of its *line*.
- A *token* is the **last token on its line** if no *token* stands between it and the end of its *line*.

Note: Every kind of *trivia* counts as space, so the `-` in `a/**/-b` is *preceded by space*.

For the last two terms, a *line break* inside a *block comment* does not end a *line*, and the start and the end of a *code block* each begin and end a *line* ([[#lex.document]]).

The *end-of-source-unit token* stands after the end of every *code block*.
It is *preceded by space* and *followed by space*, and it is the *first token on its line* and the *last token on its line*.

Brackets [lex.bracket]
--------

The **brackets** are the *punctuation* tokens `(`, `[`, `{`, and `<`, which are **opening brackets**, and `)`, `]`, `}`, and `>`, which are **closing brackets**.
A *closing bracket* **corresponds** to the *opening bracket* of the same shape.

### Angle Brackets [lex.bracket.angle]

An **angle bracket** is a `<` or `>` that is *punctuation*, and not an *operator*.
Bracket matching considers the *tokens* of a *source unit* in order, and decides for each `<` and each *token* that begins with `>` whether it is, or begins with, an *angle bracket*, by the following rules:

- A `<` is an *opening bracket* if one of two conditions holds:
    - It is not *followed by space*.
    - It is the *last token on its line*, and it is not *preceded by space*.
- A `>` is a *closing bracket* if one of two conditions holds:
    - It is not *preceded by space*.
    - It is the *first token on its line*, and the innermost open *bracket* is an *angle bracket*.
- A `>>`, `>=`, or `>>=` *token* is split if the innermost open *bracket* is an *angle bracket*, and the *token* is not *preceded by space* or is the *first token on its line*.
  Its first `>` is then a *closing bracket*, which keeps the *leading trivia* of the *token*.
  The rest of the *source unit*, from the *character* after that `>`, is then lexed again, and these rules apply in turn to the *tokens* that result.

Every other `<` and `>`, and every other *token* that begins with `>`, is an *operator*.

Note: An *angle bracket* thus touches what it encloses, as in `Array<Int>`, and a `<` or a `>` with space on both sides is a comparison, as in `a < b`.
`a<b` begins a list in *angle brackets*, and is not a comparison.
The second condition of each of the first two rules lets a list in *angle brackets* span *lines*, with the `<` at the end of one *line* and the `>` at the start of another.

Note: In `Array<Array<Int>>` the *lexeme* `>>` is split into two *closing brackets*, and in `a >> b` and `a>>b` outside *angle brackets* it is a shift *operator*.

Note: In `A<B>==c` the *lexeme* `>=` is split, and the *characters* `==c` are lexed again, so the *tokens* after `B` are a *closing bracket*, `==`, and `c`.
In `A<B>>>c` the *tokens* after `B` are a *closing bracket*, the shift *operator* `>>`, and `c`.

### Matching [lex.bracket.match]

Each *closing bracket* **matches** the innermost open *opening bracket* to which it *corresponds*, where an *opening bracket* is **open** from its place in the *source unit* until a *closing bracket* *matches* it or *matches* an *opening bracket* outside it.

It is an error for a *closing bracket* to *match* no *opening bracket*, and it is an error for an *opening bracket* to be *matched* by no *closing bracket*.
An *angle bracket* that is in error by this rule is an *operator* after all.

Note: In `f(a[1)`, the `)` *matches* the `(`, and the `[` is diagnosed as never closed.

The **bracket depth** of a *token* is the number of pairs of *matching* *brackets* that enclose it.
A *bracket* is not enclosed by its own pair.

Operator Fixity [lex.fixity]
---------------

The **fixity** of an *operator* says whether it is a **prefix operator**, which stands before its operand, a **postfix operator**, which stands after its operand, or an **infix operator**, which stands between two operands.
The *trivia* and the *tokens* around an *operator* decide its *fixity*.

An **operator run** is a maximal sequence of *operators* with no *trivia* between them.
An *operator run* is **separated on the left** if its first *operator* is *preceded by space*, or if the *token* before it is an *opening bracket*, a `,`, a `;`, or a `:`.
An *operator run* is **separated on the right** if its last *operator* is *followed by space*, or if the *token* after it is a *closing bracket*, a `,`, a `;`, or a `:`.

Every *operator* of an *operator run* has the same *fixity*, which is:

- *Prefix*, if the run is *separated on the left* and not *separated on the right*
- *Postfix*, if the run is *separated on the right* and not *separated on the left*
- *Postfix*, if the run is *separated* on neither side and the *token* after it is a `.`
- *Infix*, in every other case

Note: `a - b` and `a-b` are subtractions, and in `a -b` the `-` is a *prefix operator*.
In `a!.b` the `!` is a *postfix operator*.

It is an error for an *operator run* of more than one *operator* to be *infix*.

Note: `a*-b` is such an error, and `a * -b` is not.

Issue: `=` and `?` do not *separate* an *operator run*, so the `-` in `x=-1` is an *infix operator*. Whether they should has not been decided.
