Lexical Structure [CHAPTER.lex]
=================

This chapter describes how a *source unit* is decomposed into a sequence of *lexemes*.

Source Units [lex.source-unit]
------------

A **source unit** comprises a sequence of zero or more *characters*.
For the purposes of this document, a **character** is defined as a [[!Unicode]] scalar value.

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

Phases [lex.phase]
------

Lexical processing of a *source unit* proceeds *as if* the following steps are executed in order:

1. Line numbering (for subsequent diagnostic messages) is noted based on the locations of *line breaks*

2. *Escaped line breaks* are eliminated. No new *characters* are inserted to replace them. Any new *escaped line breaks* introduced by this step are not eliminated.

3. The *source unit* is <a lt=lex>lexed</a> into a sequence of *tokens* according to the lexical grammar in this chapter

4. The lexed sequence of tokens is _preprocessed_ to produce a new sequence of tokens

The final *token* sequence produced by this process is used as input to subsequent phases of compilation.

Lexemes [lex.lexeme]
-------

A **lexeme** is a contiguous sequence of characters in a single *source unit*.

**Lexing** is the process by which an implementation decomposes a *source unit* into zero or more non-overlapping *lexemes*.

Every *lexeme* is either a *token* or it is *trivia*.

```.lexical
Lexeme :
  Token
  | Trivia
  ;
```

### Trivia [lex.trivia]

**Trivia** are *lexemes* that do not appear in the abstract syntax; they are only part of the lexical grammar.
The presence or absence of *trivia* in a sequence of *lexemes* has no semantic impact, except where specifically noted in this specification.

```.lexical
Trivia :
  Whitespace
  | Comment
  ;
```

Note: Trivia is either *whitespace* or a *comment*.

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

An **escaped line break** is a backslash (`\`, U+005C) follow immediately by a *line break*.

A *source unit* is split into **lines**: non-empty sequences of *characters* separated by *line breaks*.

Note: Line breaks are used as *line* separators rather than terminators; it is not necessary for a *source unit* to end with a line break.

#### Comments [lex.trivia.comment]

```.lexical
Comment
    => LineComment
    => BlockComment
    => DocLineComment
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

BlockCommentContent
  => ((CodePoint - `*`) | (`*` (CodePoint - `/`)))* `*`*
```

A **line comment** is a *comment* that begins with exactly two forward slashes (`/`, U+002F), or with four or more.
A **documentation line comment** is a *comment* that begins with exactly three forward slashes.
A *line comment* or a *documentation line comment* extends up to, but does not include, the next *line break* or the end of the *source unit*.

The productions `LineComment` and `DocLineComment` both match a sequence of *characters* that begins with three or more forward slashes.
The number of forward slashes that such a sequence begins with decides which of the two it is, as the two definitions above say.

Note: A *documentation line comment* documents a declaration.
It is *trivia*, as every other *comment* is.
It has a nonterminal of its own so that a rule about which declaration such a *comment* documents can refer to it, and this specification does not yet state such a rule.

Note: A *comment* that begins with four or more forward slashes, such as `//////////`, is a *line comment*, so that a row of forward slashes that divides the parts of a *source unit* is not a *documentation line comment*.

A **block comment** begins with a forward slash (`/`, U+002F) followed by an asterisk (`*`, U+0052). 
A *block comment* is terminated by the next instance of an asterisk followed by a forward slash (`*/`).
A *block comment* contains all *characters* between where it begins and where it terminates, including any *line breaks*.

Note: *Block comments* do not nest.

It is an error if a *block comment* that begins in a *source unit* is not terminated in that *source unit*.

### Tokens [lex.token]

**Tokens** are lexemes that are significant to the abstract syntax.

```.lexical
Token :
    Identifier
    | Literal
    | Operator
    | Punctuation
;
```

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
TODO: **identifier**.

The identifier consisting of a single underscore (`_`) is reserved by the language and must not be used by programs as a name in a declaration or binding.

Note: There are no other fixed keywords or reserved words recognized by the lexical grammar.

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
RadixSpecifier
  => HexadecimalRadixSpecifier
  => BinaryRadixSpecifier
```

```.lexical
HexadecimalRadixSpecifier
  => `0` [xX]
```

```.lexical
BinaryRadixSpecifier
  => `0` [bB]
```

When no radix specifier is present, a numeric literal is a **decimal literal** (radix 10).

Note:Octal literals (radix 8) are not supported.
A `0` prefix on an integer literal is not used to specify an octal literal as it does in C.
Implementations may diagnose a warning on *integer literals* with a `0` prefix.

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

The grammar of the *digits* for a numeric level depend on its radix, as follows:

* The *digits* of a *decimal literal* may include `0` through `9`
* The *digits* of a *hexadecimal literal* may include `0` through `9`, the letters `A` through `F` and `a` through `f`. The letters represent digit values 10 through 15.
* The *digits* of a *binary literal* may include `0` and `1`

```.lexical
NumericLiteralSuffix
  => Identifier
```

#### Integer Literals [lex.token.int]

```.lexical
IntegerLiteral
  => DecimalDigits NumericLiteralSuffix?
  => HexadecimalRadixSpecifier HexadecimalDigits NumericLiteralSuffix?
  => BinaryRadixSpecifier BinaryDigits NumericLiteralSuffix?
```

The suffix on an integer literal may be used to indicate the desired type of the literal:

* A `u` suffix indicates the `UInt` type
* An `l` or `ll` suffix indicates the `Int64` type
* A `ul` or `ull` suffix indicates the `UInt64` type

TODO: The suffixes should be documented in the type-checking rules.

#### Floating-Point Literals [lex.token.float]

A **floating-point literal** consists of either

```.lexical
FloatingPointLiteral
  => DecimalFloatingPointLiteral

DecimalFloatingPointLiteral
  => DecimalDigits `.` DecimalDigits? Exponent? NumericLiteralSuffix?
  => DecimalDigits Exponent NumericLiteralSuffix?
  => `.` DecimalDigits Exponent? NumericLiteralSuffix?

HexadecimalFloatingPointLiteral
  => HexadecimalRadixSpecifier HexadecimalDigits `.` HexadecimalDigits? Exponent? NumericLiteralSuffix?
  => HexadecimalRadixSpecifier HexadecimalDigits Exponent NumericLiteralSuffix?

Exponent
  => [eE]? Sign? DecimalDigits

Sign
  => `+`
  => `-`
```

### Text Literals [lex.token.text]

```.lexical
TextLiteral
    => StringLiteral
    => CharacterLiteral
```

#### Escape Sequences [lex.token.text.escape]

```.lexical
TextLiteralEscapeSequence
    => `\` `n`
    => `\` `r`
    => `\` `t`
```

Issue: This needs to be expanded to include all of the escape sequences.

#### String Literals [lex.token.text.string]

```.lexical
StringLiteral
    => `"` StringLiteralItem* `"`

StringLiteralItem
    => CodePoint - `"`
    => TextLiteralEscapeSequence
```

A **string literal** consists of a sequence of characters enclosed between two `"`, with the constraint that any `"` within the sequence must be escaped with `\`.

TODO: *string literal*

#### Character Literals [lex.token.text.char]

```.lexical
CharacterLiteral
    => `'` CharacterLiteralItem* `'`

CharacterLiteralItem
    => CodePoint - `'`
    => TextLiteralEscapeSequence
```


A **character literal** consists of a sequence of characters enclosed between two `'`, with the constraint that any `'` within the sequence must be escaped with `\`.

The sequence of characters within a *character literal* must represent a single character.

Operators and Punctuation [lex.token.punctuation]
-------------------------

The following table defines tokens that are used as operators and punctuation in the syntax.
When a given sequence of characters could be interpreted as starting with more than one of the following tokens, the longest matching token is used.
The name or names given to tokens by this table may be used in the rest of this document to refer to those tokens.

```.lexical

Punctuation :
  | `(`     // left parenthesis
  | `)`     // right parenthesis
  | `[`     // left square bracket, opening square bracket
  | `]`     // right square bracket, closing square bracket
  | `{`    // left curly brace, opening curly brace
  | `}`    // right curly brace, closing curly brace
  | `;`     // semicolon
  | `:`     // colon
  | `,`     // comma
  | `.`     // dot
  | `...`   // ellipsis
  | `::`    // double colon, scope operator
  | `->`    // arrow
    ;

Operator :
  | '`'     // backtick
  | `!`     // exclamation mark
  | `@`     // at sign
  | `$`     // dollar sign
  | `%`     // percent sign
  | `~`     //tilde
  | `^`     // caret
  | `&`     // ampersand
  | `*`     // asterisk, multiplication operator
  | `-`     // minus sign, subtraction operator
  | `=`     // equals sign, assignment operator
  | `+`     // plus sign, addition operator
  | `|`     // pipe
  | `<`     // less-than sign, less-than operator
  | `>`     // greater-than sign, greater-than operator
  | `/`     // slash, division operator
  | `?`     // question mark
  | `==`    // double-equals, equal-to operator
  | `!=`    // not-equal operator
  | `%=`    // modulo-assign operator
  | `+=`    // add-assign operator
  | `^=`    // xor-assign operator
  | `&=`    // and-assign operator
  | `*=`    // multiply-assign operator
  | `-=`    // subtract-assign operator
  | `|=`    // or-assign operator
  | `<=`    // less-than-or-equal-to operator
  | `>=`    // greater-than-or-equal-to operator
  | `/=`    // divide-assign operator
  | `&&`    // and-and operator
  | `--`    // decrement operator
  | `++`    // increment operator
  | `||`    // or-or operator
  | `<<`    // left shift operator
  | `>>`    // right shift operator
    ;

```

Language Directive [lex.language-directive]
------------------

A *source unit* may state the language in which it is written, and the version of that language, with a **language directive**:

```
#language slang remastered
```

A *source unit* has at most one **language-directive line**, and it need not have one.
Whether a *source unit* has a *language-directive line*, and which of its *lines* that is, is determined by the following two steps, which consider the *lines* of the *source unit* in order, starting with the first:

1. Each *blank line* and each *comment line* is skipped.
   A *line* is a **blank line** if it contains no *character* other than space (U+0020) and horizontal tab (U+0009).
   A *line* is a **comment line** if two forward slashes (`//`) immediately follow the spaces and horizontal tabs, if any, at its start.

2. If step 1 skips every *line*, the *source unit* has no *language-directive line*.
   Otherwise, the first *line* that step 1 does not skip is the *language-directive line* if it begins with the *characters* `#language`, and a space, a horizontal tab, or the end of the *line* immediately follows those *characters*.
   If that *line* does not begin so, the *source unit* has no *language-directive line*.

The *language directive* of a *source unit* begins with the first *character* of its *language-directive line*.

Note: By the two steps, only *horizontal whitespace*, *line breaks*, and *line comments* can come before the *language-directive line* in a *source unit*.
A *source unit* in which anything else comes before the first *line* that begins with `#language`, such as a *token* or a *block comment*, has no *language-directive line*.

Note: The two steps examine only the beginnings of *lines*, so a tool can find the *language-directive line* of a *source unit* without lexing the *source unit*, for example in order to select the compiler that is to process the *source unit*.

The two steps consider the *lines* of the *source unit* before *escaped line breaks* are eliminated: a backslash at the end of a *line* is a *character* of that *line*, and does not join the *line* to the next.

Note: A byte-order mark at the start of the encoding of a *source unit* is not one of the *characters* of the *source unit*, so it does not keep the first *line* of the *source unit* from beginning with the *characters* `#language`, or from being a *blank line* or a *comment line*.

Issue: Step 2 requires a space, a horizontal tab, or the end of the *line* after the *characters* `#language`, so that a *line* that begins with a longer word, such as `#languages`, is not a *language-directive line*. Whether the language should have that requirement has not been decided.

Issue: This section does not yet define the form of a *language directive*, or say how the phases of lexical processing treat the *language-directive line* and any other *line* that begins with `#language`. The phases eliminate *escaped line breaks*, and the two steps do not: by the phases, the *line* after a *comment line* that ends with a backslash is part of a *line comment*, and by the two steps it is a *line* of its own, which can be the *language-directive line*.

Associating Trivia With Tokens [lex.token.trivia]
------------------------------

Issue: We should define lexing in terms of producing a sequence of tokens-with-trivia instead of just lexemes.

Each token in a source unit may be prededed or followed by trivia:

```.lexical
TokenWithTrivia =
  LeadingTrivia Token TrailingTrivia

LeadingTrivia = Trivia*

TrailingTrivia = (Trivia - LineBreak)* LineBreak?
```

A compiler implementation must use the "maximal munch" rule when lexing, so that each *TokenWithTrivia* includes as many characters of *TrailingTrivia* as possible.

Note: Informally, the trailing trivia of a token is all the trivia up to the next line break, the next token, or the end of the source unit - whichever comes first.
The leading trivia of a token starts immediately after the trailing trivia of the preceding token, or at the beginning of the file if there is no preceding token.

Lexing decomposes a source unit into a sequence of zero or more tokens with trivia, as well as zero or more pieces of trivia that do not belong to any token:

```.lexical
LexicalSourceUnit =
  TokenWithTrivia* Trivia*
```

The terminals of the context-free grammar should be understood to be tokens with trivia.
A reference to a nonterminal _N_ in productions for the abstract syntax should be understood as matching the *TokenWithTrivia* rule, restricted to the case where the contained token is _N_.

Issue: We should probably make a dedicated **EOF** be part of the alphabet for input source units, so that the *LexicalSourceUnit* can be simpler to define.
E.g., "The alphabet of the lexical grammar comprises all Unicode scalar values, as well as the unique meta-value **EOF**."